#include "settings.h"
#include <string.h>
#include <time.h>
#include <sys/time.h>
#include "notify.h"
#include "nvs.h"
#include "esp_log.h"

static const char *TAG = "settings";

#define NVS_NS        "dp_cfg"
#define GLOB_VERSION  1
#define RULE_VERSION  1
#define DEFAULT_AP_PASS "deeppulse"

/* Stored layouts: keep a version byte first so formats can evolve. */
typedef struct {
    uint8_t version;
    uint8_t brightness;
    uint8_t sound;
    uint8_t quiet_en;
    uint8_t quiet_start;
    uint8_t quiet_end;
    int16_t tz_offset_min;
    char ap_pass[SETTINGS_AP_PASS_MAX + 1];
} glob_blob_t;

typedef struct {
    uint8_t version;
    uint8_t enabled, r, g, b, beeps, repeats;
    uint16_t beep_ms, gap_ms;
} rule_blob_t;

static settings_t s_settings = {
    .brightness = 100,
    .sound = true,
    .quiet_en = false,
    .quiet_start = 22,
    .quiet_end = 7,
    .tz_offset_min = 0,
    .ap_pass = DEFAULT_AP_PASS,
};

settings_t *settings_get(void)
{
    return &s_settings;
}

static void rule_key(char *out, size_t n, const char *key)
{
    snprintf(out, n, "r_%s", key);  /* NVS keys: max 15 chars */
}

esp_err_t settings_init(void)
{
    nvs_handle_t h;
    esp_err_t err = nvs_open(NVS_NS, NVS_READONLY, &h);
    if (err == ESP_ERR_NVS_NOT_FOUND) {
        ESP_LOGI(TAG, "no stored settings, using defaults");
        return ESP_OK;
    }
    if (err != ESP_OK) {
        return err;
    }

    glob_blob_t g;
    size_t len = sizeof(g);
    if (nvs_get_blob(h, "glob", &g, &len) == ESP_OK && len == sizeof(g) && g.version == GLOB_VERSION) {
        s_settings.brightness = g.brightness;
        s_settings.sound = g.sound;
        s_settings.quiet_en = g.quiet_en;
        s_settings.quiet_start = g.quiet_start;
        s_settings.quiet_end = g.quiet_end;
        s_settings.tz_offset_min = g.tz_offset_min;
        g.ap_pass[SETTINGS_AP_PASS_MAX] = '\0';
        strlcpy(s_settings.ap_pass, g.ap_pass, sizeof(s_settings.ap_pass));
    }

    for (size_t i = 0; i < notify_rule_count(); i++) {
        notify_rule_t *r = notify_rule_get_mut(i);
        char key[16];
        rule_key(key, sizeof(key), r->key);
        rule_blob_t b;
        len = sizeof(b);
        if (nvs_get_blob(h, key, &b, &len) == ESP_OK && len == sizeof(b) && b.version == RULE_VERSION) {
            r->enabled = b.enabled;
            r->r = b.r;
            r->g = b.g;
            r->b = b.b;
            r->beeps = b.beeps;
            r->repeats = b.repeats;
            r->beep_ms = b.beep_ms;
            r->gap_ms = b.gap_ms;
        }
    }
    nvs_close(h);
    ESP_LOGI(TAG, "settings loaded");
    return ESP_OK;
}

esp_err_t settings_save(void)
{
    nvs_handle_t h;
    esp_err_t err = nvs_open(NVS_NS, NVS_READWRITE, &h);
    if (err != ESP_OK) {
        return err;
    }
    glob_blob_t g = {
        .version = GLOB_VERSION,
        .brightness = s_settings.brightness,
        .sound = s_settings.sound,
        .quiet_en = s_settings.quiet_en,
        .quiet_start = s_settings.quiet_start,
        .quiet_end = s_settings.quiet_end,
        .tz_offset_min = s_settings.tz_offset_min,
    };
    strlcpy(g.ap_pass, s_settings.ap_pass, sizeof(g.ap_pass));
    err = nvs_set_blob(h, "glob", &g, sizeof(g));

    for (size_t i = 0; err == ESP_OK && i < notify_rule_count(); i++) {
        const notify_rule_t *r = notify_rule_get(i);
        char key[16];
        rule_key(key, sizeof(key), r->key);
        rule_blob_t b = {
            .version = RULE_VERSION,
            .enabled = r->enabled, .r = r->r, .g = r->g, .b = r->b,
            .beeps = r->beeps, .repeats = r->repeats, .beep_ms = r->beep_ms, .gap_ms = r->gap_ms,
        };
        err = nvs_set_blob(h, key, &b, sizeof(b));
    }
    if (err == ESP_OK) {
        err = nvs_commit(h);
    }
    nvs_close(h);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "save failed: %s", esp_err_to_name(err));
    }
    return err;
}

esp_err_t settings_reset(void)
{
    nvs_handle_t h;
    esp_err_t err = nvs_open(NVS_NS, NVS_READWRITE, &h);
    if (err != ESP_OK) {
        return err;
    }
    err = nvs_erase_all(h);
    if (err == ESP_OK) {
        err = nvs_commit(h);
    }
    nvs_close(h);
    return err;
}

bool settings_time_valid(void)
{
    return time(NULL) > 1700000000; /* anything after Nov 2023 means the clock was set */
}

bool settings_local_time(int *hour, int *minute)
{
    if (!settings_time_valid()) {
        return false;
    }
    time_t t = time(NULL) + (time_t)s_settings.tz_offset_min * 60;
    struct tm tm;
    gmtime_r(&t, &tm);
    if (hour) {
        *hour = tm.tm_hour;
    }
    if (minute) {
        *minute = tm.tm_min;
    }
    return true;
}

bool settings_in_quiet_hours(void)
{
    int h;
    if (!s_settings.quiet_en || !settings_local_time(&h, NULL)) {
        return false;
    }
    uint8_t a = s_settings.quiet_start, b = s_settings.quiet_end;
    if (a == b) {
        return false;
    }
    return (a < b) ? (h >= a && h < b) : (h >= a || h < b); /* window may wrap midnight */
}
