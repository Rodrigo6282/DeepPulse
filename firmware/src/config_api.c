#include "config_api.h"
#include <ctype.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/time.h>
#include "version.h"
#include "settings.h"
#include "notify.h"
#include "outputs.h"
#include "portal.h"
#include "dp_ble.h"
#include "charger.h"
#include "net.h"
#include "ota.h"
#include "slack.h"
#include "jsonq.h"
#include "esp_http_server.h"   /* httpd_query_key_value */
#include "esp_system.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"

static const char *TAG = "config";

#define MAX_RULES 16

static SemaphoreHandle_t s_lock;

/* ------------------------------------------------------------------ form helpers */
void config_api_url_decode(char *s)
{
    char *o = s;
    for (; *s; s++, o++) {
        if (*s == '+') {
            *o = ' ';
        } else if (*s == '%' && isxdigit((unsigned char)s[1]) && isxdigit((unsigned char)s[2])) {
            char hex[3] = { s[1], s[2], 0 };
            *o = (char)strtol(hex, NULL, 16);
            s += 2;
        } else {
            *o = *s;
        }
    }
    *o = '\0';
}

/* 1 = present (copied), 0 = absent, -1 = present but too long */
static int arg_str(const char *args, const char *key, char *out, size_t n)
{
    if (!args || !*args) {
        return 0;
    }
    esp_err_t err = httpd_query_key_value(args, key, out, n);
    if (err == ESP_ERR_NOT_FOUND) {
        return 0;
    }
    if (err != ESP_OK) {
        return -1;
    }
    config_api_url_decode(out);
    return 1;
}

/* 1 = valid, 0 = absent, -1 = present but invalid */
static int arg_int(const char *args, const char *key, int lo, int hi, int *out)
{
    char v[16];
    int r = arg_str(args, key, v, sizeof(v));
    if (r <= 0) {
        return r;
    }
    char *end;
    long x = strtol(v, &end, 10);
    if (v[0] == '\0' || *end != '\0' || x < lo || x > hi) {
        return -1;
    }
    *out = (int)x;
    return 1;
}

static size_t ok(char *resp, size_t n)
{
    return snprintf(resp, n, "{\"ok\":true}");
}

static size_t fail(char *resp, size_t n, const char *msg)
{
    char esc[128];
    jsonq_escape(esc, sizeof(esc), msg);
    return snprintf(resp, n, "{\"ok\":false,\"error\":\"%s\"}", esc);
}

/* ------------------------------------------------------------------ get */
static size_t state_json(char *buf, size_t cap)
{
    const settings_t *st = settings_get();
    char now[8] = "", ip[16], ssid[2 * SETTINGS_WIFI_SSID_MAX + 8], slack_err[96], ota[200];
    int hh, mm;
    if (settings_local_time(&hh, &mm)) {
        snprintf(now, sizeof(now), "%02d:%02d", hh, mm);
    }
    net_sta_ip(ip, sizeof(ip));
    jsonq_escape(ssid, sizeof(ssid), st->wifi_ssid);
    jsonq_escape(slack_err, sizeof(slack_err), slack_last_error());
    ota_status_json(ota, sizeof(ota));

    size_t n = 0;
#define OUT(...) n += snprintf(buf + n, n < cap ? cap - n : 0, __VA_ARGS__)
    OUT("{\"ok\":true,\"fw\":\"%s\",\"hw\":\"revA\",\"ap_ssid\":\"%s\",\"portal\":%s,\"ble\":\"%s\",\"bonds\":%d,"
        "\"charger\":\"%s\",",
        DP_FW_VERSION, portal_ssid(), portal_active() ? "true" : "false", dp_ble_peers_str(),
        dp_ble_bond_count(), charger_state_str(charger_get_state(NULL, NULL)));
    OUT("\"time\":%s%s%s,\"quiet_now\":%s,", now[0] ? "\"" : "", now[0] ? now : "null", now[0] ? "\"" : "",
        settings_in_quiet_hours() ? "true" : "false");
    OUT("\"brightness\":%u,\"sound\":%s,\"volume\":%u,\"vibrate\":%s,\"vib\":%u,\"out_j2\":\"%s\",\"out_tp4\":\"%s\",",
        st->brightness, st->sound ? "true" : "false", st->volume, st->vibrate ? "true" : "false",
        st->vib_intensity, outputs_type_str(st->out_j2), outputs_type_str(st->out_tp4));
    OUT("\"quiet_en\":%s,\"quiet_start\":%u,\"quiet_end\":%u,\"tz\":%d,\"ap_open\":%s,",
        st->quiet_en ? "true" : "false", st->quiet_start, st->quiet_end, st->tz_offset_min,
        strlen(st->ap_pass) < 8 ? "true" : "false");
    OUT("\"wifi\":{\"en\":%s,\"ssid\":\"%s\",\"pass_set\":%s,\"state\":\"%s\",\"ip\":\"%s\",\"rssi\":%d},",
        st->wifi_en ? "true" : "false", ssid, st->wifi_pass[0] ? "true" : "false", net_sta_state_str(net_sta_state()), ip, net_sta_rssi());
    OUT("\"slack\":{\"en\":%s,\"token_set\":%s,\"state\":\"%s\",\"error\":\"%s\"},",
        st->slack_en ? "true" : "false", st->slack_token[0] ? "true" : "false", slack_state_str(slack_state()),
        slack_err);
    OUT("\"auto_update\":%s,\"ota\":%s,\"rules\":[", st->auto_update ? "true" : "false", ota);
    for (size_t i = 0; i < notify_rule_count(); i++) {
        const notify_rule_t *r = notify_rule_get(i);
        OUT("%s{\"key\":\"%s\",\"en\":%s,\"color\":\"%02x%02x%02x\",\"beeps\":%u,\"on\":%u,\"gap\":%u,\"rep\":%u}",
            i ? "," : "", r->key, r->enabled ? "true" : "false", r->r, r->g, r->b, r->beeps, r->beep_ms,
            r->gap_ms, r->repeats);
    }
    OUT("]}");
#undef OUT
    return n;
}

/* ------------------------------------------------------------------ set */
typedef struct {
    bool en;
    uint8_t r, g, b, beeps, rep;
    uint16_t on, gap;
} rule_in_t;

static const char *parse_rules(const char *args, rule_in_t *in, size_t count)
{
    char key[40], v[16];
    int x, r;
    for (size_t i = 0; i < count; i++) {
        const notify_rule_t *rule = notify_rule_get(i);
        in[i] = (rule_in_t){ rule->enabled, rule->r, rule->g, rule->b, rule->beeps, rule->repeats,
                             rule->beep_ms, rule->gap_ms };
        snprintf(key, sizeof(key), "%s_color", rule->key);
        r = arg_str(args, key, v, sizeof(v));
        if (r == 1) {
            char *hex = v[0] == '#' ? v + 1 : v;
            bool okc = strlen(hex) == 6;
            for (int c = 0; okc && c < 6; c++) {
                okc = isxdigit((unsigned char)hex[c]);
            }
            if (!okc) {
                return "color";
            }
            unsigned rgb = strtoul(hex, NULL, 16);
            in[i].r = (rgb >> 16) & 0xff;
            in[i].g = (rgb >> 8) & 0xff;
            in[i].b = rgb & 0xff;
        } else if (r < 0) {
            return "color";
        }
#define RULE_INT(suffix, lo, hi, field, label)            \
        snprintf(key, sizeof(key), "%s_" suffix, rule->key); \
        r = arg_int(args, key, lo, hi, &x);                  \
        if (r < 0) return label;                             \
        if (r == 1) in[i].field = x;
        RULE_INT("en", 0, 1, en, "activar")
        RULE_INT("beeps", 1, 10, beeps, "pitidos (1-10)")
        RULE_INT("on", 20, 2000, on, "duración (20-2000 ms)")
        RULE_INT("gap", 20, 2000, gap, "pausa (20-2000 ms)")
        RULE_INT("rep", 1, 5, rep, "repeticiones (1-5)")
#undef RULE_INT
    }
    return NULL;
}

static size_t cmd_set(const char *args, char *resp, size_t n)
{
    settings_t *st = settings_get();
    settings_t next = *st;
    const char *bad = NULL;
    int v, r;
    char s[SETTINGS_SLACK_TOKEN_MAX + 2];

#define SET_INT(key, lo, hi, field, label)       \
    r = arg_int(args, key, lo, hi, &v);         \
    if (r < 0 && !bad) bad = label;             \
    if (r == 1) next.field = v;
    SET_INT("brightness", 5, 100, brightness, "brillo (5-100)")
    SET_INT("sound", 0, 1, sound, "sonido")
    SET_INT("volume", 10, 100, volume, "volumen (10-100)")
    SET_INT("vibrate", 0, 1, vibrate, "vibración")
    SET_INT("vib", 10, 100, vib_intensity, "intensidad de vibración (10-100)")
    SET_INT("quiet_en", 0, 1, quiet_en, "silencio")
    SET_INT("quiet_start", 0, 23, quiet_start, "hora de inicio")
    SET_INT("quiet_end", 0, 23, quiet_end, "hora de fin")
    SET_INT("tz", -720, 840, tz_offset_min, "zona horaria")
    SET_INT("auto_update", 0, 1, auto_update, "actualización automática")
    SET_INT("slack_en", 0, 1, slack_en, "Slack")
    SET_INT("wifi_en", 0, 1, wifi_en, "WiFi")
#undef SET_INT

    out_type_t t;
    if ((r = arg_str(args, "out_j2", s, sizeof(s))) != 0) {
        if (r < 0 || !outputs_type_from_str(s, &t)) bad = bad ? bad : "salida J2";
        else next.out_j2 = t;
    }
    if ((r = arg_str(args, "out_tp4", s, sizeof(s))) != 0) {
        if (r < 0 || !outputs_type_from_str(s, &t)) bad = bad ? bad : "salida TP4";
        else next.out_tp4 = t;
    }

    /* Portal password: ap_open=1 removes it; an empty ap_pass leaves it unchanged. */
    if (arg_int(args, "ap_open", 0, 1, &v) == 1 && v == 1) {
        next.ap_pass[0] = '\0';
    } else if ((r = arg_str(args, "ap_pass", s, sizeof(s))) != 0 && (r < 0 || s[0])) {
        size_t len = strlen(s);
        if (r < 0 || len < 8 || len > SETTINGS_AP_PASS_MAX) bad = bad ? bad : "la contraseña del portal debe tener 8-64 caracteres";
        else strlcpy(next.ap_pass, s, sizeof(next.ap_pass));
    }

    /* Home WiFi: an empty SSID forgets the network. wifi_pass only changes when sent. */
    if ((r = arg_str(args, "wifi_ssid", s, sizeof(s))) != 0) {
        if (r < 0 || strlen(s) > SETTINGS_WIFI_SSID_MAX) bad = bad ? bad : "nombre de la red WiFi (máx. 32)";
        else {
            strlcpy(next.wifi_ssid, s, sizeof(next.wifi_ssid));
            if (!s[0]) next.wifi_pass[0] = '\0';
        }
    }
    if ((r = arg_str(args, "wifi_pass", s, sizeof(s))) != 0) {
        size_t len = strlen(s);
        if (r < 0 || (len > 0 && len < 8) || len > SETTINGS_WIFI_PASS_MAX) bad = bad ? bad : "contraseña WiFi (8-64 caracteres, o vacía si es abierta)";
        else strlcpy(next.wifi_pass, s, sizeof(next.wifi_pass));
    }

    /* Slack token: must be an app-level token. Empty removes it. */
    if ((r = arg_str(args, "slack_token", s, sizeof(s))) != 0) {
        if (r < 0 || strlen(s) > SETTINGS_SLACK_TOKEN_MAX || (s[0] && strncmp(s, "xapp-", 5) != 0)) {
            bad = bad ? bad : "el token de Slack debe empezar por xapp-";
        } else {
            strlcpy(next.slack_token, s, sizeof(next.slack_token));
        }
    }
    memset(s, 0, sizeof(s));

    static rule_in_t in[MAX_RULES];
    size_t count = notify_rule_count();
    if (count > MAX_RULES) {
        count = MAX_RULES;
    }
    if (!bad) {
        bad = parse_rules(args, in, count);
    }
    if (bad) {
        char msg[128];
        snprintf(msg, sizeof(msg), "valor no válido: %s", bad);
        return fail(resp, n, msg);
    }

    bool outputs_changed = next.out_j2 != st->out_j2 || next.out_tp4 != st->out_tp4;
    bool net_changed = strcmp(next.wifi_ssid, st->wifi_ssid) || strcmp(next.wifi_pass, st->wifi_pass) ||
                       next.slack_en != st->slack_en || next.auto_update != st->auto_update ||
                       next.wifi_en != st->wifi_en;
    bool slack_changed = next.slack_en != st->slack_en || strcmp(next.slack_token, st->slack_token);

    *st = next;
    for (size_t i = 0; i < count; i++) {
        notify_rule_t *rule = notify_rule_get_mut(i);
        rule->enabled = in[i].en;
        rule->r = in[i].r;
        rule->g = in[i].g;
        rule->b = in[i].b;
        rule->beeps = in[i].beeps;
        rule->beep_ms = in[i].on;
        rule->gap_ms = in[i].gap;
        rule->repeats = in[i].rep;
    }
    memset(&next, 0, sizeof(next));   /* wipe the copy of the secrets */
    if (settings_save() != ESP_OK) {
        return fail(resp, n, "no se pudo guardar en la memoria");
    }
    if (outputs_changed) {
        outputs_configure(st->out_j2, st->out_tp4);
    }
    if (net_changed) {
        net_reconfigure();
    }
    if (slack_changed || net_changed) {
        slack_reconfigure();
    }
    ESP_LOGI(TAG, "settings updated");
    return ok(resp, n);
}

/* ------------------------------------------------------------------ other commands */
static size_t cmd_time(const char *args, char *resp, size_t n)
{
    char ep[24];
    int tz;
    if (arg_str(args, "epoch", ep, sizeof(ep)) != 1 || arg_int(args, "tz", -720, 840, &tz) != 1) {
        return fail(resp, n, "hora no válida");
    }
    long long epoch = atoll(ep);
    if (epoch < 1700000000LL) {
        return fail(resp, n, "hora no válida");
    }
    struct timeval tv = { .tv_sec = (time_t)epoch, .tv_usec = 0 };
    settimeofday(&tv, NULL);
    settings_t *st = settings_get();
    if (st->tz_offset_min != tz) {
        st->tz_offset_min = tz;
        settings_save();
    }
    return ok(resp, n);
}

static void reboot_task(void *arg)
{
    vTaskDelay(pdMS_TO_TICKS(800));   /* let the response go out */
    esp_restart();
}

size_t config_api_command(const char *cmd, const char *args, char *resp, size_t n)
{
    if (!s_lock) {
        s_lock = xSemaphoreCreateMutex();
    }
    xSemaphoreTake(s_lock, portMAX_DELAY);
    size_t len;
    if (!strcmp(cmd, "get") || !strcmp(cmd, "state")) {
        len = state_json(resp, n);
        if (len >= n) {
            len = fail(resp, n, "estado demasiado grande");
        }
    } else if (!strcmp(cmd, "set") || !strcmp(cmd, "config")) {
        len = cmd_set(args, resp, n);
    } else if (!strcmp(cmd, "test")) {
        char key[24] = "";
        arg_str(args, "rule", key, sizeof(key));
        const notify_rule_t *r = notify_rule_find(key);
        if (r) {
            notify_test_rule(r);
            len = ok(resp, n);
        } else {
            len = fail(resp, n, "regla desconocida");
        }
    } else if (!strcmp(cmd, "time")) {
        len = cmd_time(args, resp, n);
    } else if (!strcmp(cmd, "scan")) {
        int p = snprintf(resp, n, "{\"ok\":true,\"networks\":");
        esp_err_t err = net_scan_json(resp + p, n - p - 2);
        if (err == ESP_OK) {
            len = strlen(resp);
            len += snprintf(resp + len, n - len, "}");
        } else {
            len = fail(resp, n, "no se pudo buscar redes");
        }
    } else if (!strcmp(cmd, "ota_check")) {
        ota_request(false, false);
        len = ok(resp, n);
    } else if (!strcmp(cmd, "ota_install")) {
        ota_request(true, true);   /* asked by the user: install even without USB power */
        len = ok(resp, n);
    } else if (!strcmp(cmd, "forget")) {
        len = dp_ble_forget_all() == ESP_OK ? ok(resp, n) : fail(resp, n, "no se pudo borrar");
    } else if (!strcmp(cmd, "portal_exit") || !strcmp(cmd, "exit")) {
        portal_request(false);
        len = ok(resp, n);
    } else if (!strcmp(cmd, "reboot")) {
        xTaskCreate(reboot_task, "reboot", 2048, NULL, 1, NULL);
        len = ok(resp, n);
    } else {
        len = fail(resp, n, "orden desconocida");
    }
    xSemaphoreGive(s_lock);
    return len < n ? len : n - 1;
}
