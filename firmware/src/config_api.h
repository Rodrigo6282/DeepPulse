#pragma once
#include <stddef.h>
#include "esp_err.h"

/* Configuration API shared by the portal (HTTP, web_server.c) and the mobile
 * app (BLE Control/Response characteristics, dp_ble.c).
 *
 * A request is a command name plus an x-www-form-urlencoded argument string:
 *   get                          full state (JSON, never includes secrets)
 *   set     <key>=<value>&...    partial update: only the keys sent change;
 *                                every key is validated before anything is applied
 *   test    rule=<key>           play a rule
 *   time    epoch=<s>&tz=<min>   set the clock (and the time zone)
 *   scan                         nearby WiFi networks
 *   ota_check                    look for a new release (no install)
 *   ota_install                  install the latest release now (even on battery)
 *   forget                       delete paired phones
 *   portal_exit                  close the portal
 *   reboot
 * The response is always JSON: {"ok":true,...} or {"ok":false,"error":"..."}.
 * Keys for "set" are listed in docs/config_api.md. */

#define CONFIG_API_RESP_MAX 3072

/* Fills resp (CONFIG_API_RESP_MAX bytes) and returns its length. */
size_t config_api_command(const char *cmd, const char *args, char *resp, size_t n);
/* Decodes %XX and '+' in place. */
void config_api_url_decode(char *s);
