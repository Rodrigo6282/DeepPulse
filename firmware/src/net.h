#pragma once
#include <stdbool.h>
#include <stddef.h>
#include "esp_err.h"
#include "esp_wifi_types.h"

/* WiFi manager. Owns esp_wifi and both netifs.
 *  - STA: home WiFi, only when credentials exist AND something needs internet
 *    (Slack direct or automatic updates). Reconnects with backoff. Sets the
 *    clock by SNTP once connected.
 *  - AP: the configuration portal (portal.c asks for it).
 * The mode is OFF / STA / AP / APSTA depending on what is wanted. */

typedef enum {
    NET_STA_OFF = 0,        /* not wanted or no credentials */
    NET_STA_CONNECTING,
    NET_STA_CONNECTED,      /* has an IP */
    NET_STA_FAILED,         /* wrong password / SSID not found, retrying slowly */
} net_sta_state_t;

esp_err_t net_init(void);
/* Re-reads settings (credentials, features) and adjusts the STA side. */
void net_reconfigure(void);
/* Portal side. ap_cfg is copied. */
esp_err_t net_ap_start(const wifi_config_t *ap_cfg);
void net_ap_stop(void);
void *net_ap_netif(void);   /* esp_netif_t* of the AP, for DHCP options */

net_sta_state_t net_sta_state(void);
const char *net_sta_state_str(net_sta_state_t s);
bool net_sta_connected(void);
/* Blocks until connected or timeout. */
bool net_wait_connected(int timeout_ms);
void net_sta_ip(char *out, size_t n);
int net_sta_rssi(void);     /* dBm, 0 if not connected */

/* Scans nearby networks and writes a JSON array [{"ssid":"..","rssi":-50,"open":false},...]. */
esp_err_t net_scan_json(char *out, size_t n);
