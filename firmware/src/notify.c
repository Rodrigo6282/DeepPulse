#include "notify.h"
#include <string.h>
#include "led.h"
#include "outputs.h"
#include "settings.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/queue.h"
#include "esp_log.h"

static const char *TAG = "notify";

/* Rule order matters: category rules first, "other" last (fallback).
 * Bundle IDs / package names to verify on real phones (logged on every notification). */
static notify_rule_t s_rules[] = {
    { .key = "call", .ids = { 0 }, .category = NOTIFY_CAT_INCOMING_CALL,
      .r = 255, .g = 0, .b = 0, .beeps = 3, .beep_ms = 300, .gap_ms = 300, .repeats = 3, .enabled = true },
    { .key = "whatsapp",
      .ids = { "net.whatsapp.WhatsApp", "com.whatsapp", "net.whatsapp.WhatsAppSMB", "com.whatsapp.w4b" },
      .category = -1, .r = 0, .g = 255, .b = 0, .beeps = 2, .beep_ms = 100, .gap_ms = 120, .repeats = 1, .enabled = true },
    { .key = "slack", .ids = { "com.tinyspeck.chatlyio", "com.Slack" },
      .category = -1, .r = 200, .g = 0, .b = 255, .beeps = 1, .beep_ms = 400, .gap_ms = 100, .repeats = 1, .enabled = true },
    { .key = "discord", .ids = { "com.hammerandchisel.discord", "com.discord" },
      .category = -1, .r = 60, .g = 60, .b = 255, .beeps = 3, .beep_ms = 60, .gap_ms = 80, .repeats = 1, .enabled = true },
    { .key = "messenger", .ids = { "com.facebook.Messenger", "com.facebook.orca" },
      .category = -1, .r = 0, .g = 160, .b = 255, .beeps = 2, .beep_ms = 250, .gap_ms = 150, .repeats = 1, .enabled = true },
    { .key = "other", .ids = { 0 }, .category = -1,
      .r = 180, .g = 180, .b = 180, .beeps = 1, .beep_ms = 50, .gap_ms = 100, .repeats = 1, .enabled = true },
};
#define RULE_COUNT (sizeof(s_rules) / sizeof(s_rules[0]))
#define RULE_OTHER (&s_rules[RULE_COUNT - 1])

typedef enum { ITEM_NOTIFICATION, ITEM_STATUS } item_kind_t;

typedef struct {
    item_kind_t kind;
    char app_id[64];
    uint8_t category;
    notify_src_t src;
    notify_status_t status;
} notify_item_t;

static QueueHandle_t s_queue;
static volatile bool s_slack_direct;

void notify_set_slack_direct(bool active)
{
    s_slack_direct = active;
}

size_t notify_rule_count(void)
{
    return RULE_COUNT;
}

const notify_rule_t *notify_rule_get(size_t i)
{
    return (i < RULE_COUNT) ? &s_rules[i] : NULL;
}

notify_rule_t *notify_rule_get_mut(size_t i)
{
    return (i < RULE_COUNT) ? &s_rules[i] : NULL;
}

const notify_rule_t *notify_rule_find(const char *key)
{
    for (size_t i = 0; i < RULE_COUNT; i++) {
        if (strcmp(s_rules[i].key, key) == 0) {
            return &s_rules[i];
        }
    }
    return NULL;
}

void notify_test_rule(const notify_rule_t *rule)
{
    if (rule == NULL) {
        return;
    }
    notify_post(rule->ids[0] ? rule->ids[0] : "test",
                rule->category >= 0 ? (uint8_t)rule->category : NOTIFY_CAT_OTHER, NOTIFY_SRC_CONSOLE);
}

const char *notify_src_str(notify_src_t src)
{
    switch (src) {
    case NOTIFY_SRC_IOS:     return "iOS";
    case NOTIFY_SRC_ANDROID: return "Android";
    case NOTIFY_SRC_SLACK:   return "Slack";
    default:                 return "console";
    }
}

const notify_rule_t *notify_match(const char *app_id, uint8_t category)
{
    for (size_t i = 0; i < RULE_COUNT - 1; i++) {
        const notify_rule_t *r = &s_rules[i];
        if (r->category >= 0 && r->category == category) {
            return r;
        }
        if (app_id == NULL) {
            continue;
        }
        for (int k = 0; k < NOTIFY_MAX_IDS && r->ids[k]; k++) {
            if (strcmp(app_id, r->ids[k]) == 0) {
                return r;
            }
        }
    }
    return RULE_OTHER;
}

static void play(uint8_t r, uint8_t g, uint8_t b, uint8_t beeps, uint16_t on_ms, uint16_t gap_ms,
                 uint8_t repeats, bool sound, bool vibrate)
{
    const settings_t *st = settings_get();
    r = (uint16_t)r * st->brightness / 100;
    g = (uint16_t)g * st->brightness / 100;
    b = (uint16_t)b * st->brightness / 100;
    for (int rep = 0; rep < repeats; rep++) {
        for (int i = 0; i < beeps; i++) {
            led_set_rgb(r, g, b);
            outputs_alert(sound, vibrate);
            vTaskDelay(pdMS_TO_TICKS(on_ms));
            outputs_off();
            led_off();
            vTaskDelay(pdMS_TO_TICKS(gap_ms));
        }
        if (rep + 1 < repeats) {
            vTaskDelay(pdMS_TO_TICKS(600));
        }
    }
}

static void notify_task(void *arg)
{
    notify_item_t it;
    for (;;) {
        if (xQueueReceive(s_queue, &it, portMAX_DELAY) != pdTRUE) {
            continue;
        }
        if (it.kind == ITEM_STATUS) {
            switch (it.status) {
            case NOTIFY_STATUS_CONNECTED:    play(0, 0, 255, 2, 80, 80, 1, false, false); break;
            case NOTIFY_STATUS_DISCONNECTED: play(255, 0, 0, 1, 200, 50, 1, false, false); break;
            case NOTIFY_STATUS_BONDED:       play(0, 0, 255, 1, 800, 50, 1, true, true); break;
            case NOTIFY_STATUS_PORTAL_ON:    play(0, 255, 255, 3, 150, 150, 1, true, true); break;
            case NOTIFY_STATUS_PORTAL_OFF:   play(0, 255, 255, 1, 800, 50, 1, false, false); break;
            }
            continue;
        }
        const notify_rule_t *rule = notify_match(it.app_id, it.category);
        if (s_slack_direct && (it.src == NOTIFY_SRC_IOS || it.src == NOTIFY_SRC_ANDROID) &&
            !strcmp(rule->key, "slack")) {
            ESP_LOGI(TAG, "[%s] Slack notification ignored (Slack direct is connected)", notify_src_str(it.src));
            continue;
        }
        /* Tests from console/portal ignore quiet hours so the user can hear the pattern. */
        bool quiet = (it.src != NOTIFY_SRC_CONSOLE) && settings_in_quiet_hours();
        bool sound = settings_get()->sound && !quiet;
        bool vibrate = settings_get()->vibrate && !quiet;
        ESP_LOGI(TAG, "[%s] app=%s cat=%u -> rule '%s'%s%s", notify_src_str(it.src), it.app_id,
                 it.category, rule->key, rule->enabled ? "" : " (disabled)", quiet ? " (quiet hours)" : "");
        if (rule->enabled) {
            play(rule->r, rule->g, rule->b, rule->beeps, rule->beep_ms, rule->gap_ms, rule->repeats, sound, vibrate);
        }
    }
}

void notify_init(void)
{
    s_queue = xQueueCreate(8, sizeof(notify_item_t));
    xTaskCreate(notify_task, "notify", 3072, NULL, 4, NULL);
}

void notify_post(const char *app_id, uint8_t category, notify_src_t src)
{
    notify_item_t it = { .kind = ITEM_NOTIFICATION, .category = category, .src = src };
    strlcpy(it.app_id, app_id ? app_id : "", sizeof(it.app_id));
    if (xQueueSend(s_queue, &it, 0) != pdTRUE) {
        ESP_LOGW(TAG, "queue full, dropping notification from %s", it.app_id);
    }
}

void notify_status(notify_status_t st)
{
    notify_item_t it = { .kind = ITEM_STATUS, .status = st };
    xQueueSend(s_queue, &it, 0);
}
