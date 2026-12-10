#include "led.h"
#include "pins.h"
#include "driver/ledc.h"
#include "esp_log.h"

static const char *TAG = "led";

#define LED_TIMER      LEDC_TIMER_0
#define LED_MODE       LEDC_LOW_SPEED_MODE
#define LED_FREQ_HZ    5000
#define LED_RES        LEDC_TIMER_8_BIT

typedef struct {
    gpio_num_t gpio;
    ledc_channel_t ch;
} led_chan_t;

static const led_chan_t s_chans[3] = {
    { PIN_LED_R, LEDC_CHANNEL_0 },
    { PIN_LED_G, LEDC_CHANNEL_1 },
    { PIN_LED_B, LEDC_CHANNEL_2 },
};

esp_err_t led_init(void)
{
    ledc_timer_config_t tcfg = {
        .speed_mode = LED_MODE,
        .duty_resolution = LED_RES,
        .timer_num = LED_TIMER,
        .freq_hz = LED_FREQ_HZ,
        .clk_cfg = LEDC_AUTO_CLK,
    };
    esp_err_t err = ledc_timer_config(&tcfg);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "timer config failed: %s", esp_err_to_name(err));
        return err;
    }

    for (int i = 0; i < 3; i++) {
        ledc_channel_config_t ccfg = {
            .gpio_num = s_chans[i].gpio,
            .speed_mode = LED_MODE,
            .channel = s_chans[i].ch,
            .intr_type = LEDC_INTR_DISABLE,
            .timer_sel = LED_TIMER,
            .duty = 0,
            .hpoint = 0,
            /* LEDs are active LOW: invert so duty 0 keeps the pin HIGH (off). */
            .flags.output_invert = (LED_ACTIVE_LEVEL == 0) ? 1 : 0,
        };
        err = ledc_channel_config(&ccfg);
        if (err != ESP_OK) {
            ESP_LOGE(TAG, "channel %d config failed: %s", i, esp_err_to_name(err));
            return err;
        }
    }
    led_off();
    return ESP_OK;
}

void led_set_rgb(uint8_t r, uint8_t g, uint8_t b)
{
    const uint8_t v[3] = { r, g, b };
    for (int i = 0; i < 3; i++) {
        ledc_set_duty(LED_MODE, s_chans[i].ch, v[i]);
        ledc_update_duty(LED_MODE, s_chans[i].ch);
    }
}

void led_off(void)
{
    led_set_rgb(0, 0, 0);
}
