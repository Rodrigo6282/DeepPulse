#include "outputs.h"
#include <string.h>
#include "pins.h"
#include "settings.h"
#include "driver/gpio.h"
#include "driver/ledc.h"
#include "esp_log.h"

static const char *TAG = "outputs";

#define OUT_TIMER   LEDC_TIMER_1
#define OUT_MODE    LEDC_LOW_SPEED_MODE
#define OUT_FREQ_HZ 20000
#define OUT_RES     LEDC_TIMER_10_BIT
#define OUT_MAX     ((1 << 10) - 1)

static const struct {
    gpio_num_t gpio;
    ledc_channel_t ch;
} s_hw[OUT_COUNT] = {
    [OUT_J2]  = { PIN_OUT_J2,  LEDC_CHANNEL_3 },
    [OUT_TP4] = { PIN_OUT_TP4, LEDC_CHANNEL_4 },
};

static out_type_t s_type[OUT_COUNT];

const char *outputs_type_str(out_type_t t)
{
    switch (t) {
    case OUT_BUZZER: return "buzzer";
    case OUT_MOTOR:  return "motor";
    default:         return "none";
    }
}

bool outputs_type_from_str(const char *s, out_type_t *out)
{
    if (!strcmp(s, "none"))   { *out = OUT_NONE;   return true; }
    if (!strcmp(s, "buzzer")) { *out = OUT_BUZZER; return true; }
    if (!strcmp(s, "motor"))  { *out = OUT_MOTOR;  return true; }
    return false;
}

static void set_duty(int idx, uint8_t pct)
{
    if (s_type[idx] == OUT_NONE) {
        return;
    }
    if (pct > 100) {
        pct = 100;
    }
    uint32_t duty = (uint32_t)OUT_MAX * pct / 100;
    ledc_set_duty(OUT_MODE, s_hw[idx].ch, duty);
    ledc_update_duty(OUT_MODE, s_hw[idx].ch);
}

static esp_err_t attach(int idx)
{
    ledc_channel_config_t c = {
        .gpio_num = s_hw[idx].gpio,
        .speed_mode = OUT_MODE,
        .channel = s_hw[idx].ch,
        .intr_type = LEDC_INTR_DISABLE,
        .timer_sel = OUT_TIMER,
        .duty = 0,
        .hpoint = 0,
        .flags.output_invert = OUT_ACTIVE_LEVEL ? 0 : 1,
    };
    return ledc_channel_config(&c);
}

static void detach(int idx)
{
    ledc_stop(OUT_MODE, s_hw[idx].ch, !OUT_ACTIVE_LEVEL);
    gpio_reset_pin(s_hw[idx].gpio); /* back to input; external gate pull-down keeps it off */
}

esp_err_t outputs_init(void)
{
    ledc_timer_config_t t = {
        .speed_mode = OUT_MODE,
        .duty_resolution = OUT_RES,
        .timer_num = OUT_TIMER,
        .freq_hz = OUT_FREQ_HZ,
        .clk_cfg = LEDC_AUTO_CLK,
    };
    esp_err_t err = ledc_timer_config(&t);
    if (err != ESP_OK) {
        return err;
    }
    const settings_t *st = settings_get();
    return outputs_configure(st->out_j2, st->out_tp4);
}

esp_err_t outputs_configure(out_type_t j2, out_type_t tp4)
{
    const out_type_t want[OUT_COUNT] = { j2, tp4 };
    esp_err_t ret = ESP_OK;
    for (int i = 0; i < OUT_COUNT; i++) {
        bool was = s_type[i] != OUT_NONE, will = want[i] != OUT_NONE;
        if (was && !will) {
            detach(i);
        } else if (!was && will) {
            esp_err_t err = attach(i);
            if (err != ESP_OK) {
                ESP_LOGE(TAG, "output %d attach failed: %s", i, esp_err_to_name(err));
                ret = err;
                continue;
            }
        }
        s_type[i] = want[i];
        set_duty(i, 0);
    }
    ESP_LOGI(TAG, "J2=%s TP4=%s", outputs_type_str(s_type[OUT_J2]), outputs_type_str(s_type[OUT_TP4]));
    return ret;
}

out_type_t outputs_type(int idx)
{
    return (idx >= 0 && idx < OUT_COUNT) ? s_type[idx] : OUT_NONE;
}

void outputs_alert(bool buzzer_on, bool motor_on)
{
    const settings_t *st = settings_get();
    for (int i = 0; i < OUT_COUNT; i++) {
        if (s_type[i] == OUT_BUZZER) {
            set_duty(i, buzzer_on ? st->volume : 0);
        } else if (s_type[i] == OUT_MOTOR) {
            set_duty(i, motor_on ? st->vib_intensity : 0);
        }
    }
}

void outputs_off(void)
{
    for (int i = 0; i < OUT_COUNT; i++) {
        set_duty(i, 0);
    }
}

void outputs_raw(int idx, uint8_t duty_pct)
{
    if (idx >= 0 && idx < OUT_COUNT) {
        set_duty(idx, duty_pct);
    }
}
