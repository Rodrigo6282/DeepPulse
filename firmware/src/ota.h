#pragma once
#include <stdbool.h>
#include <stddef.h>
#include "esp_err.h"

/* Firmware updates from GitHub Releases (repository is public).
 *
 * Each release publishes two assets (see .github/workflows/release.yml):
 *   version.txt          e.g. "0.4.1"
 *   deeppulse-revA.bin   the application image
 * and the device uses GitHub's stable "latest" links:
 *   https://github.com/<repo>/releases/latest/download/<asset>
 *
 * With auto_update on and home WiFi connected it checks a few minutes after
 * connecting and then every OTA_CHECK_PERIOD_H hours. A newer version is
 * installed automatically only while USB power is present (charging or charge
 * complete), so a flat battery cannot interrupt the flash write.
 * The image must report project "deeppulse_fw" and a newer version, and the
 * new firmware must boot and confirm itself (main.c), otherwise the bootloader
 * rolls back. Images are not signed yet: see docs/ota.md. */

#define OTA_REPO            "Rodrigo6282/DeepPulse"
#define OTA_ASSET_BIN       "deeppulse-revA.bin"
#define OTA_ASSET_VERSION   "version.txt"
#define OTA_CHECK_PERIOD_H  6

typedef enum {
    OTA_IDLE = 0,
    OTA_CHECKING,
    OTA_UP_TO_DATE,
    OTA_AVAILABLE,      /* newer version found, waiting (no USB power or auto off) */
    OTA_DOWNLOADING,
    OTA_REBOOTING,
    OTA_ERROR,
} ota_state_t;

esp_err_t ota_init(void);
/* Asynchronous. install=false only checks. force skips the USB-power rule. */
void ota_request(bool install, bool force);
ota_state_t ota_state(void);
const char *ota_state_str(ota_state_t s);
/* {"state":"..","latest":"..","progress":0..100,"error":".."} */
size_t ota_status_json(char *out, size_t n);
/* Compares "a.b.c" strings: <0, 0, >0. */
int ota_version_cmp(const char *a, const char *b);
