#include "web_server.h"
#include <ctype.h>
#include <stdlib.h>
#include <string.h>
#include <sys/time.h>
#include "esp_http_server.h"
#include "esp_log.h"
#include "portal.h"
#include "settings.h"
#include "notify.h"
#include "dp_ble.h"
#include "charger.h"

static const char *TAG = "web";

#define BODY_MAX   2048
#define STATE_MAX  3072

extern const char index_html_start[] asm("_binary_index_html_start");
extern const char index_html_end[]   asm("_binary_index_html_end");

static httpd_handle_t s_server;

/* ------------------------------------------------------------------ helpers */
static void url_decode(char *s)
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

static bool form_str(const char *body, const char *key, char *out, size_t n)
{
    if (httpd_query_key_value(body, key, out, n) != ESP_OK) {
        return false;
    }
    url_decode(out);
    return true;
}

/* Reads an integer field; false if missing, not a number, or out of [lo, hi]. */
static bool form_int(const char *body, const char *key, int lo, int hi, int *out)
{
    char v[16];
    if (!form_str(body, key, v, sizeof(v)) || v[0] == '\0') {
        return false;
    }
    char *end;
    long x = strtol(v, &end, 10);
    if (*end != '\0' || x < lo || x > hi) {
        return false;
    }
    *out = (int)x;
    return true;
}

static char *read_body(httpd_req_t *req)
{
    if (req->content_len >= BODY_MAX) {
        httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "body too large");
        return NULL;
    }
    char *buf = malloc(req->content_len + 1);
    if (!buf) {
        httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR, "no memory");
        return NULL;
    }
    size_t got = 0;
    while (got < req->content_len) {
        int r = httpd_req_recv(req, buf + got, req->content_len - got);
        if (r == HTTPD_SOCK_ERR_TIMEOUT) {
            continue;
        }
        if (r <= 0) {
            free(buf);
            return NULL;
        }
        got += r;
    }
    buf[got] = '\0';
    return buf;
}

static esp_err_t send_json(httpd_req_t *req, const char *json)
{
    httpd_resp_set_type(req, "application/json");
    httpd_resp_set_hdr(req, "Cache-Control", "no-store");
    return httpd_resp_sendstr(req, json);
}

static esp_err_t send_error(httpd_req_t *req, const char *msg)
{
    char buf[160];
    snprintf(buf, sizeof(buf), "{\"ok\":false,\"error\":\"%s\"}", msg);
    httpd_resp_set_status(req, "400 Bad Request");
    return send_json(req, buf);
}

/* ------------------------------------------------------------------ handlers */
static esp_err_t h_index(httpd_req_t *req)
{
    portal_touch();
    httpd_resp_set_type(req, "text/html; charset=utf-8");
    httpd_resp_set_hdr(req, "Cache-Control", "no-store");
    /* EMBED_TXTFILES appends a NUL terminator: don't send it. */
    return httpd_resp_send(req, index_html_start, index_html_end - index_html_start - 1);
}

static esp_err_t h_state(httpd_req_t *req)
{
    portal_touch();
    char *buf = malloc(STATE_MAX);
    if (!buf) {
        return httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR, "no memory");
    }
    const settings_t *st = settings_get();
    char now[8] = "";
    int hh, mm;
    if (settings_local_time(&hh, &mm)) {
        snprintf(now, sizeof(now), "%02d:%02d", hh, mm);
    }
    size_t n = 0;
#define OUT(...) n += snprintf(buf + n, n < STATE_MAX ? STATE_MAX - n : 0, __VA_ARGS__)
    OUT("{\"fw\":\"%s\",\"ssid\":\"%s\",\"ble\":\"%s\",\"bonds\":%d,\"charger\":\"%s\",",
        DP_FW_VERSION, portal_ssid(), dp_ble_peer_str(dp_ble_peer()), dp_ble_bond_count(),
        charger_state_str(charger_get_state(NULL, NULL)));
    OUT("\"time\":%s%s%s,\"quiet_now\":%s,", now[0] ? "\"" : "", now[0] ? now : "null", now[0] ? "\"" : "",
        settings_in_quiet_hours() ? "true" : "false");
    OUT("\"brightness\":%u,\"sound\":%s,\"quiet_en\":%s,\"quiet_start\":%u,\"quiet_end\":%u,\"open\":%s,\"rules\":[",
        st->brightness, st->sound ? "true" : "false", st->quiet_en ? "true" : "false",
        st->quiet_start, st->quiet_end, strlen(st->ap_pass) < 8 ? "true" : "false");
    for (size_t i = 0; i < notify_rule_count(); i++) {
        const notify_rule_t *r = notify_rule_get(i);
        OUT("%s{\"key\":\"%s\",\"en\":%s,\"color\":\"%02x%02x%02x\",\"beeps\":%u,\"on\":%u,\"gap\":%u,\"rep\":%u}",
            i ? "," : "", r->key, r->enabled ? "true" : "false", r->r, r->g, r->b,
            r->beeps, r->beep_ms, r->gap_ms, r->repeats);
    }
    OUT("]}");
#undef OUT
    esp_err_t err;
    if (n >= STATE_MAX) {
        err = httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR, "state too large");
    } else {
        err = send_json(req, buf);
    }
    free(buf);
    return err;
}

static esp_err_t h_config(httpd_req_t *req)
{
    portal_touch();
    char *body = read_body(req);
    if (!body) {
        return ESP_FAIL;
    }
    settings_t *st = settings_get();
    settings_t next = *st;
    int v;
    const char *bad = NULL;

    if (form_int(body, "brightness", 5, 100, &v)) next.brightness = v; else bad = "brillo";
    if (form_int(body, "sound", 0, 1, &v)) next.sound = v; else bad = "sonido";
    if (form_int(body, "quiet_en", 0, 1, &v)) next.quiet_en = v; else bad = "silencio";
    if (form_int(body, "quiet_start", 0, 23, &v)) next.quiet_start = v; else bad = "hora inicio";
    if (form_int(body, "quiet_end", 0, 23, &v)) next.quiet_end = v; else bad = "hora fin";

    /* Password: only changed when the field is sent. ap_open=1 removes it. */
    char pass[SETTINGS_AP_PASS_MAX + 2];
    if (form_int(body, "ap_open", 0, 1, &v) && v == 1) {
        next.ap_pass[0] = '\0';
    } else if (form_str(body, "ap_pass", pass, sizeof(pass)) && pass[0]) {
        size_t len = strlen(pass);
        if (len < 8 || len > SETTINGS_AP_PASS_MAX) {
            bad = "la contraseña debe tener entre 8 y 64 caracteres";
        } else {
            strlcpy(next.ap_pass, pass, sizeof(next.ap_pass));
        }
    }

    /* Rules: validate everything before touching the live table. */
    typedef struct { uint8_t en, r, g, b, beeps, rep; uint16_t on, gap; } rule_in_t;
    rule_in_t in[16];
    size_t count = notify_rule_count();
    for (size_t i = 0; i < count && i < 16 && !bad; i++) {
        const notify_rule_t *r = notify_rule_get(i);
        char key[32], color[8];
        snprintf(key, sizeof(key), "%s_color", r->key);
        if (!form_str(body, key, color, sizeof(color)) || strlen(color) != 6) { bad = "color"; break; }
        for (int c = 0; c < 6; c++) {
            if (!isxdigit((unsigned char)color[c])) { bad = "color"; }
        }
        if (bad) break;
        unsigned rgb = strtoul(color, NULL, 16);
        in[i].r = (rgb >> 16) & 0xff;
        in[i].g = (rgb >> 8) & 0xff;
        in[i].b = rgb & 0xff;
        snprintf(key, sizeof(key), "%s_en", r->key);
        if (!form_int(body, key, 0, 1, &v)) { bad = "activar"; break; }
        in[i].en = v;
        snprintf(key, sizeof(key), "%s_beeps", r->key);
        if (!form_int(body, key, 1, 10, &v)) { bad = "pitidos (1-10)"; break; }
        in[i].beeps = v;
        snprintf(key, sizeof(key), "%s_on", r->key);
        if (!form_int(body, key, 20, 2000, &v)) { bad = "duración (20-2000 ms)"; break; }
        in[i].on = v;
        snprintf(key, sizeof(key), "%s_gap", r->key);
        if (!form_int(body, key, 20, 2000, &v)) { bad = "pausa (20-2000 ms)"; break; }
        in[i].gap = v;
        snprintf(key, sizeof(key), "%s_rep", r->key);
        if (!form_int(body, key, 1, 5, &v)) { bad = "repeticiones (1-5)"; break; }
        in[i].rep = v;
    }
    free(body);
    if (bad) {
        char msg[96];
        snprintf(msg, sizeof(msg), "valor no válido: %s", bad);
        return send_error(req, msg);
    }

    *st = next;
    for (size_t i = 0; i < count && i < 16; i++) {
        notify_rule_t *r = notify_rule_get_mut(i);
        r->enabled = in[i].en;
        r->r = in[i].r;
        r->g = in[i].g;
        r->b = in[i].b;
        r->beeps = in[i].beeps;
        r->beep_ms = in[i].on;
        r->gap_ms = in[i].gap;
        r->repeats = in[i].rep;
    }
    if (settings_save() != ESP_OK) {
        return send_error(req, "no se pudo guardar en la memoria");
    }
    ESP_LOGI(TAG, "settings saved from portal");
    return send_json(req, "{\"ok\":true}");
}

static esp_err_t h_test(httpd_req_t *req)
{
    portal_touch();
    char *body = read_body(req);
    if (!body) {
        return ESP_FAIL;
    }
    char key[24] = "";
    form_str(body, "rule", key, sizeof(key));
    free(body);
    const notify_rule_t *r = notify_rule_find(key);
    if (!r) {
        return send_error(req, "regla desconocida");
    }
    notify_test_rule(r);
    return send_json(req, "{\"ok\":true}");
}

static esp_err_t h_time(httpd_req_t *req)
{
    portal_touch();
    char *body = read_body(req);
    if (!body) {
        return ESP_FAIL;
    }
    char ep[24] = "";
    int tz;
    bool ok = form_str(body, "epoch", ep, sizeof(ep)) && form_int(body, "tz", -720, 840, &tz);
    free(body);
    long long epoch = ok ? atoll(ep) : 0;
    if (!ok || epoch < 1700000000LL) {
        return send_error(req, "hora no válida");
    }
    struct timeval tv = { .tv_sec = (time_t)epoch, .tv_usec = 0 };
    settimeofday(&tv, NULL);
    settings_t *st = settings_get();
    if (st->tz_offset_min != tz) {
        st->tz_offset_min = tz;
        settings_save();
    }
    return send_json(req, "{\"ok\":true}");
}

static esp_err_t h_forget(httpd_req_t *req)
{
    portal_touch();
    return send_json(req, dp_ble_forget_all() == ESP_OK ? "{\"ok\":true}" : "{\"ok\":false}");
}

static esp_err_t h_exit(httpd_req_t *req)
{
    esp_err_t err = send_json(req, "{\"ok\":true}");
    portal_request(false); /* handled by the portal task after this response */
    return err;
}

/* Captive portal: anything unknown (generate_204, hotspot-detect.html, ...) goes to "/".
 * iOS needs a body in the response, not just the redirect. */
static esp_err_t h_404(httpd_req_t *req, httpd_err_code_t code)
{
    httpd_resp_set_status(req, "302 Found");
    httpd_resp_set_hdr(req, "Location", "http://" PORTAL_AP_IP "/");
    httpd_resp_send(req, "Redirect to the DeepPulse portal", HTTPD_RESP_USE_STRLEN);
    return ESP_OK;
}

/* ------------------------------------------------------------------ lifecycle */
esp_err_t web_server_start(void)
{
    if (s_server) {
        return ESP_OK;
    }
    httpd_config_t cfg = HTTPD_DEFAULT_CONFIG();
    cfg.max_uri_handlers = 10;
    cfg.lru_purge_enable = true;
    cfg.stack_size = 6144;
    esp_err_t err = httpd_start(&s_server, &cfg);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "httpd start failed: %s", esp_err_to_name(err));
        s_server = NULL;
        return err;
    }
    const httpd_uri_t uris[] = {
        { .uri = "/",           .method = HTTP_GET,  .handler = h_index },
        { .uri = "/api/state",  .method = HTTP_GET,  .handler = h_state },
        { .uri = "/api/config", .method = HTTP_POST, .handler = h_config },
        { .uri = "/api/test",   .method = HTTP_POST, .handler = h_test },
        { .uri = "/api/time",   .method = HTTP_POST, .handler = h_time },
        { .uri = "/api/forget", .method = HTTP_POST, .handler = h_forget },
        { .uri = "/api/exit",   .method = HTTP_POST, .handler = h_exit },
    };
    for (size_t i = 0; i < sizeof(uris) / sizeof(uris[0]); i++) {
        httpd_register_uri_handler(s_server, &uris[i]);
    }
    httpd_register_err_handler(s_server, HTTPD_404_NOT_FOUND, h_404);

    /* Captive-portal probes generate a lot of harmless warnings. */
    esp_log_level_set("httpd_uri", ESP_LOG_ERROR);
    esp_log_level_set("httpd_txrx", ESP_LOG_ERROR);
    esp_log_level_set("httpd_parse", ESP_LOG_ERROR);
    return ESP_OK;
}

void web_server_stop(void)
{
    if (s_server) {
        httpd_stop(s_server);
        s_server = NULL;
    }
}
