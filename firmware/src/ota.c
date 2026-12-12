#include "ota.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include "version.h"
#include "settings.h"
#include "charger.h"
#include "net.h"
#include "esp_http_client.h"
#include "esp_https_ota.h"
#include "esp_crt_bundle.h"
#include "esp_app_desc.h"
#include "esp_system.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/queue.h"

static const char *TAG = "ota";

#define URL_BASE          "https://github.com/" OTA_REPO "/releases/latest/download/"
#define FIRST_CHECK_MS    (3 * 60 * 1000)
#define RETRY_PENDING_MS  (10 * 60 * 1000)
#define HTTP_RX_BUF       4096   /* GitHub redirects to a very long signed URL */
#define HTTP_TX_BUF       2048

typedef struct {
    bool install;
    bool force;
} ota_cmd_t;

static QueueHandle_t s_cmd;
static volatile ota_state_t s_state = OTA_IDLE;
static char s_latest[16];
static volatile int s_progress;
static char s_error[64];

const char *ota_state_str(ota_state_t s)
{
    switch (s) {
    case OTA_CHECKING:    return "checking";
    case OTA_UP_TO_DATE:  return "up_to_date";
    case OTA_AVAILABLE:   return "available";
    case OTA_DOWNLOADING: return "downloading";
    case OTA_REBOOTING:   return "rebooting";
    case OTA_ERROR:       return "error";
    default:              return "idle";
    }
}

int ota_version_cmp(const char *a, const char *b)
{
    for (int i = 0; i < 3; i++) {
        long x = strtol(a, (char **)&a, 10);
        long y = strtol(b, (char **)&b, 10);
        if (x != y) {
            return x < y ? -1 : 1;
        }
        if (*a == '.') a++;
        if (*b == '.') b++;
    }
    return 0;
}

static bool valid_version(const char *v)
{
    int dots = 0;
    if (!isdigit((unsigned char)*v)) {
        return false;
    }
    for (; *v; v++) {
        if (*v == '.') {
            dots++;
        } else if (!isdigit((unsigned char)*v)) {
            return false;
        }
    }
    return dots == 2;
}

static void set_error(const char *msg, esp_err_t err)
{
    snprintf(s_error, sizeof(s_error), "%s (%s)", msg, esp_err_to_name(err));
    s_state = OTA_ERROR;
    ESP_LOGW(TAG, "%s", s_error);
}

static bool usb_powered(void)
{
    charger_state_t c = charger_get_state(NULL, NULL);
    return c == CHG_STATE_CHARGING || c == CHG_STATE_COMPLETE;
}

typedef struct {
    char buf[24];
    size_t len;
} small_body_t;

static esp_err_t on_http(esp_http_client_event_t *e)
{
    small_body_t *b = e->user_data;
    /* Ignore bodies of the intermediate redirects. */
    if (e->event_id == HTTP_EVENT_ON_DATA && b && esp_http_client_get_status_code(e->client) == 200) {
        size_t room = sizeof(b->buf) - 1 - b->len;
        size_t n = e->data_len < (int)room ? (size_t)e->data_len : room;
        memcpy(b->buf + b->len, e->data, n);
        b->len += n;
    }
    return ESP_OK;
}

static void base_http_config(esp_http_client_config_t *c, const char *url)
{
    memset(c, 0, sizeof(*c));
    c->url = url;
    c->crt_bundle_attach = esp_crt_bundle_attach;
    c->timeout_ms = 15000;
    c->buffer_size = HTTP_RX_BUF;
    c->buffer_size_tx = HTTP_TX_BUF;
    c->max_redirection_count = 5;
    c->user_agent = "DeepPulse/" DP_FW_VERSION;
    c->keep_alive_enable = true;
}

/* Downloads version.txt into s_latest. */
static esp_err_t fetch_latest_version(void)
{
    small_body_t body = { 0 };
    esp_http_client_config_t c;
    base_http_config(&c, URL_BASE OTA_ASSET_VERSION);
    c.event_handler = on_http;
    c.user_data = &body;
    esp_http_client_handle_t h = esp_http_client_init(&c);
    if (!h) {
        return ESP_ERR_NO_MEM;
    }
    esp_err_t err = esp_http_client_perform(h);
    int status = esp_http_client_get_status_code(h);
    esp_http_client_cleanup(h);
    if (err != ESP_OK) {
        return err;
    }
    if (status != 200) {
        ESP_LOGW(TAG, "version.txt: HTTP %d", status);
        return status == 404 ? ESP_ERR_NOT_FOUND : ESP_FAIL;
    }
    body.buf[body.len] = '\0';
    char *v = body.buf;
    while (*v == 'v' || isspace((unsigned char)*v)) v++;
    char *end = v + strlen(v);
    while (end > v && isspace((unsigned char)end[-1])) *--end = '\0';
    if (!valid_version(v)) {
        return ESP_ERR_INVALID_RESPONSE;
    }
    strlcpy(s_latest, v, sizeof(s_latest));
    return ESP_OK;
}

static esp_err_t install(bool force)
{
    esp_http_client_config_t c;
    base_http_config(&c, URL_BASE OTA_ASSET_BIN);
    esp_https_ota_config_t oc = {
        .http_config = &c,
        .bulk_flash_erase = false,
    };
    esp_https_ota_handle_t h = NULL;
    s_progress = 0;
    s_state = OTA_DOWNLOADING;
    esp_err_t err = esp_https_ota_begin(&oc, &h);
    if (err != ESP_OK) {
        set_error("download failed", err);
        return err;
    }

    esp_app_desc_t desc;
    err = esp_https_ota_get_img_desc(h, &desc);
    if (err == ESP_OK && strcmp(desc.project_name, esp_app_get_description()->project_name) != 0) {
        ESP_LOGE(TAG, "image is \"%s\", not DeepPulse firmware", desc.project_name);
        err = ESP_ERR_INVALID_VERSION;
    } else if (err == ESP_OK && !force && ota_version_cmp(desc.version, DP_FW_VERSION) <= 0) {
        ESP_LOGW(TAG, "image version %s is not newer than %s", desc.version, DP_FW_VERSION);
        err = ESP_ERR_INVALID_VERSION;
    }
    if (err != ESP_OK) {
        esp_https_ota_abort(h);
        set_error("invalid image", err);
        return err;
    }
    ESP_LOGI(TAG, "installing %s ...", desc.version);

    int total = esp_https_ota_get_image_size(h);
    while ((err = esp_https_ota_perform(h)) == ESP_ERR_HTTPS_OTA_IN_PROGRESS) {
        int got = esp_https_ota_get_image_len_read(h);
        if (total > 0) {
            int p = (int)((int64_t)got * 100 / total);
            if (p / 10 != s_progress / 10) {
                ESP_LOGI(TAG, "%d %%", p);
            }
            s_progress = p;
        }
    }
    if (err != ESP_OK || !esp_https_ota_is_complete_data_received(h)) {
        esp_https_ota_abort(h);
        set_error("download interrupted", err != ESP_OK ? err : ESP_ERR_INVALID_SIZE);
        return ESP_FAIL;
    }
    err = esp_https_ota_finish(h);
    if (err != ESP_OK) {
        set_error("image rejected", err);
        return err;
    }
    s_progress = 100;
    s_state = OTA_REBOOTING;
    ESP_LOGI(TAG, "update installed, rebooting into %s", desc.version);
    vTaskDelay(pdMS_TO_TICKS(1500));
    esp_restart();
    return ESP_OK;
}

static void run(bool want_install, bool force)
{
    if (!net_sta_connected()) {
        snprintf(s_error, sizeof(s_error), "no home WiFi connection");
        s_state = OTA_ERROR;
        return;
    }
    s_state = OTA_CHECKING;
    s_error[0] = '\0';
    esp_err_t err = fetch_latest_version();
    if (err != ESP_OK) {
        set_error(err == ESP_ERR_NOT_FOUND ? "no release published" : "check failed", err);
        return;
    }
    if (ota_version_cmp(s_latest, DP_FW_VERSION) <= 0) {
        ESP_LOGI(TAG, "up to date (%s, latest %s)", DP_FW_VERSION, s_latest);
        s_state = OTA_UP_TO_DATE;
        return;
    }
    ESP_LOGI(TAG, "new version %s available (running %s)", s_latest, DP_FW_VERSION);
    s_state = OTA_AVAILABLE;
    if (!want_install) {
        return;
    }
    if (!force && !usb_powered()) {
        ESP_LOGI(TAG, "waiting for USB power to install");
        return;
    }
    install(false);
}

static void ota_task(void *arg)
{
    TickType_t next_check = 0;    /* 0 = not scheduled yet */
    for (;;) {
        ota_cmd_t cmd;
        if (xQueueReceive(s_cmd, &cmd, pdMS_TO_TICKS(30000)) == pdTRUE) {
            run(cmd.install, cmd.force);
            continue;
        }
        const settings_t *st = settings_get();
        if (!st->auto_update || !net_sta_connected()) {
            next_check = 0;
            continue;
        }
        TickType_t now = xTaskGetTickCount();
        if (next_check == 0) {
            next_check = now + pdMS_TO_TICKS(FIRST_CHECK_MS);
        }
        if ((int32_t)(now - next_check) < 0) {
            continue;
        }
        run(true, false);
        /* Found but not installed (no USB): look again sooner. */
        next_check = now + (s_state == OTA_AVAILABLE ? pdMS_TO_TICKS(RETRY_PENDING_MS)
                                                     : pdMS_TO_TICKS(OTA_CHECK_PERIOD_H * 3600 * 1000UL));
    }
}

esp_err_t ota_init(void)
{
    s_cmd = xQueueCreate(2, sizeof(ota_cmd_t));
    if (!s_cmd) {
        return ESP_ERR_NO_MEM;
    }
    /* TLS handshake + flash writes need a generous stack. */
    if (xTaskCreate(ota_task, "ota", 8192, NULL, 2, NULL) != pdPASS) {
        return ESP_ERR_NO_MEM;
    }
    return ESP_OK;
}

void ota_request(bool install_now, bool force)
{
    ota_cmd_t c = { .install = install_now, .force = force };
    xQueueSend(s_cmd, &c, 0);
}

ota_state_t ota_state(void)
{
    return s_state;
}

size_t ota_status_json(char *out, size_t n)
{
    return snprintf(out, n, "{\"state\":\"%s\",\"current\":\"%s\",\"latest\":\"%s\",\"progress\":%d,\"error\":\"%s\"}",
                    ota_state_str(s_state), DP_FW_VERSION, s_latest, s_progress, s_error);
}
