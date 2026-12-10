#include "buzzer.h"
#include "pins.h"
#include "driver/gpio.h"
#include "driver/ledc.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"

static const char *TAG = "buzzer";

#define BUZ_TIMER   LEDC_TIMER_1
#define BUZ_MODE    LEDC_LOW_SPEED_MODE
#define BUZ_CH      LEDC_CHANNEL_3
#define BUZ_RES     LEDC_TIMER_10_BIT
#define BUZ_DUTY50  (1 << 9)            /* 50 % of 10-bit */

static buzzer_mode_t s_mode = BUZZER_DEFAULT_MODE;

static esp_err_t setup_active(void)
{
    ledc_stop(BUZ_MODE, BUZ_CH, !BUZZER_ACTIVE_LEVEL); /* harmless if LEDC was never attached */
    gpio_reset_pin(PIN_BUZZER);
    gpio_config_t cfg = {
        .pin_bit_mask = 1ULL << PIN_BUZZER,
        .mode = GPIO_MODE_OUTPUT,
        .pull_up_en = GPIO_PULLUP_DISABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE, /* R10 already pulls Q2 gate down */
        .intr_type = GPIO_INTR_DISABLE,
    };
    esp_err_t err = gpio_config(&cfg);
    gpio_set_level(PIN_BUZZER, !BUZZER_ACTIVE_LEVEL);
    return err;
}

static esp_err_t setup_passive(void)
{
    ledc_timer_config_t tcfg = {
        .speed_mode = BUZ_MODE,
        .duty_resolution = BUZ_RES,
        .timer_num = BUZ_TIMER,
        .freq_hz = BUZZER_DEFAULT_FREQ_HZ,
        .clk_cfg = LEDC_AUTO_CLK,
    };
    esp_err_t err = ledc_timer_config(&tcfg);
    if (err != ESP_OK) {
        return err;
    }
    ledc_channel_config_t ccfg = {
        .gpio_num = PIN_BUZZER,
        .speed_mode = BUZ_MODE,
        .channel = BUZ_CH,
        .intr_type = LEDC_INTR_DISABLE,
        .timer_sel = BUZ_TIMER,
        .duty = 0,
        .hpoint = 0,
    };
    return ledc_channel_config(&ccfg);
}

esp_err_t buzzer_set_mode(buzzer_mode_t mode)
{
    esp_err_t err = (mode == BUZZER_MODE_PASSIVE) ? setup_passive() : setup_active();
    if (err == ESP_OK) {
        s_mode = mode;
        ESP_LOGI(TAG, "mode: %s", buzzer_mode_str(mode));
    } else {
        ESP_LOGE(TAG, "mode %s setup failed: %s", buzzer_mode_str(mode), esp_err_to_name(err));
    }
    return err;
}

esp_err_t buzzer_init(buzzer_mode_t mode)
{
    return buzzer_set_mode(mode);
}

buzzer_mode_t buzzer_get_mode(void)
{
    return s_mode;
}

const char *buzzer_mode_str(buzzer_mode_t mode)
{
    return (mode == BUZZER_MODE_PASSIVE) ? "passive (PWM)" : "active (DC)";
}

void buzzer_on(uint32_t freq_hz)
{
    if (s_mode == BUZZER_MODE_ACTIVE) {
        gpio_set_level(PIN_BUZZER, BUZZER_ACTIVE_LEVEL);
        return;
    }
    if (freq_hz == 0) {
        freq_hz = BUZZER_DEFAULT_FREQ_HZ;
    }
    esp_err_t err = ledc_set_freq(BUZ_MODE, BUZ_TIMER, freq_hz);
    if (err != ESP_OK) {
        ESP_LOGW(TAG, "freq %lu Hz not reachable: %s", (unsigned long)freq_hz, esp_err_to_name(err));
        return;
    }
    ledc_set_duty(BUZ_MODE, BUZ_CH, BUZ_DUTY50);
    ledc_update_duty(BUZ_MODE, BUZ_CH);
}

void buzzer_off(void)
{
    if (s_mode == BUZZER_MODE_ACTIVE) {
        gpio_set_level(PIN_BUZZER, !BUZZER_ACTIVE_LEVEL);
        return;
    }
    ledc_set_duty(BUZ_MODE, BUZ_CH, 0);
    ledc_update_duty(BUZ_MODE, BUZ_CH);
}

void buzzer_beep(uint32_t ms, uint32_t freq_hz)
{
    buzzer_on(freq_hz);
    vTaskDelay(pdMS_TO_TICKS(ms));
    buzzer_off();
}
