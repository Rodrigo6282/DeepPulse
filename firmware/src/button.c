#include "button.h"
#include "pins.h"
#include "driver/gpio.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/queue.h"
#include "esp_timer.h"

#define POLL_MS       10
#define DEBOUNCE_MS   30

static QueueHandle_t s_queue;
static volatile bool s_pressed;
static uint32_t s_hold_ms;
static void (*s_hold_cb)(void);

void button_set_hold_cb(uint32_t hold_ms, void (*cb)(void))
{
    s_hold_ms = hold_ms;
    s_hold_cb = cb;
}

static uint32_t now_ms(void)
{
    return (uint32_t)(esp_timer_get_time() / 1000);
}

static void button_task(void *arg)
{
    bool stable = false;
    bool last_raw = false;
    uint32_t changed_at = now_ms();
    uint32_t pressed_at = 0;
    bool hold_fired = false;

    for (;;) {
        bool raw = (gpio_get_level(PIN_BTN_1) == BTN_ACTIVE_LEVEL);
        uint32_t t = now_ms();
        if (raw != last_raw) {
            last_raw = raw;
            changed_at = t;
        } else if (raw != stable && (t - changed_at) >= DEBOUNCE_MS) {
            stable = raw;
            s_pressed = stable;
            button_event_t ev = { .pressed = stable, .t_ms = t, .held_ms = 0 };
            if (stable) {
                pressed_at = t;
                hold_fired = false;
            } else {
                ev.held_ms = t - pressed_at;
            }
            xQueueSend(s_queue, &ev, 0); /* drop if nobody is listening */
        }
        if (stable && !hold_fired && s_hold_cb && (t - pressed_at) >= s_hold_ms) {
            hold_fired = true;
            s_hold_cb();
        }
        vTaskDelay(pdMS_TO_TICKS(POLL_MS));
    }
}

esp_err_t button_init(void)
{
    gpio_config_t cfg = {
        .pin_bit_mask = 1ULL << PIN_BTN_1,
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_ENABLE, /* external R15 present; internal one is harmless backup */
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE,
    };
    esp_err_t err = gpio_config(&cfg);
    if (err != ESP_OK) {
        return err;
    }
    s_queue = xQueueCreate(16, sizeof(button_event_t));
    if (s_queue == NULL) {
        return ESP_ERR_NO_MEM;
    }
    if (xTaskCreate(button_task, "button", 2048, NULL, 5, NULL) != pdPASS) {
        return ESP_ERR_NO_MEM;
    }
    return ESP_OK;
}

bool button_is_pressed(void)
{
    return s_pressed;
}

bool button_wait_event(button_event_t *ev, uint32_t timeout_ms)
{
    return xQueueReceive(s_queue, ev, pdMS_TO_TICKS(timeout_ms)) == pdTRUE;
}

void button_flush(void)
{
    xQueueReset(s_queue);
}
