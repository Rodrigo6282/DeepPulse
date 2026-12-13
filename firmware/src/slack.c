#include "slack.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "version.h"
#include "settings.h"
#include "notify.h"
#include "net.h"
#include "jsonq.h"
#include "esp_http_client.h"
#include "esp_crt_bundle.h"
#include "esp_transport.h"
#include "esp_transport_ssl.h"
#include "esp_transport_ws.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

static const char *TAG = "slack";

#define OPEN_URL          "https://slack.com/api/apps.connections.open"
#define OPEN_RESP_MAX     1024
#define MSG_MAX           12288    /* events with rich blocks can be several KB */
#define RX_IDLE_PING_MS   60000    /* no traffic for this long: ping Slack */
#define RX_DEAD_MS        120000   /* still nothing: reconnect */
#define BACKOFF_MIN_MS    5000
#define BACKOFF_MAX_MS    300000
#define SLACK_APP_ID      "com.tinyspeck.chatlyio"   /* matches the "slack" rule */

static TaskHandle_t s_task;
static volatile slack_state_t s_state = SLACK_OFF;
static volatile bool s_reconfigure;
static char s_error[40];
static char s_self_user[24];   /* authorizations[0].user_id: skip own messages */

const char *slack_state_str(slack_state_t s)
{
    switch (s) {
    case SLACK_CONNECTING: return "connecting";
    case SLACK_CONNECTED:  return "connected";
    case SLACK_AUTH_ERROR: return "auth_error";
    case SLACK_ERROR:      return "error";
    default:               return "off";
    }
}

slack_state_t slack_state(void)
{
    return s_state;
}

bool slack_connected(void)
{
    return s_state == SLACK_CONNECTED;
}

const char *slack_last_error(void)
{
    return s_error;
}

static void set_state(slack_state_t st)
{
    s_state = st;
    notify_set_slack_direct(st == SLACK_CONNECTED);
}

static bool wanted(void)
{
    const settings_t *st = settings_get();
    return st->slack_en && strncmp(st->slack_token, "xapp-", 5) == 0;
}

/* ------------------------------------------------------------------ apps.connections.open */
typedef struct {
    char *buf;
    size_t len;
} resp_t;

static esp_err_t on_http(esp_http_client_event_t *e)
{
    resp_t *r = e->user_data;
    if (e->event_id == HTTP_EVENT_ON_DATA && r->len + e->data_len < OPEN_RESP_MAX) {
        memcpy(r->buf + r->len, e->data, e->data_len);
        r->len += e->data_len;
    }
    return ESP_OK;
}

/* Gets a fresh wss:// URL. Returns ESP_ERR_INVALID_ARG if the token is rejected. */
static esp_err_t open_connection(char *url, size_t url_n)
{
    char *buf = calloc(1, OPEN_RESP_MAX);
    char *auth = malloc(16 + SETTINGS_SLACK_TOKEN_MAX);
    if (!buf || !auth) {
        free(buf);
        free(auth);
        return ESP_ERR_NO_MEM;
    }
    snprintf(auth, 16 + SETTINGS_SLACK_TOKEN_MAX, "Bearer %s", settings_get()->slack_token);
    resp_t r = { .buf = buf };
    esp_http_client_config_t c = {
        .url = OPEN_URL,
        .method = HTTP_METHOD_POST,
        .crt_bundle_attach = esp_crt_bundle_attach,
        .timeout_ms = 15000,
        .event_handler = on_http,
        .user_data = &r,
        .user_agent = "DeepPulse/" DP_FW_VERSION,
    };
    esp_http_client_handle_t h = esp_http_client_init(&c);
    esp_err_t err = ESP_ERR_NO_MEM;
    if (h) {
        esp_http_client_set_header(h, "Authorization", auth);
        esp_http_client_set_header(h, "Content-Type", "application/x-www-form-urlencoded");
        err = esp_http_client_perform(h);
        if (err == ESP_OK && esp_http_client_get_status_code(h) != 200) {
            ESP_LOGW(TAG, "connections.open: HTTP %d", esp_http_client_get_status_code(h));
            err = ESP_FAIL;
        }
        esp_http_client_cleanup(h);
    }
    memset(auth, 0, 16 + SETTINGS_SLACK_TOKEN_MAX);
    free(auth);

    if (err == ESP_OK) {
        if (jsonq_true(buf, r.len, "ok") && jsonq_str(buf, r.len, "url", url, url_n)) {
            s_error[0] = '\0';
        } else {
            if (!jsonq_str(buf, r.len, "error", s_error, sizeof(s_error))) {
                strlcpy(s_error, "bad response", sizeof(s_error));
            }
            ESP_LOGW(TAG, "connections.open failed: %s", s_error);
            err = (!strcmp(s_error, "invalid_auth") || !strcmp(s_error, "not_authed") ||
                   !strcmp(s_error, "not_allowed_token_type") || !strcmp(s_error, "account_inactive") ||
                   !strcmp(s_error, "missing_scope"))
                      ? ESP_ERR_INVALID_ARG : ESP_FAIL;
        }
    } else {
        snprintf(s_error, sizeof(s_error), "%s", esp_err_to_name(err));
    }
    free(buf);
    return err;
}

/* ------------------------------------------------------------------ events */
static void handle_message(esp_transport_handle_t ws, char *msg, size_t len)
{
    char type[24] = "";
    jsonq_str(msg, len, "type", type, sizeof(type));

    if (!strcmp(type, "hello")) {
        set_state(SLACK_CONNECTED);
        ESP_LOGI(TAG, "connected to Slack (Socket Mode)");
        return;
    }
    if (!strcmp(type, "disconnect")) {
        char reason[32] = "";
        jsonq_str(msg, len, "reason", reason, sizeof(reason));
        ESP_LOGI(TAG, "Slack asked to reconnect (%s)", reason);
        esp_transport_close(ws);
        return;
    }

    /* Every envelope must be acknowledged within 3 s or Slack retries it. */
    char env[64];
    if (jsonq_str(msg, len, "envelope_id", env, sizeof(env))) {
        char ack[96];
        int n = snprintf(ack, sizeof(ack), "{\"envelope_id\":\"%s\"}", env);
        esp_transport_ws_send_raw(ws, WS_TRANSPORT_OPCODES_TEXT | WS_TRANSPORT_OPCODES_FIN, ack, n, 5000);
    }
    ESP_LOGI(TAG, "envelope %s", type[0] ? type : "?");
    if (strcmp(type, "events_api") != 0) {
        return;   /* slash commands, interactivity: ack only */
    }

    char ev_type[24] = "", user[24] = "", chan_type[12] = "";
    jsonq_str(msg, len, "payload.event.type", ev_type, sizeof(ev_type));
    jsonq_str(msg, len, "payload.event.user", user, sizeof(user));
    jsonq_str(msg, len, "payload.event.channel_type", chan_type, sizeof(chan_type));
    jsonq_str(msg, len, "payload.authorizations.0.user_id", s_self_user, sizeof(s_self_user));

    if (strcmp(ev_type, "message") != 0 && strcmp(ev_type, "app_mention") != 0) {
        ESP_LOGI(TAG, "ignored event %s", ev_type);
        return;
    }
    if (jsonq_has(msg, len, "payload.event.bot_id")) {
        ESP_LOGI(TAG, "ignored: from a bot");
        return;
    }
    char subtype[24] = "";
    if (jsonq_str(msg, len, "payload.event.subtype", subtype, sizeof(subtype)) &&
        strcmp(subtype, "thread_broadcast") != 0 && strcmp(subtype, "file_share") != 0) {
        ESP_LOGI(TAG, "ignored: subtype %s", subtype);
        return;   /* edits, deletions, joins... */
    }
    if (user[0] && s_self_user[0] && !strcmp(user, s_self_user)) {
        ESP_LOGI(TAG, "ignored: sent by the user");
        return;   /* sent by the user from another device */
    }
    ESP_LOGI(TAG, "%s (%s)", ev_type, chan_type[0] ? chan_type : "-");
    notify_post(SLACK_APP_ID, NOTIFY_CAT_SOCIAL, NOTIFY_SRC_SLACK);
}

/* Reads one complete data message into buf. Returns its length, 0 if nothing
 * arrived, -1 on error. Control frames are answered here. */
static int read_message(esp_transport_handle_t ws, char *buf, size_t cap, bool *got_traffic)
{
    int r = esp_transport_poll_read(ws, 1000);
    if (r <= 0) {
        return r;   /* 0 timeout, <0 error */
    }
    r = esp_transport_read(ws, buf, cap - 1, 5000);
    if (r < 0) {
        return -1;
    }
    *got_traffic = true;
    int opcode = esp_transport_ws_get_read_opcode(ws) & 0x0f;
    int plen = esp_transport_ws_get_read_payload_len(ws);

    if (opcode == WS_TRANSPORT_OPCODES_PING) {
        esp_transport_ws_send_raw(ws, WS_TRANSPORT_OPCODES_PONG | WS_TRANSPORT_OPCODES_FIN, buf, r, 5000);
        return 0;
    }
    if (opcode == WS_TRANSPORT_OPCODES_PONG) {
        return 0;
    }
    if (opcode == WS_TRANSPORT_OPCODES_CLOSE) {
        ESP_LOGI(TAG, "server closed the connection");
        return -1;
    }

    int got = r, stored = r;
    char scratch[256];
    while (got < plen) {
        int n;
        if ((size_t)stored < cap - 1) {
            size_t room = cap - 1 - stored;
            n = esp_transport_read(ws, buf + stored, (plen - got) < (int)room ? plen - got : (int)room, 5000);
            if (n > 0) {
                stored += n;
            }
        } else {
            n = esp_transport_read(ws, scratch, (plen - got) < (int)sizeof(scratch) ? plen - got : (int)sizeof(scratch), 5000);
        }
        if (n <= 0) {
            return -1;
        }
        got += n;
    }
    buf[stored] = '\0';
    if (got > stored) {
        ESP_LOGW(TAG, "event of %d bytes too large, acknowledging only", got);
        /* Still ack it so Slack does not resend: envelope_id comes first. */
        char *e = strstr(buf, "\"envelope_id\":\"");
        if (e) {
            e += 15;
            char *q = strchr(e, '"');
            if (q && q - e < 60) {
                char ack[96];
                int n = snprintf(ack, sizeof(ack), "{\"envelope_id\":\"%.*s\"}", (int)(q - e), e);
                esp_transport_ws_send_raw(ws, WS_TRANSPORT_OPCODES_TEXT | WS_TRANSPORT_OPCODES_FIN, ack, n, 5000);
            }
        }
        return 0;
    }
    return stored;
}

static void run_session(const char *url)
{
    /* wss://host/path?query */
    const char *host = strstr(url, "://");
    host = host ? host + 3 : url;
    const char *slash = strchr(host, '/');
    char hostname[64];
    snprintf(hostname, sizeof(hostname), "%.*s", slash ? (int)(slash - host) : (int)strlen(host), host);
    const char *path = slash ? slash : "/";

    esp_transport_handle_t ssl = esp_transport_ssl_init();
    esp_transport_ssl_crt_bundle_attach(ssl, esp_crt_bundle_attach);
    esp_transport_handle_t ws = esp_transport_ws_init(ssl);
    esp_transport_ws_config_t wc = {
        .ws_path = path,
        .user_agent = "DeepPulse/" DP_FW_VERSION,
        .propagate_control_frames = true,
    };
    esp_transport_ws_set_config(ws, &wc);
    char *buf = malloc(MSG_MAX);

    if (!buf || esp_transport_connect(ws, hostname, 443, 15000) < 0) {
        ESP_LOGW(TAG, "websocket connect to %s failed", hostname);
        strlcpy(s_error, "websocket connect failed", sizeof(s_error));
        goto out;
    }
    TickType_t last_rx = xTaskGetTickCount();
    bool pinged = false;
    while (!s_reconfigure && net_sta_connected()) {
        bool traffic = false;
        int n = read_message(ws, buf, MSG_MAX, &traffic);
        if (n < 0) {
            break;
        }
        if (traffic) {
            last_rx = xTaskGetTickCount();
            pinged = false;
        }
        if (n > 0) {
            handle_message(ws, buf, n);
            if (s_state != SLACK_CONNECTED && s_state != SLACK_CONNECTING) {
                break;
            }
        }
        TickType_t idle = xTaskGetTickCount() - last_rx;
        if (!pinged && idle > pdMS_TO_TICKS(RX_IDLE_PING_MS)) {
            esp_transport_ws_send_raw(ws, WS_TRANSPORT_OPCODES_PING | WS_TRANSPORT_OPCODES_FIN, NULL, 0, 5000);
            pinged = true;
        } else if (idle > pdMS_TO_TICKS(RX_DEAD_MS)) {
            ESP_LOGW(TAG, "connection silent, reconnecting");
            break;
        }
    }
out:
    esp_transport_close(ws);
    esp_transport_destroy(ws);
    esp_transport_destroy(ssl);
    free(buf);
}

static void slack_task(void *arg)
{
    uint32_t backoff = BACKOFF_MIN_MS;
    char *url = malloc(512);
    for (;;) {
        s_reconfigure = false;
        if (!wanted() || !net_sta_connected()) {
            set_state(SLACK_OFF);
            if (!wanted()) {
                s_error[0] = '\0';
            }
            ulTaskNotifyTake(pdTRUE, pdMS_TO_TICKS(5000));
            continue;
        }
        set_state(SLACK_CONNECTING);
        esp_err_t err = open_connection(url, 512);
        if (err == ESP_OK) {
            run_session(url);
            if (s_state == SLACK_CONNECTED) {
                backoff = BACKOFF_MIN_MS;   /* had a working session */
                set_state(SLACK_CONNECTING);
                continue;
            }
        }
        if (s_reconfigure) {
            continue;
        }
        if (err == ESP_ERR_INVALID_ARG) {
            set_state(SLACK_AUTH_ERROR);
            /* Wait for a new token instead of hammering Slack. */
            ulTaskNotifyTake(pdTRUE, portMAX_DELAY);
            continue;
        }
        set_state(SLACK_ERROR);
        ESP_LOGW(TAG, "retry in %lu s", (unsigned long)(backoff / 1000));
        ulTaskNotifyTake(pdTRUE, pdMS_TO_TICKS(backoff));
        backoff = backoff * 2 > BACKOFF_MAX_MS ? BACKOFF_MAX_MS : backoff * 2;
    }
}

esp_err_t slack_init(void)
{
    /* TLS + websocket parsing */
    if (xTaskCreate(slack_task, "slack", 7168, NULL, 3, &s_task) != pdPASS) {
        return ESP_ERR_NO_MEM;
    }
    return ESP_OK;
}

void slack_reconfigure(void)
{
    s_reconfigure = true;
    if (s_task) {
        xTaskNotifyGive(s_task);
    }
}
