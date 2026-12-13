#include "net.h"
#include <string.h>
#include "settings.h"
#include "jsonq.h"
#include "esp_netif.h"
#include "esp_wifi.h"
#include "esp_event.h"
#include "esp_log.h"
#include "esp_sntp.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/event_groups.h"
#include "freertos/timers.h"

static const char *TAG = "net";

#define BIT_CONNECTED   BIT0
#define RETRY_MIN_MS    2000
#define RETRY_MAX_MS    300000   /* 5 min between attempts once it keeps failing */
#define SCAN_MAX_APS    16

static SemaphoreHandle_t s_lock;
static EventGroupHandle_t s_events;
static TimerHandle_t s_retry_timer;
static esp_netif_t *s_netif_ap, *s_netif_sta;
static bool s_wifi_started;
static bool s_want_ap, s_want_sta;
static volatile net_sta_state_t s_sta_state = NET_STA_OFF;
static uint32_t s_retry_ms = RETRY_MIN_MS;
static bool s_sntp_started;

static bool sta_needed(void)
{
    const settings_t *st = settings_get();
    return st->wifi_en && settings_wifi_configured() && (st->slack_en || st->auto_update);
}

static void start_sntp(void)
{
    if (s_sntp_started) {
        return;
    }
    esp_sntp_setoperatingmode(ESP_SNTP_OPMODE_POLL);
    esp_sntp_setservername(0, "pool.ntp.org");
    esp_sntp_setservername(1, "time.google.com");
    esp_sntp_init();
    s_sntp_started = true;
}

static void retry_cb(TimerHandle_t t)
{
    if (s_want_sta && s_sta_state != NET_STA_CONNECTED) {
        s_sta_state = NET_STA_CONNECTING;
        esp_wifi_connect();
    }
}

static void on_wifi_event(void *arg, esp_event_base_t base, int32_t id, void *data)
{
    if (base == WIFI_EVENT && id == WIFI_EVENT_STA_START) {
        if (s_want_sta) {
            s_sta_state = NET_STA_CONNECTING;
            esp_wifi_connect();
        }
    } else if (base == WIFI_EVENT && id == WIFI_EVENT_STA_DISCONNECTED) {
        const wifi_event_sta_disconnected_t *d = data;
        xEventGroupClearBits(s_events, BIT_CONNECTED);
        if (!s_want_sta) {
            s_sta_state = NET_STA_OFF;
            return;
        }
        bool auth = d->reason == WIFI_REASON_AUTH_FAIL || d->reason == WIFI_REASON_4WAY_HANDSHAKE_TIMEOUT ||
                    d->reason == WIFI_REASON_NO_AP_FOUND || d->reason == WIFI_REASON_HANDSHAKE_TIMEOUT;
        s_sta_state = auth ? NET_STA_FAILED : NET_STA_CONNECTING;
        ESP_LOGW(TAG, "home WiFi disconnected (reason %d), retry in %lu s", d->reason,
                 (unsigned long)(s_retry_ms / 1000));
        xTimerChangePeriod(s_retry_timer, pdMS_TO_TICKS(s_retry_ms), 0);
        xTimerStart(s_retry_timer, 0);
        s_retry_ms = s_retry_ms * 2 > RETRY_MAX_MS ? RETRY_MAX_MS : s_retry_ms * 2;
    } else if (base == IP_EVENT && id == IP_EVENT_STA_GOT_IP) {
        const ip_event_got_ip_t *e = data;
        ESP_LOGI(TAG, "home WiFi connected, IP " IPSTR, IP2STR(&e->ip_info.ip));
        s_sta_state = NET_STA_CONNECTED;
        s_retry_ms = RETRY_MIN_MS;
        xEventGroupSetBits(s_events, BIT_CONNECTED);
        start_sntp();
    }
}

/* Applies s_want_ap / s_want_sta. Caller holds s_lock. */
static esp_err_t apply_mode(void)
{
    wifi_mode_t mode = s_want_ap ? (s_want_sta ? WIFI_MODE_APSTA : WIFI_MODE_AP)
                                 : (s_want_sta ? WIFI_MODE_STA : WIFI_MODE_NULL);
    if (mode == WIFI_MODE_NULL) {
        if (s_wifi_started) {
            esp_wifi_stop();
            s_wifi_started = false;
        }
        s_sta_state = NET_STA_OFF;
        xEventGroupClearBits(s_events, BIT_CONNECTED);
        return ESP_OK;
    }

    wifi_mode_t cur = WIFI_MODE_NULL;
    esp_wifi_get_mode(&cur);
    bool had_sta = s_wifi_started && (cur == WIFI_MODE_STA || cur == WIFI_MODE_APSTA);
    esp_err_t err = esp_wifi_set_mode(mode);
    if (err != ESP_OK) {
        return err;
    }
    if (s_want_sta) {
        const settings_t *st = settings_get();
        wifi_config_t sta = { 0 };
        strlcpy((char *)sta.sta.ssid, st->wifi_ssid, sizeof(sta.sta.ssid));
        strlcpy((char *)sta.sta.password, st->wifi_pass, sizeof(sta.sta.password));
        sta.sta.threshold.authmode = st->wifi_pass[0] ? WIFI_AUTH_WPA_PSK : WIFI_AUTH_OPEN;
        sta.sta.pmf_cfg.capable = true;
        sta.sta.scan_method = WIFI_ALL_CHANNEL_SCAN;
        sta.sta.sort_method = WIFI_CONNECT_AP_BY_SIGNAL;
        esp_wifi_set_config(WIFI_IF_STA, &sta);
    } else {
        s_sta_state = NET_STA_OFF;
        xEventGroupClearBits(s_events, BIT_CONNECTED);
    }
    if (!s_wifi_started) {
        err = esp_wifi_start();   /* STA_START event triggers the first connect */
        if (err != ESP_OK) {
            return err;
        }
        s_wifi_started = true;
        esp_wifi_set_ps(WIFI_PS_MIN_MODEM);   /* needed for WiFi/BLE coexistence */
    } else if (s_want_sta && !had_sta) {
        s_sta_state = NET_STA_CONNECTING;
        esp_wifi_connect();
    }
    return ESP_OK;
}

esp_err_t net_init(void)
{
    s_lock = xSemaphoreCreateMutex();
    s_events = xEventGroupCreate();
    s_retry_timer = xTimerCreate("wifi_retry", pdMS_TO_TICKS(RETRY_MIN_MS), pdFALSE, NULL, retry_cb);
    if (!s_lock || !s_events || !s_retry_timer) {
        return ESP_ERR_NO_MEM;
    }
    esp_err_t err = esp_netif_init();
    if (err != ESP_OK) {
        return err;
    }
    err = esp_event_loop_create_default();
    if (err != ESP_OK && err != ESP_ERR_INVALID_STATE) {
        return err;
    }
    s_netif_ap = esp_netif_create_default_wifi_ap();
    s_netif_sta = esp_netif_create_default_wifi_sta();
    esp_netif_set_hostname(s_netif_sta, "deeppulse");
    wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
    err = esp_wifi_init(&cfg);
    if (err != ESP_OK) {
        return err;
    }
    esp_wifi_set_storage(WIFI_STORAGE_RAM);   /* credentials live in our settings */
    esp_event_handler_register(WIFI_EVENT, ESP_EVENT_ANY_ID, on_wifi_event, NULL);
    esp_event_handler_register(IP_EVENT, IP_EVENT_STA_GOT_IP, on_wifi_event, NULL);
    net_reconfigure();
    return ESP_OK;
}

void net_reconfigure(void)
{
    xSemaphoreTake(s_lock, portMAX_DELAY);
    bool want = sta_needed();
    bool reconnect_now = false;
    if (want && s_want_sta && s_sta_state != NET_STA_OFF) {
        /* Credentials may have changed: reconnect with the new ones. When
         * connected, the disconnect event schedules the retry. When waiting
         * out a backoff there is no such event: cancel the pending (possibly
         * minutes-long) retry and connect right after the new config is set. */
        s_retry_ms = RETRY_MIN_MS;
        if (s_sta_state != NET_STA_CONNECTED) {
            xTimerStop(s_retry_timer, 0);
            reconnect_now = true;
        }
        esp_wifi_disconnect();
    } else if (!want && s_want_sta) {
        s_want_sta = false;
        esp_wifi_disconnect();
    } else {
        s_want_sta = want;
    }
    esp_err_t err = apply_mode();
    if (err == ESP_OK && reconnect_now) {
        s_sta_state = NET_STA_CONNECTING;
        esp_wifi_connect();
    }
    xSemaphoreGive(s_lock);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "wifi mode change failed: %s", esp_err_to_name(err));
    }
    if (!want) {
        ESP_LOGI(TAG, "home WiFi %s", !settings_get()->wifi_en          ? "turned off by the user"
                                       : settings_wifi_configured() ? "not needed (Slack and updates off)"
                                                                    : "not configured");
    }
}

esp_err_t net_ap_start(const wifi_config_t *ap_cfg)
{
    xSemaphoreTake(s_lock, portMAX_DELAY);
    s_want_ap = true;
    esp_err_t err = apply_mode();
    if (err == ESP_OK) {
        wifi_config_t c = *ap_cfg;
        err = esp_wifi_set_config(WIFI_IF_AP, &c);
    }
    xSemaphoreGive(s_lock);
    return err;
}

void net_ap_stop(void)
{
    xSemaphoreTake(s_lock, portMAX_DELAY);
    s_want_ap = false;
    apply_mode();
    xSemaphoreGive(s_lock);
}

void *net_ap_netif(void)
{
    return s_netif_ap;
}

net_sta_state_t net_sta_state(void)
{
    return s_sta_state;
}

const char *net_sta_state_str(net_sta_state_t s)
{
    switch (s) {
    case NET_STA_CONNECTING: return "connecting";
    case NET_STA_CONNECTED:  return "connected";
    case NET_STA_FAILED:     return "failed";
    default:                 return "off";
    }
}

bool net_sta_connected(void)
{
    return s_sta_state == NET_STA_CONNECTED;
}

bool net_wait_connected(int timeout_ms)
{
    return xEventGroupWaitBits(s_events, BIT_CONNECTED, pdFALSE, pdTRUE, pdMS_TO_TICKS(timeout_ms)) &
           BIT_CONNECTED;
}

void net_sta_ip(char *out, size_t n)
{
    esp_netif_ip_info_t ip;
    if (net_sta_connected() && esp_netif_get_ip_info(s_netif_sta, &ip) == ESP_OK) {
        snprintf(out, n, IPSTR, IP2STR(&ip.ip));
    } else if (n) {
        out[0] = '\0';
    }
}

int net_sta_rssi(void)
{
    wifi_ap_record_t ap;
    if (net_sta_connected() && esp_wifi_sta_get_ap_info(&ap) == ESP_OK) {
        return ap.rssi;
    }
    return 0;
}

esp_err_t net_scan_json(char *out, size_t n)
{
    xSemaphoreTake(s_lock, portMAX_DELAY);
    bool started_here = false;
    if (!s_wifi_started) {
        /* Temporarily bring up STA just for the scan. */
        esp_wifi_set_mode(WIFI_MODE_STA);
        if (esp_wifi_start() != ESP_OK) {
            xSemaphoreGive(s_lock);
            return ESP_FAIL;
        }
        started_here = true;
    } else {
        wifi_mode_t m;
        esp_wifi_get_mode(&m);
        if (m == WIFI_MODE_AP) {
            esp_wifi_set_mode(WIFI_MODE_APSTA);
        }
    }
    wifi_scan_config_t sc = { .show_hidden = false };
    esp_err_t err = esp_wifi_scan_start(&sc, true);
    uint16_t count = SCAN_MAX_APS;
    wifi_ap_record_t *aps = calloc(SCAN_MAX_APS, sizeof(wifi_ap_record_t));
    if (err == ESP_OK && aps) {
        err = esp_wifi_scan_get_ap_records(&count, aps);
    } else if (!aps) {
        err = ESP_ERR_NO_MEM;
    }
    if (started_here) {
        esp_wifi_stop();
    } else {
        apply_mode();   /* back to AP-only if STA was not wanted */
    }
    xSemaphoreGive(s_lock);

    size_t o = snprintf(out, n, "[");
    for (uint16_t i = 0; err == ESP_OK && i < count && o < n; i++) {
        if (aps[i].ssid[0] == '\0') {
            continue;
        }
        bool dup = false;   /* same SSID from several APs: keep the strongest (sorted by RSSI) */
        for (uint16_t j = 0; j < i; j++) {
            if (!strcmp((char *)aps[j].ssid, (char *)aps[i].ssid)) {
                dup = true;
                break;
            }
        }
        if (dup) {
            continue;
        }
        char ssid[2 * 33 + 8];
        jsonq_escape(ssid, sizeof(ssid), (char *)aps[i].ssid);
        o += snprintf(out + o, n - o, "%s{\"ssid\":\"%s\",\"rssi\":%d,\"open\":%s}", o > 1 ? "," : "", ssid,
                      aps[i].rssi, aps[i].authmode == WIFI_AUTH_OPEN ? "true" : "false");
    }
    if (o < n) {
        o += snprintf(out + o, n - o, "]");
    }
    free(aps);
    if (err == ESP_OK && o >= n) {
        err = ESP_ERR_INVALID_SIZE;
    }
    return err;
}
