#pragma once
#include <stdbool.h>
#include "esp_err.h"

/* Configuration portal.
 * Starts a WiFi access point "DeepPulse-XXXX" + captive DNS + web server
 * (see web_server.c). WiFi is only on while the portal is active; it switches
 * off by itself after PORTAL_IDLE_TIMEOUT_S without web activity.
 * Toggle: hold the button 3 s, console "portal on|off", or "Salir" in the page. */

#define PORTAL_IDLE_TIMEOUT_S  600
#define PORTAL_AP_IP           "192.168.4.1"

esp_err_t portal_init(void);
void portal_request(bool on);     /* asynchronous, safe from any task (also HTTP handlers) */
bool portal_active(void);
const char *portal_ssid(void);
void portal_touch(void);          /* web activity: resets the idle timeout */
