#include "settings.h"
#include <string.h>
#include <time.h>
#include <sys/time.h>
#include "notify.h"
#include "nvs.h"
#include "esp_log.h"

static const char *TAG = "settings";

#define NVS_NS          "dp_cfg"
#define RULE_VERSION    1
#define DEFAULT_AP_PASS "deeppulse"

/* Stored layouts: version byte first so formats can evolve. Never reorder fields
 * of a released version; add a new version and migrate instead. */
typedef struct {
    uint8_t version;            /* 1 */
    uint8_t brightness;
    uint8_t sound;
    uint8_t quiet_en;
    uint8_t quiet_start;
    uint8_t quiet_end;
    int16_t tz_offset_min;
    char ap_pass[SETTINGS_AP_PASS_MAX + 1];
} glob_v1_t;

typedef struct {
    uint8_t version;            /* 2 */
    uint8_t brightness;
    uint8_t sound;
    uint8_t volume;
    uint8_t vibrate;
    uint8_t vib_intensity;
    uint8_t out_j2;
    uint8_t out_tp4;
    uint8_t quiet_en;
    uint8_t quiet_start;
    uint8_t quiet_end;
    uint8_t auto_update;
    uint8_t slack_en;
    int16_t tz_offset_min;
    char ap_pass[SETTINGS_AP_PASS_MAX + 1];
} glob_v2_t;

typedef struct {
    char ssid[SETTINGS_WIFI_SSID_MAX + 1];
    char pass[SETTINGS_WIFI_PASS_MAX + 1];
} wifi_blob_t;

typedef struct {
    uint8_t version;
    uint8_t enabled, r, g, b, beeps, repeats;
    uint16_t beep_ms, gap_ms;
} rule_blob_t;

static settings_t s_settings = {
    .brightness = 100,
    .sound = true,
    .volume = 100,
    .vibrate = true,
    .vib_intensity = 80,
    .out_j2 = OUT_BUZZER,       /* rev.A dev board: buzzer on J2 */
    .out_tp4 = OUT_NONE,
    .quiet_en = false,
    .quiet_start = 22,
    .quiet_end = 7,
    .tz_offset_min = 0,
    .ap_pass = DEFAULT_AP_PASS,
    .auto_update = true,
    .slack_en = false,
    .wifi_en = true,
};

settings_t *settings_get(void)
{
    return &s_settings;
}

static void rule_key(char *out, size_t n, const char *key)
{
    snprintf(out, n, "r_%s", key);  /* NVS keys: max 15 chars */
}

static uint8_t clamp_pct(uint8_t v, uint8_t lo)
{
    return v < lo ? lo : (v > 100 ? 100 : v);
}

static out_type_t valid_out(uint8_t v)
{
    return v <= OUT_MOTOR ? (out_type_t)v : OUT_NONE;
}

static void load_glob(nvs_handle_t h)
{
    union { glob_v1_t v1; glob_v2_t v2; } b;
    size_t len = sizeof(b);
    if (nvs_get_blob(h, "glob", &b, &len) != ESP_OK || len < 1) {
        return;
    }
    if (b.v2.version == 2 && len == sizeof(glob_v2_t)) {
        glob_v2_t *g = &b.v2;
        s_settings.brightness = clamp_pct(g->brightness, 5);
        s_settings.sound = g->sound;
        s_settings.volume = clamp_pct(g->volume, 10);
        s_settings.vibrate = g->vibrate;
        s_settings.vib_intensity = clamp_pct(g->vib_intensity, 10);
        s_settings.out_j2 = valid_out(g->out_j2);
        s_settings.out_tp4 = valid_out(g->out_tp4);
        s_settings.quiet_en = g->quiet_en;
        s_settings.quiet_start = g->quiet_start % 24;
        s_settings.quiet_end = g->quiet_end % 24;
        s_settings.auto_update = g->auto_update;
        s_settings.slack_en = g->slack_en;
        s_settings.tz_offset_min = g->tz_offset_min;
        g->ap_pass[SETTINGS_AP_PASS_MAX] = '\0';
        strlcpy(s_settings.ap_pass, g->ap_pass, sizeof(s_settings.ap_pass));
    } else if (b.v1.version == 1 && len == sizeof(glob_v1_t)) {
        glob_v1_t *g = &b.v1;
        s_settings.brightness = clamp_pct(g->brightness, 5);
        s_settings.sound = g->sound;
        s_settings.quiet_en = g->quiet_en;
        s_settings.quiet_start = g->quiet_start % 24;
        s_settings.quiet_end = g->quiet_end % 24;
        s_settings.tz_offset_min = g->tz_offset_min;
        g->ap_pass[SETTINGS_AP_PASS_MAX] = '\0';
        strlcpy(s_settings.ap_pass, g->ap_pass, sizeof(s_settings.ap_pass));
        ESP_LOGI(TAG, "migrated settings v1 -> v2");
    }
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
    load_glob(h);
    uint8_t wifi_en;
    if (nvs_get_u8(h, "wifi_en", &wifi_en) == ESP_OK) {
        s_settings.wifi_en = wifi_en != 0;
    }

    wifi_blob_t w;
    size_t len = sizeof(w);
    if (nvs_get_blob(h, "wifi", &w, &len) == ESP_OK && len == sizeof(w)) {
        w.ssid[SETTINGS_WIFI_SSID_MAX] = '\0';
        w.pass[SETTINGS_WIFI_PASS_MAX] = '\0';
        strlcpy(s_settings.wifi_ssid, w.ssid, sizeof(s_settings.wifi_ssid));
        strlcpy(s_settings.wifi_pass, w.pass, sizeof(s_settings.wifi_pass));
    }
    len = sizeof(s_settings.slack_token);
    if (nvs_get_str(h, "slack", s_settings.slack_token, &len) != ESP_OK) {
        s_settings.slack_token[0] = '\0';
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
    glob_v2_t g = {
        .version = 2,
        .brightness = s_settings.brightness,
        .sound = s_settings.sound,
        .volume = s_settings.volume,
        .vibrate = s_settings.vibrate,
        .vib_intensity = s_settings.vib_intensity,
        .out_j2 = s_settings.out_j2,
        .out_tp4 = s_settings.out_tp4,
        .quiet_en = s_settings.quiet_en,
        .quiet_start = s_settings.quiet_start,
        .quiet_end = s_settings.quiet_end,
        .auto_update = s_settings.auto_update,
        .slack_en = s_settings.slack_en,
        .tz_offset_min = s_settings.tz_offset_min,
    };
    strlcpy(g.ap_pass, s_settings.ap_pass, sizeof(g.ap_pass));
    err = nvs_set_blob(h, "glob", &g, sizeof(g));

    if (err == ESP_OK) {
        wifi_blob_t w = { 0 };
        strlcpy(w.ssid, s_settings.wifi_ssid, sizeof(w.ssid));
        strlcpy(w.pass, s_settings.wifi_pass, sizeof(w.pass));
        err = nvs_set_blob(h, "wifi", &w, sizeof(w));
    }
    if (err == ESP_OK) {
        err = nvs_set_str(h, "slack", s_settings.slack_token);
    }
    if (err == ESP_OK) {
        err = nvs_set_u8(h, "wifi_en", s_settings.wifi_en);
    }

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

bool settings_wifi_configured(void)
{
    return s_settings.wifi_ssid[0] != '\0';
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
