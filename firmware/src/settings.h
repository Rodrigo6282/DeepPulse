#pragma once
#include <stdbool.h>
#include <stdint.h>
#include "esp_err.h"
#include "outputs.h"

/* User settings persisted in NVS (namespace "dp_cfg"):
 *   "glob"      global options (versioned blob, v1 is migrated)
 *   "r_<rule>"  per-rule overrides of the notify rules
 *   "wifi"      home WiFi credentials (Slack direct + OTA)
 *   "slack"     Slack app-level token (xapp-...)
 * Edited from the portal and from the mobile app (config_api.c). */

#define SETTINGS_AP_PASS_MAX     64
#define SETTINGS_WIFI_SSID_MAX   32
#define SETTINGS_WIFI_PASS_MAX   64
#define SETTINGS_SLACK_TOKEN_MAX 160

typedef struct {
    /* LED */
    uint8_t brightness;         /* 5..100 % */
    /* Alert outputs */
    bool sound;                 /* buzzer outputs enabled */
    uint8_t volume;             /* 10..100 % buzzer PWM duty */
    bool vibrate;               /* motor outputs enabled */
    uint8_t vib_intensity;      /* 10..100 % motor PWM duty */
    out_type_t out_j2;          /* what is connected to J2 */
    out_type_t out_tp4;         /* what is connected to TP4 (rework) */
    /* Quiet hours: LED only */
    bool quiet_en;
    uint8_t quiet_start;        /* hour 0..23 */
    uint8_t quiet_end;          /* hour 0..23, may wrap past midnight */
    int16_t tz_offset_min;      /* local time = UTC + offset */
    /* Portal */
    char ap_pass[SETTINGS_AP_PASS_MAX + 1];   /* empty = open network */
    /* Internet features */
    bool auto_update;           /* OTA: check GitHub releases and install */
    bool wifi_en;               /* home WiFi allowed; off = longer battery life */
    bool slack_en;              /* Slack direct (Socket Mode), off by default */
    char wifi_ssid[SETTINGS_WIFI_SSID_MAX + 1];
    char wifi_pass[SETTINGS_WIFI_PASS_MAX + 1];
    char slack_token[SETTINGS_SLACK_TOKEN_MAX + 1];
} settings_t;

esp_err_t settings_init(void);      /* loads everything (call before outputs_init) */
settings_t *settings_get(void);
esp_err_t settings_save(void);      /* saves globals, rules and secrets */
esp_err_t settings_reset(void);     /* erases stored settings (defaults on next boot) */

bool settings_wifi_configured(void);
bool settings_time_valid(void);
bool settings_in_quiet_hours(void);
/* Local hour/minute, false if the clock was never set since boot. */
bool settings_local_time(int *hour, int *minute);
