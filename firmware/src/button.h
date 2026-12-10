#pragma once
#include <stdbool.h>
#include <stdint.h>
#include "esp_err.h"

/* Button on J6 (BTN_1, IO4), external 10k pull-up R15, active LOW.
 * No RC debounce on the board: a 10 ms polling task debounces in software. */
typedef struct {
    bool pressed;       /* true = press, false = release */
    uint32_t t_ms;      /* timestamp (ms since boot) */
    uint32_t held_ms;   /* on release: how long it was held */
} button_event_t;

esp_err_t button_init(void);
bool button_is_pressed(void);
bool button_wait_event(button_event_t *ev, uint32_t timeout_ms);
void button_flush(void);

/* Called once (from the button task) when the button has been held for hold_ms. */
void button_set_hold_cb(uint32_t hold_ms, void (*cb)(void));
