#include "portal.h"
#include <string.h>
#include "web_server.h"
#include "settings.h"
#include "notify.h"
#include "net.h"
#include "esp_netif.h"      /* must precede dns_server.h (esp_ip4_addr_t) */
#include "dns_server.h"
#include "esp_wifi.h"
#include "esp_event.h"
#include "esp_mac.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/queue.h"

static const char *TAG = "portal";

static QueueHandle_t s_cmd;
static volatile bool s_active;
static volatile TickType_t s_last_activity;
static char s_ssid[33];
static dns_server_handle_t s_dns;
/* DHCP option 114 stores the pointer, so the URI must outlive the call. */
static char s_portal_uri[] = "http://" PORTAL_AP_IP;

static esp_err_t start(void)
{
    const char *pass = settings_get()->ap_pass;
    bool open = strlen(pass) < 8; /* WPA2 needs 8..63 chars */
    wifi_config_t ap = { 0 };
    strlcpy((char *)ap.ap.ssid, s_ssid, sizeof(ap.ap.ssid));
    ap.ap.ssid_len = strlen(s_ssid);
    ap.ap.channel = 6;
    ap.ap.max_connection = 2;
    ap.ap.authmode = open ? WIFI_AUTH_OPEN : WIFI_AUTH_WPA2_PSK;
    if (!open) {
        strlcpy((char *)ap.ap.password, pass, sizeof(ap.ap.password));
    }
    /* In APSTA mode the AP follows the home WiFi channel. */
    esp_err_t err = net_ap_start(&ap);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "AP start failed: %s", esp_err_to_name(err));
        return err;
    }

    /* Advertise the portal URL via DHCP (RFC 8910) so phones open it directly. */
    esp_netif_t *netif = net_ap_netif();
    esp_netif_dhcps_stop(netif);
    esp_netif_dhcps_option(netif, ESP_NETIF_OP_SET, ESP_NETIF_CAPTIVEPORTAL_URI, s_portal_uri,
                           strlen(s_portal_uri));
    esp_netif_dhcps_start(netif);

    err = web_server_start();
    if (err != ESP_OK) {
        net_ap_stop();
        return err;
    }
    dns_server_config_t dns_cfg = DNS_SERVER_CONFIG_SINGLE("*", "WIFI_AP_DEF");
    s_dns = start_dns_server(&dns_cfg);

    s_active = true;
    portal_touch();
    ESP_LOGI(TAG, "portal ON: WiFi \"%s\" (%s), http://%s", s_ssid,
             open ? "open" : "WPA2", PORTAL_AP_IP);
    notify_status(NOTIFY_STATUS_PORTAL_ON);
    return ESP_OK;
}

static void stop(void)
{
    if (s_dns) {
        stop_dns_server(s_dns);
        s_dns = NULL;
    }
    web_server_stop();
    net_ap_stop();
    s_active = false;
    ESP_LOGI(TAG, "portal OFF");
    notify_status(NOTIFY_STATUS_PORTAL_OFF);
}

static void portal_task(void *arg)
{
    for (;;) {
        bool on;
        if (xQueueReceive(s_cmd, &on, pdMS_TO_TICKS(5000)) == pdTRUE) {
            if (on && !s_active) {
                start();
            } else if (!on && s_active) {
                stop();
            }
            continue;
        }
        if (s_active && (xTaskGetTickCount() - s_last_activity) > pdMS_TO_TICKS(PORTAL_IDLE_TIMEOUT_S * 1000)) {
            ESP_LOGI(TAG, "idle for %d s, closing portal", PORTAL_IDLE_TIMEOUT_S);
            stop();
        }
    }
}

esp_err_t portal_init(void)
{
    uint8_t mac[6];
    esp_read_mac(mac, ESP_MAC_WIFI_SOFTAP);
    snprintf(s_ssid, sizeof(s_ssid), "DeepPulse-%02X%02X", mac[4], mac[5]);

    s_cmd = xQueueCreate(4, sizeof(bool));
    if (s_cmd == NULL) {
        return ESP_ERR_NO_MEM;
    }
    /* Stack: WiFi start/stop and httpd lifecycle run here. */
    if (xTaskCreate(portal_task, "portal", 4096, NULL, 3, NULL) != pdPASS) {
        return ESP_ERR_NO_MEM;
    }
    return ESP_OK;
}

void portal_request(bool on)
{
    xQueueSend(s_cmd, &on, 0);
}

bool portal_active(void)
{
    return s_active;
}

const char *portal_ssid(void)
{
    return s_ssid;
}

void portal_touch(void)
{
    s_last_activity = xTaskGetTickCount();
}
