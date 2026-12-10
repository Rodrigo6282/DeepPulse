#pragma once
#include <stdbool.h>
#include <stdint.h>
#include "esp_err.h"

/* User settings persisted in NVS (namespace "dp_cfg"):
 *  - global options below (blob "glob")
 *  - per-rule overrides of the notify rules (blob "r_<rule key>")
 * Edited from the portal; defaults apply when nothing is stored. */

#define SETTINGS_AP_PASS_MAX 64

typedef struct {
    uint8_t brightness;         /* 5..100 % */
    bool sound;                 /* buzzer on/off (active buzzer: no volume control) */
    bool quiet_en;              /* quiet hours: LED only, no sound */
    uint8_t quiet_start;        /* hour 0..23 */
    uint8_t quiet_end;          /* hour 0..23, may wrap past midnight */
    int16_t tz_offset_min;      /* local time = UTC + offset (set by the portal's browser) */
    char ap_pass[SETTINGS_AP_PASS_MAX + 1]; /* portal WiFi password, empty = open network */
} settings_t;

esp_err_t settings_init(void);      /* loads globals and rule overrides */
settings_t *settings_get(void);
esp_err_t settings_save(void);      /* saves globals and every rule */
esp_err_t settings_reset(void);     /* erases stored settings (defaults on next boot) */

bool settings_time_valid(void);
bool settings_in_quiet_hours(void);
/* Local hour/minute, false if the clock was never set since boot. */
bool settings_local_time(int *hour, int *minute);
