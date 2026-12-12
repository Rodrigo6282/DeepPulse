#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* Notification engine: maps an incoming phone notification (app identifier +
 * category) to an LED color and buzzer pattern, and plays it from its own task.
 *
 * App identifiers are the iOS bundle ID (from ANCS) or the Android package name
 * (from the companion app). Colors/patterns are editable (portal, app) and
 * persisted by settings.c. */

/* Category IDs follow Apple ANCS. The Android companion app sends the same values. */
enum {
    NOTIFY_CAT_OTHER = 0,
    NOTIFY_CAT_INCOMING_CALL = 1,
    NOTIFY_CAT_MISSED_CALL = 2,
    NOTIFY_CAT_VOICEMAIL = 3,
    NOTIFY_CAT_SOCIAL = 4,
    NOTIFY_CAT_SCHEDULE = 5,
    NOTIFY_CAT_EMAIL = 6,
    NOTIFY_CAT_NEWS = 7,
    NOTIFY_CAT_HEALTH = 8,
    NOTIFY_CAT_BUSINESS = 9,
    NOTIFY_CAT_LOCATION = 10,
    NOTIFY_CAT_ENTERTAINMENT = 11,
};

typedef enum {
    NOTIFY_SRC_IOS = 0,
    NOTIFY_SRC_ANDROID,
    NOTIFY_SRC_CONSOLE,
    NOTIFY_SRC_SLACK,     /* Slack direct (Socket Mode over WiFi) */
} notify_src_t;

typedef enum {
    NOTIFY_STATUS_CONNECTED = 0,
    NOTIFY_STATUS_DISCONNECTED,
    NOTIFY_STATUS_BONDED,
    NOTIFY_STATUS_PORTAL_ON,
    NOTIFY_STATUS_PORTAL_OFF,
} notify_status_t;

#define NOTIFY_MAX_IDS 4

typedef struct {
    const char *key;                    /* short name, used in console */
    const char *ids[NOTIFY_MAX_IDS];    /* iOS bundle IDs and Android packages */
    int8_t category;                    /* match by category instead of id; -1 = unused */
    uint8_t r, g, b;
    uint8_t beeps;
    uint16_t beep_ms;
    uint16_t gap_ms;
    uint8_t repeats;
    bool enabled;
} notify_rule_t;

void notify_init(void);
void notify_post(const char *app_id, uint8_t category, notify_src_t src);
void notify_status(notify_status_t st);

size_t notify_rule_count(void);
const notify_rule_t *notify_rule_get(size_t i);
/* Editable access for settings/portal. key and ids are fixed; colors/pattern/enabled can change. */
notify_rule_t *notify_rule_get_mut(size_t i);
const notify_rule_t *notify_rule_find(const char *key);
/* Plays a rule as if a notification had arrived (ignores quiet hours). */
void notify_test_rule(const notify_rule_t *rule);
/* Never returns NULL: falls back to the "other" rule. */
const notify_rule_t *notify_match(const char *app_id, uint8_t category);
const char *notify_src_str(notify_src_t src);
/* While Slack direct is connected, Slack notifications from the phone are dropped (no double alert). */
void notify_set_slack_direct(bool active);
