#pragma once
#include <stdbool.h>
#include <stddef.h>
#include "esp_err.h"

/* Slack direct (optional, off by default): Slack Socket Mode over the home WiFi.
 *
 * Needs an app-level token (xapp-..., scope connections:write) of a Slack app
 * with Socket Mode on and user event subscriptions (message.im, message.mpim,
 * app_mention...). Setup guide: docs/slack.md.
 *
 * Every event delivered by Slack becomes a "slack" notification, except the
 * user's own messages, bot messages and message subtypes (edits, joins...).
 * Message text is never logged or stored: only the event type is read.
 * While connected, Slack notifications coming from the phone are ignored so
 * the same message does not alert twice. */

typedef enum {
    SLACK_OFF = 0,          /* disabled, no token or no home WiFi */
    SLACK_CONNECTING,
    SLACK_CONNECTED,
    SLACK_AUTH_ERROR,       /* token rejected: fix it in the portal/app */
    SLACK_ERROR,            /* network/Slack error, retrying */
} slack_state_t;

esp_err_t slack_init(void);
/* Settings changed (token, enable): reconnect or stop. */
void slack_reconfigure(void);
slack_state_t slack_state(void);
const char *slack_state_str(slack_state_t s);
bool slack_connected(void);
/* Last error from Slack (e.g. "invalid_auth"), empty if none. */
const char *slack_last_error(void);
