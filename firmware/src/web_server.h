#pragma once
#include "esp_err.h"

/* HTTP server for the configuration portal (only runs while the portal is on).
 *
 *   GET  /              portal page (src/web/index.html, embedded)
 *   GET  /api/state     same as POST /api/get
 *   POST /api/<cmd>     config_api command, body = x-www-form-urlencoded arguments
 *                       (set, test, time, scan, ota_check, ota_install, forget,
 *                        portal_exit, reboot; see config_api.h)
 * Any other URL redirects to "/" (captive portal detection on iOS/Android). */
esp_err_t web_server_start(void);
void web_server_stop(void);
