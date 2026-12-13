#include "ancs.h"
#include <string.h>
#include "notify.h"
#include "host/ble_hs.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"

static const char *TAG = "ancs";

/* ANCS UUIDs (Apple ANCS specification) */
static const ble_uuid128_t UUID_ANCS = BLE_UUID128_INIT(   /* 7905F431-B5CE-4E99-A40F-4B1E122D00D0 */
    0xD0, 0x00, 0x2D, 0x12, 0x1E, 0x4B, 0x0F, 0xA4, 0x99, 0x4E, 0xCE, 0xB5, 0x31, 0xF4, 0x05, 0x79);
static const ble_uuid128_t UUID_NS = BLE_UUID128_INIT(     /* 9FBF120D-6301-42D9-8C58-25E699A21DBD */
    0xBD, 0x1D, 0xA2, 0x99, 0xE6, 0x25, 0x58, 0x8C, 0xD9, 0x42, 0x01, 0x63, 0x0D, 0x12, 0xBF, 0x9F);
static const ble_uuid128_t UUID_CP = BLE_UUID128_INIT(     /* 69D1D8F3-45E1-49A8-9821-9BBDFDAAD9D9 */
    0xD9, 0xD9, 0xAA, 0xFD, 0xBD, 0x9B, 0x21, 0x98, 0xA8, 0x49, 0xE1, 0x45, 0xF3, 0xD8, 0xD1, 0x69);
static const ble_uuid128_t UUID_DS = BLE_UUID128_INIT(     /* 22EAC6E9-24D6-4BB5-BE44-B36ACE7C7BFB */
    0xFB, 0x7B, 0x7C, 0xCE, 0x6A, 0xB3, 0x44, 0xBE, 0xB5, 0x4B, 0xD6, 0x24, 0xE9, 0xC6, 0xEA, 0x22);

#define EVT_ADDED              0
#define EVT_FLAG_SILENT        (1 << 0)
#define EVT_FLAG_PREEXISTING   (1 << 2)
#define CMD_GET_NOTIF_ATTRS    0
#define ATTR_APP_IDENTIFIER    0

#define MAX_CHRS     8
#define PENDING_MAX  8
#define DS_BUF_SIZE  256
#define DS_STALE_MS  1000

enum { WHICH_DS = 1, WHICH_NS = 2 };

static struct {
    uint16_t conn;
    uint16_t svc_start, svc_end;
    uint16_t ns_val, ds_val, cp_val;
    uint16_t ns_cccd, ds_cccd;
    uint16_t chr_defs[MAX_CHRS];
    int chr_count;
    bool svc_found;
    bool ready;
} s;

static struct {
    uint32_t uid;
    uint8_t category;
    bool used;
} s_pending[PENDING_MAX];
static int s_pending_next;

static uint8_t s_ds_buf[DS_BUF_SIZE];
static uint16_t s_ds_len;
static TickType_t s_ds_last;

static ancs_result_cb_t s_result_cb;

static void finish(bool found)
{
    s.ready = found;
    if (s_result_cb) {
        s_result_cb(found);
    }
}

void ancs_set_result_cb(ancs_result_cb_t cb)
{
    s_result_cb = cb;
}

void ancs_reset(void)
{
    memset(&s, 0, sizeof(s));
    memset(s_pending, 0, sizeof(s_pending));
    s_ds_len = 0;
}

bool ancs_ready(void)
{
    return s.ready;
}

/* End handle of the characteristic whose value handle is val: next definition - 1. */
static uint16_t chr_end(uint16_t val)
{
    uint16_t end = s.svc_end;
    for (int i = 0; i < s.chr_count; i++) {
        if (s.chr_defs[i] > val && (uint16_t)(s.chr_defs[i] - 1) < end) {
            end = s.chr_defs[i] - 1;
        }
    }
    return end;
}

static int dsc_cb(uint16_t conn, const struct ble_gatt_error *err, uint16_t chr_val,
                  const struct ble_gatt_dsc *dsc, void *arg);

static int cccd_written(uint16_t conn, const struct ble_gatt_error *err, struct ble_gatt_attr *attr, void *arg)
{
    int which = (int)(intptr_t)arg;
    if (err->status != 0) {
        ESP_LOGE(TAG, "subscribe %s failed: status=%d", which == WHICH_DS ? "DS" : "NS", err->status);
        finish(false);
        return 0;
    }
    if (which == WHICH_DS) {
        /* Data Source first, then Notification Source (Apple recommendation). */
        int rc = ble_gattc_disc_all_dscs(conn, s.ns_val, chr_end(s.ns_val), dsc_cb, (void *)WHICH_NS);
        if (rc != 0) {
            ESP_LOGE(TAG, "NS descriptor discovery failed: %d", rc);
            finish(false);
        }
    } else {
        ESP_LOGI(TAG, "ANCS ready");
        finish(true);
    }
    return 0;
}

static int dsc_cb(uint16_t conn, const struct ble_gatt_error *err, uint16_t chr_val,
                  const struct ble_gatt_dsc *dsc, void *arg)
{
    int which = (int)(intptr_t)arg;
    uint16_t *cccd = (which == WHICH_DS) ? &s.ds_cccd : &s.ns_cccd;

    if (err->status == 0) {
        if (ble_uuid_cmp(&dsc->uuid.u, BLE_UUID16_DECLARE(BLE_GATT_DSC_CLT_CFG_UUID16)) == 0) {
            *cccd = dsc->handle;
        }
        return 0;
    }
    if (err->status != BLE_HS_EDONE) {
        ESP_LOGE(TAG, "descriptor discovery error: %d", err->status);
        finish(false);
        return 0;
    }
    if (*cccd == 0) {
        ESP_LOGE(TAG, "CCCD not found for %s", which == WHICH_DS ? "DS" : "NS");
        finish(false);
        return 0;
    }
    static const uint8_t enable_notify[2] = { 0x01, 0x00 };
    int rc = ble_gattc_write_flat(conn, *cccd, enable_notify, sizeof(enable_notify), cccd_written,
                                  (void *)(intptr_t)which);
    if (rc != 0) {
        ESP_LOGE(TAG, "CCCD write failed: %d", rc);
        finish(false);
    }
    return 0;
}

static int chr_cb(uint16_t conn, const struct ble_gatt_error *err, const struct ble_gatt_chr *chr, void *arg)
{
    if (err->status == 0) {
        if (s.chr_count < MAX_CHRS) {
            s.chr_defs[s.chr_count++] = chr->def_handle;
        }
        if (ble_uuid_cmp(&chr->uuid.u, &UUID_NS.u) == 0) {
            s.ns_val = chr->val_handle;
        } else if (ble_uuid_cmp(&chr->uuid.u, &UUID_DS.u) == 0) {
            s.ds_val = chr->val_handle;
        } else if (ble_uuid_cmp(&chr->uuid.u, &UUID_CP.u) == 0) {
            s.cp_val = chr->val_handle;
        }
        return 0;
    }
    if (err->status != BLE_HS_EDONE) {
        ESP_LOGE(TAG, "characteristic discovery error: %d", err->status);
        finish(false);
        return 0;
    }
    if (!s.ns_val || !s.ds_val || !s.cp_val) {
        ESP_LOGE(TAG, "ANCS characteristics incomplete (ns=%u ds=%u cp=%u)", s.ns_val, s.ds_val, s.cp_val);
        finish(false);
        return 0;
    }
    int rc = ble_gattc_disc_all_dscs(conn, s.ds_val, chr_end(s.ds_val), dsc_cb, (void *)WHICH_DS);
    if (rc != 0) {
        ESP_LOGE(TAG, "DS descriptor discovery failed: %d", rc);
        finish(false);
    }
    return 0;
}

static int svc_cb(uint16_t conn, const struct ble_gatt_error *err, const struct ble_gatt_svc *svc, void *arg)
{
    if (err->status == 0 && svc != NULL) {
        s.svc_found = true;
        s.svc_start = svc->start_handle;
        s.svc_end = svc->end_handle;
        return 0;
    }
    if (err->status != BLE_HS_EDONE) {
        ESP_LOGW(TAG, "service discovery error: %d", err->status);
        finish(false);
        return 0;
    }
    if (!s.svc_found) {
        ESP_LOGI(TAG, "peer has no ANCS (not an iPhone)");
        finish(false);
        return 0;
    }
    int rc = ble_gattc_disc_all_chrs(conn, s.svc_start, s.svc_end, chr_cb, NULL);
    if (rc != 0) {
        ESP_LOGE(TAG, "characteristic discovery failed: %d", rc);
        finish(false);
    }
    return 0;
}

void ancs_start(uint16_t conn_handle)
{
    ancs_reset();
    s.conn = conn_handle;
    int rc = ble_gattc_disc_svc_by_uuid(conn_handle, &UUID_ANCS.u, svc_cb, NULL);
    if (rc != 0) {
        ESP_LOGE(TAG, "service discovery start failed: %d", rc);
        finish(false);
    }
}

/* ------------------------------------------------------------------ pending UIDs */
static void pending_add(uint32_t uid, uint8_t category)
{
    s_pending[s_pending_next].uid = uid;
    s_pending[s_pending_next].category = category;
    s_pending[s_pending_next].used = true;
    s_pending_next = (s_pending_next + 1) % PENDING_MAX;
}

static bool pending_take(uint32_t uid, uint8_t *category)
{
    for (int i = 0; i < PENDING_MAX; i++) {
        if (s_pending[i].used && s_pending[i].uid == uid) {
            s_pending[i].used = false;
            *category = s_pending[i].category;
            return true;
        }
    }
    return false;
}

static int cp_written(uint16_t conn, const struct ble_gatt_error *err, struct ble_gatt_attr *attr, void *arg)
{
    if (err->status != 0) {
        /* Could not get the app id: still notify, using the category only. */
        uint32_t uid = (uint32_t)(uintptr_t)arg;
        uint8_t cat;
        ESP_LOGW(TAG, "GetNotificationAttributes failed (status=%d) uid=%lu", err->status, (unsigned long)uid);
        if (pending_take(uid, &cat)) {
            notify_post("", cat, NOTIFY_SRC_IOS);
        }
    }
    return 0;
}

static void handle_notification_source(uint16_t conn, const uint8_t *p, uint16_t len)
{
    if (len < 8) {
        return;
    }
    uint8_t event = p[0], flags = p[1], category = p[2];
    uint32_t uid = p[4] | (p[5] << 8) | (p[6] << 16) | ((uint32_t)p[7] << 24);

    if (event != EVT_ADDED) {
        return;
    }
    if (flags & EVT_FLAG_PREEXISTING) {
        return; /* already on the phone before we connected */
    }
    if (flags & EVT_FLAG_SILENT) {
        ESP_LOGD(TAG, "silent notification uid=%lu ignored", (unsigned long)uid);
        return;
    }
    pending_add(uid, category);

    const uint8_t cmd[6] = { CMD_GET_NOTIF_ATTRS, p[4], p[5], p[6], p[7], ATTR_APP_IDENTIFIER };
    int rc = ble_gattc_write_flat(conn, s.cp_val, cmd, sizeof(cmd), cp_written, (void *)(uintptr_t)uid);
    if (rc != 0) {
        ESP_LOGW(TAG, "control point write failed: %d", rc);
        uint8_t cat;
        if (pending_take(uid, &cat)) {
            notify_post("", cat, NOTIFY_SRC_IOS);
        }
    }
}

/* Data Source responses can be split over several notifications (MTU). Reassemble,
 * then parse: CommandID(1) UID(4) { AttrID(1) Len(2 LE) Data(Len) }. We only ask for
 * AppIdentifier, so each response carries exactly one attribute. */
static void handle_data_source(const uint8_t *p, uint16_t len)
{
    TickType_t now = xTaskGetTickCount();
    if (s_ds_len && (now - s_ds_last) > pdMS_TO_TICKS(DS_STALE_MS)) {
        s_ds_len = 0; /* drop a stale partial response */
    }
    s_ds_last = now;
    if (s_ds_len + len > DS_BUF_SIZE) {
        ESP_LOGW(TAG, "data source overflow, resetting");
        s_ds_len = 0;
        return;
    }
    memcpy(&s_ds_buf[s_ds_len], p, len);
    s_ds_len += len;

    while (s_ds_len >= 8) {
        if (s_ds_buf[0] != CMD_GET_NOTIF_ATTRS) {
            s_ds_len = 0;
            return;
        }
        uint16_t attr_len = s_ds_buf[6] | (s_ds_buf[7] << 8);
        uint16_t total = 8 + attr_len;
        if (s_ds_len < total) {
            return; /* wait for more fragments */
        }
        uint32_t uid = s_ds_buf[1] | (s_ds_buf[2] << 8) | (s_ds_buf[3] << 16) | ((uint32_t)s_ds_buf[4] << 24);
        char app_id[64];
        uint16_t n = attr_len < sizeof(app_id) - 1 ? attr_len : sizeof(app_id) - 1;
        memcpy(app_id, &s_ds_buf[8], n);
        app_id[n] = '\0';

        uint8_t cat = NOTIFY_CAT_OTHER;
        if (!pending_take(uid, &cat)) {
            ESP_LOGW(TAG, "response for unknown uid=%lu", (unsigned long)uid);
        }
        notify_post(app_id, cat, NOTIFY_SRC_IOS);

        memmove(s_ds_buf, &s_ds_buf[total], s_ds_len - total);
        s_ds_len -= total;
    }
}

bool ancs_on_notify_rx(uint16_t conn_handle, uint16_t attr_handle, struct os_mbuf *om)
{
    if (!s.ready || om == NULL || conn_handle != s.conn ||
        (attr_handle != s.ns_val && attr_handle != s.ds_val)) {
        return false;
    }
    uint8_t buf[DS_BUF_SIZE];
    uint16_t len = OS_MBUF_PKTLEN(om);
    if (len > sizeof(buf)) {
        len = sizeof(buf);
    }
    if (os_mbuf_copydata(om, 0, len, buf) != 0) {
        return true;
    }
    if (attr_handle == s.ns_val) {
        handle_notification_source(conn_handle, buf, len);
    } else {
        handle_data_source(buf, len);
    }
    return true;
}
