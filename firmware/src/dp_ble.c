#include "dp_ble.h"
#include <stdlib.h>
#include <string.h>
#include "ancs.h"
#include "notify.h"
#include "config_api.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/queue.h"
#include "esp_log.h"
#include "nimble/nimble_port.h"
#include "nimble/nimble_port_freertos.h"
#include "host/ble_hs.h"
#include "host/util/util.h"
#include "services/gap/ble_svc_gap.h"
#include "services/gatt/ble_svc_gatt.h"

static const char *TAG = "ble";

#define DEVICE_NAME      "DeepPulse"
#define PREFERRED_MTU    185
#define ADV_ITVL_MIN     BLE_GAP_ADV_ITVL_MS(200)
#define ADV_ITVL_MAX     BLE_GAP_ADV_ITVL_MS(300)

void ble_store_config_init(void);

/* ANCS service UUID, advertised as a "service solicitation" so iOS knows we want it. */
static const ble_uuid128_t UUID_ANCS_SOL = BLE_UUID128_INIT(
    0xD0, 0x00, 0x2D, 0x12, 0x1E, 0x4B, 0x0F, 0xA4, 0x99, 0x4E, 0xCE, 0xB5, 0x31, 0xF4, 0x05, 0x79);

/* DeepPulse service: d5e000XX-5d1c-4b6e-9f2a-3c7d8e0b1a42 (little-endian bytes) */
#define DP_UUID(x) BLE_UUID128_INIT(0x42, 0x1a, 0x0b, 0x8e, 0x7d, 0x3c, 0x2a, 0x9f, \
                                    0x6e, 0x4b, 0x1c, 0x5d, (x), 0x00, 0xe0, 0xd5)
static const ble_uuid128_t UUID_DP_SVC    = DP_UUID(0x01);
static const ble_uuid128_t UUID_DP_NOTIFY = DP_UUID(0x02);
static const ble_uuid128_t UUID_DP_INFO   = DP_UUID(0x03);
static const ble_uuid128_t UUID_DP_CTRL   = DP_UUID(0x04);
static const ble_uuid128_t UUID_DP_RESP   = DP_UUID(0x05);

#define CHR_NOTIFY 1
#define CHR_INFO   2
#define CHR_CTRL   3
#define CHR_RESP   4

#define CTRL_REQ_MAX 512   /* longer requests: split "set" into several */

static uint8_t s_own_addr_type;
static volatile uint16_t s_conn = BLE_HS_CONN_HANDLE_NONE;
static volatile dp_peer_t s_peer = DP_PEER_NONE;
static volatile bool s_encrypted;
static uint16_t s_resp_handle;
static QueueHandle_t s_ctrl_q;   /* char* requests, freed by the worker */

static void advertise(void);

/* ------------------------------------------------------------------ GATT server */
static int dp_access(uint16_t conn, uint16_t attr, struct ble_gatt_access_ctxt *ctxt, void *arg)
{
    int which = (int)(intptr_t)arg;

    if (which == CHR_INFO && ctxt->op == BLE_GATT_ACCESS_OP_READ_CHR) {
        static const char info[] = "DeepPulse fw " DP_FW_VERSION " proto " DP_STR(DP_PROTO_VERSION) " hw revA";
        return os_mbuf_append(ctxt->om, info, sizeof(info) - 1) == 0 ? 0 : BLE_ATT_ERR_INSUFFICIENT_RES;
    }

    if (which == CHR_NOTIFY && ctxt->op == BLE_GATT_ACCESS_OP_WRITE_CHR) {
        /* v1: [0]=version [1]=event (0 posted, 1 removed) [2]=category (ANCS ids) [3..]=package UTF-8 */
        uint8_t buf[3 + 100 + 1];
        uint16_t len = 0;
        if (ble_hs_mbuf_to_flat(ctxt->om, buf, sizeof(buf) - 1, &len) != 0 || len < 4) {
            return BLE_ATT_ERR_INVALID_ATTR_VALUE_LEN;
        }
        if (buf[0] != DP_NOTIFY_FRAME_VERSION) {
            ESP_LOGW(TAG, "unsupported notification frame version %u", buf[0]);
            return BLE_ATT_ERR_REQ_NOT_SUPPORTED;
        }
        buf[len] = '\0';
        s_peer = DP_PEER_ANDROID;
        if (buf[1] == 0) {
            notify_post((const char *)&buf[3], buf[2], NOTIFY_SRC_ANDROID);
        }
        return 0;
    }
    if (which == CHR_CTRL && ctxt->op == BLE_GATT_ACCESS_OP_WRITE_CHR) {
        uint16_t len = OS_MBUF_PKTLEN(ctxt->om);
        if (len == 0 || len > CTRL_REQ_MAX) {
            return BLE_ATT_ERR_INVALID_ATTR_VALUE_LEN;
        }
        char *req = malloc(len + 1);
        if (!req) {
            return BLE_ATT_ERR_INSUFFICIENT_RES;
        }
        uint16_t got = 0;
        ble_hs_mbuf_to_flat(ctxt->om, req, len, &got);
        req[got] = '\0';
        if (xQueueSend(s_ctrl_q, &req, 0) != pdTRUE) {
            free(req);
            return BLE_ATT_ERR_INSUFFICIENT_RES;   /* busy: the app retries */
        }
        return 0;
    }
    if (which == CHR_RESP) {
        return BLE_ATT_ERR_READ_NOT_PERMITTED;   /* notify only */
    }
    return BLE_ATT_ERR_UNLIKELY;
}

static const struct ble_gatt_svc_def s_svcs[] = {
    {
        .type = BLE_GATT_SVC_TYPE_PRIMARY,
        .uuid = &UUID_DP_SVC.u,
        .characteristics = (struct ble_gatt_chr_def[]) {
            {
                .uuid = &UUID_DP_NOTIFY.u,
                .access_cb = dp_access,
                .arg = (void *)CHR_NOTIFY,
                /* Encrypted link required: only a bonded phone can trigger alerts. */
                .flags = BLE_GATT_CHR_F_WRITE | BLE_GATT_CHR_F_WRITE_NO_RSP | BLE_GATT_CHR_F_WRITE_ENC,
            },
            {
                .uuid = &UUID_DP_INFO.u,
                .access_cb = dp_access,
                .arg = (void *)CHR_INFO,
                .flags = BLE_GATT_CHR_F_READ,
            },
            {
                /* Config requests from the app: "<cmd> <args>" (see config_api.h). */
                .uuid = &UUID_DP_CTRL.u,
                .access_cb = dp_access,
                .arg = (void *)CHR_CTRL,
                .flags = BLE_GATT_CHR_F_WRITE | BLE_GATT_CHR_F_WRITE_ENC,
            },
            {
                /* JSON responses, split into notifications, ending with '\n'. */
                .uuid = &UUID_DP_RESP.u,
                .access_cb = dp_access,
                .arg = (void *)CHR_RESP,
                .val_handle = &s_resp_handle,
                .flags = BLE_GATT_CHR_F_NOTIFY,
            },
            { 0 },
        },
    },
    { 0 },
};

/* ------------------------------------------------------------------ ANCS result */
static void on_ancs_result(bool found)
{
    if (found) {
        s_peer = DP_PEER_IOS;
        ESP_LOGI(TAG, "peer is an iPhone, notifications via ANCS");
    } else if (s_peer == DP_PEER_PENDING) {
        s_peer = DP_PEER_UNKNOWN;
        ESP_LOGI(TAG, "no ANCS: waiting for the Android companion app");
    }
}

/* ------------------------------------------------------------------ GAP */
static int gap_event(struct ble_gap_event *event, void *arg)
{
    struct ble_gap_conn_desc desc;

    switch (event->type) {
    case BLE_GAP_EVENT_CONNECT:
        if (event->connect.status != 0) {
            ESP_LOGW(TAG, "connection failed; status=%d", event->connect.status);
            advertise();
            return 0;
        }
        s_conn = event->connect.conn_handle;
        s_peer = DP_PEER_PENDING;
        s_encrypted = false;
        ESP_LOGI(TAG, "connected; handle=%d", s_conn);
        ble_gattc_exchange_mtu(s_conn, NULL, NULL);
        if (ble_gap_security_initiate(s_conn) != 0) {
            ESP_LOGW(TAG, "security could not be initiated, disconnecting");
            ble_gap_terminate(s_conn, BLE_ERR_REM_USER_CONN_TERM);
        }
        return 0;

    case BLE_GAP_EVENT_DISCONNECT:
        ESP_LOGI(TAG, "disconnected; reason=0x%x", event->disconnect.reason);
        s_conn = BLE_HS_CONN_HANDLE_NONE;
        s_peer = DP_PEER_NONE;
        s_encrypted = false;
        ancs_reset();
        notify_status(NOTIFY_STATUS_DISCONNECTED);
        advertise();
        return 0;

    case BLE_GAP_EVENT_ENC_CHANGE:
        if (event->enc_change.status != 0) {
            ESP_LOGW(TAG, "encryption failed; status=%d. If the phone 'forgot' this device, "
                          "run 'bleforget' here and pair again.", event->enc_change.status);
            return 0;
        }
        s_encrypted = true;
        if (ble_gap_conn_find(event->enc_change.conn_handle, &desc) == 0) {
            ESP_LOGI(TAG, "link encrypted (bonded=%d)", desc.sec_state.bonded);
        }
        notify_status(NOTIFY_STATUS_CONNECTED);
        ancs_start(event->enc_change.conn_handle);
        return 0;

    case BLE_GAP_EVENT_NOTIFY_RX:
        ancs_on_notify_rx(event->notify_rx.conn_handle, event->notify_rx.attr_handle, event->notify_rx.om);
        return 0;

    case BLE_GAP_EVENT_MTU:
        ESP_LOGI(TAG, "mtu=%d", event->mtu.value);
        return 0;

    case BLE_GAP_EVENT_REPEAT_PAIRING:
        /* Phone lost its keys but we still have a bond: drop ours and pair again. */
        if (ble_gap_conn_find(event->repeat_pairing.conn_handle, &desc) == 0) {
            ble_store_util_delete_peer(&desc.peer_id_addr);
        }
        return BLE_GAP_REPEAT_PAIRING_RETRY;

    case BLE_GAP_EVENT_PASSKEY_ACTION: {
        /* Not expected with NoInputNoOutput; accept numeric comparison if a phone forces it. */
        struct ble_sm_io io = { .action = event->passkey.params.action };
        if (io.action == BLE_SM_IOACT_NUMCMP) {
            io.numcmp_accept = 1;
            ble_sm_inject_io(event->passkey.conn_handle, &io);
        }
        return 0;
    }

    case BLE_GAP_EVENT_ADV_COMPLETE:
        advertise();
        return 0;

    default:
        return 0;
    }
}

static void advertise(void)
{
    struct ble_hs_adv_fields adv = { 0 };
    adv.flags = BLE_HS_ADV_F_DISC_GEN | BLE_HS_ADV_F_BREDR_UNSUP;
    adv.sol_uuids128 = &UUID_ANCS_SOL;
    adv.sol_num_uuids128 = 1;
    int rc = ble_gap_adv_set_fields(&adv);
    if (rc != 0) {
        ESP_LOGE(TAG, "adv fields error %d", rc);
        return;
    }

    struct ble_hs_adv_fields rsp = { 0 };
    rsp.name = (const uint8_t *)DEVICE_NAME;
    rsp.name_len = strlen(DEVICE_NAME);
    rsp.name_is_complete = 1;
    rsp.uuids128 = &UUID_DP_SVC;
    rsp.num_uuids128 = 1;
    rsp.uuids128_is_complete = 1;
    rc = ble_gap_adv_rsp_set_fields(&rsp);
    if (rc != 0) {
        ESP_LOGE(TAG, "scan response error %d", rc);
        return;
    }

    struct ble_gap_adv_params params = {
        .conn_mode = BLE_GAP_CONN_MODE_UND,
        .disc_mode = BLE_GAP_DISC_MODE_GEN,
        .itvl_min = ADV_ITVL_MIN,
        .itvl_max = ADV_ITVL_MAX,
    };
    rc = ble_gap_adv_start(s_own_addr_type, NULL, BLE_HS_FOREVER, &params, gap_event, NULL);
    if (rc != 0 && rc != BLE_HS_EALREADY) {
        ESP_LOGE(TAG, "advertising start error %d", rc);
        return;
    }
    ESP_LOGI(TAG, "advertising as \"%s\"", DEVICE_NAME);
}

static void on_sync(void)
{
    ble_hs_util_ensure_addr(0);
    if (ble_hs_id_infer_auto(0, &s_own_addr_type) != 0) {
        ESP_LOGE(TAG, "cannot determine address type");
        return;
    }
    advertise();
}

static void on_reset(int reason)
{
    ESP_LOGW(TAG, "host reset; reason=%d", reason);
}

/* ------------------------------------------------------------------ config channel */
static void send_response(uint16_t conn, const char *data, size_t len)
{
    size_t chunk = ble_att_mtu(conn);
    chunk = chunk > 3 ? chunk - 3 : 20;
    for (size_t off = 0; off < len;) {
        size_t n = len - off < chunk ? len - off : chunk;
        int tries = 0, rc;
        do {
            struct os_mbuf *om = ble_hs_mbuf_from_flat(data + off, n);
            rc = om ? ble_gatts_notify_custom(conn, s_resp_handle, om) : BLE_HS_ENOMEM;
            if (rc == BLE_HS_ENOMEM) {
                vTaskDelay(pdMS_TO_TICKS(20));   /* controller buffers full: wait */
            }
        } while (rc == BLE_HS_ENOMEM && ++tries < 100);
        if (rc != 0) {
            ESP_LOGW(TAG, "response notify failed: %d", rc);
            return;
        }
        off += n;
    }
}

static void ctrl_task(void *arg)
{
    char *resp = malloc(CONFIG_API_RESP_MAX + 1);
    for (;;) {
        char *req;
        if (xQueueReceive(s_ctrl_q, &req, portMAX_DELAY) != pdTRUE) {
            continue;
        }
        uint16_t conn = s_conn;
        char *args = strchr(req, ' ');
        if (args) {
            *args++ = '\0';
        }
        size_t len = config_api_command(req, args ? args : "", resp, CONFIG_API_RESP_MAX);
        memset(req, 0, strlen(req) + (args ? strlen(args) + 1 : 0));   /* may hold secrets */
        free(req);
        resp[len++] = '\n';   /* frame terminator for the app */
        if (conn != BLE_HS_CONN_HANDLE_NONE && conn == s_conn) {
            send_response(conn, resp, len);
        }
    }
}

static void host_task(void *param)
{
    nimble_port_run();
    nimble_port_freertos_deinit();
}

esp_err_t dp_ble_init(void)
{
    s_ctrl_q = xQueueCreate(2, sizeof(char *));
    /* config_api calls may scan WiFi or build the state JSON */
    if (!s_ctrl_q || xTaskCreate(ctrl_task, "ble_ctrl", 4096, NULL, 3, NULL) != pdPASS) {
        return ESP_ERR_NO_MEM;
    }
    esp_err_t err = nimble_port_init();
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "nimble init failed: %s", esp_err_to_name(err));
        return err;
    }

    ble_hs_cfg.reset_cb = on_reset;
    ble_hs_cfg.sync_cb = on_sync;
    ble_hs_cfg.store_status_cb = ble_store_util_status_rr;
    ble_hs_cfg.sm_io_cap = BLE_SM_IO_CAP_NO_IO;   /* Just Works: no display or keypad */
    ble_hs_cfg.sm_bonding = 1;
    ble_hs_cfg.sm_mitm = 0;
    ble_hs_cfg.sm_sc = 1;
    /* ENC + ID: the identity key lets us recognise phones that use random addresses. */
    ble_hs_cfg.sm_our_key_dist = BLE_SM_PAIR_KEY_DIST_ENC | BLE_SM_PAIR_KEY_DIST_ID;
    ble_hs_cfg.sm_their_key_dist = BLE_SM_PAIR_KEY_DIST_ENC | BLE_SM_PAIR_KEY_DIST_ID;

    ble_svc_gap_init();
    ble_svc_gatt_init();
    int rc = ble_gatts_count_cfg(s_svcs);
    if (rc == 0) {
        rc = ble_gatts_add_svcs(s_svcs);
    }
    if (rc != 0) {
        ESP_LOGE(TAG, "GATT service registration failed: %d", rc);
        return ESP_FAIL;
    }
    ble_svc_gap_device_name_set(DEVICE_NAME);
    ble_att_set_preferred_mtu(PREFERRED_MTU);
    ble_store_config_init();
    ancs_set_result_cb(on_ancs_result);

    nimble_port_freertos_init(host_task);
    return ESP_OK;
}

dp_peer_t dp_ble_peer(void)
{
    return s_peer;
}

const char *dp_ble_peer_str(dp_peer_t p)
{
    switch (p) {
    case DP_PEER_NONE:    return "not connected (advertising)";
    case DP_PEER_PENDING: return "connected, pairing/identifying";
    case DP_PEER_IOS:     return "iPhone (ANCS)";
    case DP_PEER_ANDROID: return "Android (companion app)";
    default:              return "connected, no ANCS, waiting for Android app";
    }
}

bool dp_ble_encrypted(void)
{
    return s_encrypted;
}

int dp_ble_bond_count(void)
{
    int n = 0;
    ble_store_util_count(BLE_STORE_OBJ_TYPE_OUR_SEC, &n);
    return n;
}

esp_err_t dp_ble_forget_all(void)
{
    if (s_conn != BLE_HS_CONN_HANDLE_NONE) {
        ble_gap_terminate(s_conn, BLE_ERR_REM_USER_CONN_TERM);
    }
    return ble_store_clear() == 0 ? ESP_OK : ESP_FAIL;
}
