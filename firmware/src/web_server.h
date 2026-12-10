#pragma once
#include "esp_err.h"

/* HTTP server for the configuration portal (only runs while the portal is on).
 *
 *   GET  /              portal page (src/web/index.html, embedded)
 *   GET  /api/state     status + settings + rules (JSON)
 *   POST /api/config    save settings and rules (application/x-www-form-urlencoded)
 *   POST /api/test      rule=<key>: play a rule
 *   POST /api/time      epoch=<s>&tz=<min>: set clock from the browser
 *   POST /api/forget    delete paired phones
 *   POST /api/exit      close the portal
 * Any other URL redirects to "/" (captive portal detection on iOS/Android). */
esp_err_t web_server_start(void);
void web_server_stop(void);
