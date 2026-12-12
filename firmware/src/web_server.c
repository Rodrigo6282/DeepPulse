#include "web_server.h"
#include <stdlib.h>
#include <string.h>
#include "esp_http_server.h"
#include "esp_log.h"
#include "portal.h"
#include "config_api.h"

static const char *TAG = "web";

#define BODY_MAX 2048

extern const char index_html_start[] asm("_binary_index_html_start");
extern const char index_html_end[]   asm("_binary_index_html_end");

static httpd_handle_t s_server;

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

static esp_err_t run_command(httpd_req_t *req, const char *cmd, const char *args)
{
    char *resp = malloc(CONFIG_API_RESP_MAX);
    if (!resp) {
        return httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR, "no memory");
    }
    size_t len = config_api_command(cmd, args, resp, CONFIG_API_RESP_MAX);
    if (strncmp(resp, "{\"ok\":false", 11) == 0) {
        httpd_resp_set_status(req, "400 Bad Request");
    }
    httpd_resp_set_type(req, "application/json");
    httpd_resp_set_hdr(req, "Cache-Control", "no-store");
    esp_err_t err = httpd_resp_send(req, resp, len);
    free(resp);
    return err;
}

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
    return run_command(req, "get", "");
}

/* POST /api/<command>, body = form arguments */
static esp_err_t h_api(httpd_req_t *req)
{
    portal_touch();
    char cmd[24];
    const char *name = req->uri + 5;   /* skip "/api/" */
    size_t len = strcspn(name, "?");
    if (len == 0 || len >= sizeof(cmd)) {
        return httpd_resp_send_err(req, HTTPD_404_NOT_FOUND, "unknown");
    }
    memcpy(cmd, name, len);
    cmd[len] = '\0';
    char *body = read_body(req);
    if (!body) {
        return ESP_FAIL;
    }
    esp_err_t err = run_command(req, cmd, body);
    memset(body, 0, strlen(body));   /* may contain passwords/tokens */
    free(body);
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

esp_err_t web_server_start(void)
{
    if (s_server) {
        return ESP_OK;
    }
    httpd_config_t cfg = HTTPD_DEFAULT_CONFIG();
    cfg.max_uri_handlers = 6;
    cfg.lru_purge_enable = true;
    cfg.stack_size = 6144;
    cfg.uri_match_fn = httpd_uri_match_wildcard;
    esp_err_t err = httpd_start(&s_server, &cfg);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "httpd start failed: %s", esp_err_to_name(err));
        s_server = NULL;
        return err;
    }
    const httpd_uri_t uris[] = {
        { .uri = "/",          .method = HTTP_GET,  .handler = h_index },
        { .uri = "/api/state", .method = HTTP_GET,  .handler = h_state },
        { .uri = "/api/*",     .method = HTTP_POST, .handler = h_api },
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
