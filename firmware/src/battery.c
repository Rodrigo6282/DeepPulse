#include "battery.h"
#include "pins.h"
#include "driver/gpio.h"
#include "esp_adc/adc_oneshot.h"
#include "esp_adc/adc_cali.h"
#include "esp_adc/adc_cali_scheme.h"
#include "esp_idf_version.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"

static const char *TAG = "battery";

#define BAT_ATTEN        ADC_ATTEN_DB_0   /* ~0..750 mV full scale on ESP32-C3 */
#define BAT_SAMPLES      16
#define ADC_FULLSCALE_MV 750              /* only used if calibration is unavailable */

static adc_oneshot_unit_handle_t s_adc;
static adc_cali_handle_t s_cali;
static adc_channel_t s_chan;
static bool s_adc_ok;
static bool s_cali_ok;

void battery_set_divider(bool on)
{
    gpio_set_level(PIN_BAT_MON_EN, on ? 1 : 0);
}

esp_err_t battery_init(void)
{
    gpio_config_t cfg = {
        .pin_bit_mask = 1ULL << PIN_BAT_MON_EN,
        .mode = GPIO_MODE_OUTPUT,
        .pull_up_en = GPIO_PULLUP_DISABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE, /* R17 pulls Q1 gate down */
        .intr_type = GPIO_INTR_DISABLE,
    };
    esp_err_t err = gpio_config(&cfg);
    if (err != ESP_OK) {
        return err;
    }
    battery_set_divider(false);

    adc_unit_t unit;
    if (adc_oneshot_io_to_channel(PIN_BAT_MON, &unit, &s_chan) != ESP_OK) {
        ESP_LOGW(TAG, "GPIO%d has no ADC channel (rev.A hardware issue): battery voltage "
                      "cannot be measured. Divider enable is still testable.", PIN_BAT_MON);
        return ESP_ERR_NOT_SUPPORTED;
    }

    adc_oneshot_unit_init_cfg_t ucfg = {
        .unit_id = unit,
        .ulp_mode = ADC_ULP_MODE_DISABLE,
    };
    err = adc_oneshot_new_unit(&ucfg, &s_adc);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "adc unit init failed: %s", esp_err_to_name(err));
        return err;
    }
    adc_oneshot_chan_cfg_t ccfg = {
        .atten = BAT_ATTEN,
        .bitwidth = ADC_BITWIDTH_DEFAULT,
    };
    err = adc_oneshot_config_channel(s_adc, s_chan, &ccfg);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "adc channel config failed: %s", esp_err_to_name(err));
        return err;
    }
    s_adc_ok = true;

    adc_cali_curve_fitting_config_t cal = {
        .unit_id = unit,
#if ESP_IDF_VERSION >= ESP_IDF_VERSION_VAL(5, 1, 0)
        .chan = s_chan,
#endif
        .atten = BAT_ATTEN,
        .bitwidth = ADC_BITWIDTH_DEFAULT,
    };
    s_cali_ok = (adc_cali_create_scheme_curve_fitting(&cal, &s_cali) == ESP_OK);
    if (!s_cali_ok) {
        ESP_LOGW(TAG, "ADC calibration unavailable (eFuse not burned?), using raw scaling");
    }
    return ESP_OK;
}

bool battery_adc_available(void)
{
    return s_adc_ok;
}

bool battery_adc_calibrated(void)
{
    return s_cali_ok;
}

esp_err_t battery_read_mv(int *vbat_mv, int *vadc_mv)
{
    if (!s_adc_ok) {
        return ESP_ERR_NOT_SUPPORTED;
    }

    battery_set_divider(true);
    vTaskDelay(pdMS_TO_TICKS(BAT_MON_SETTLE_MS));

    int sum = 0;
    for (int i = 0; i < BAT_SAMPLES; i++) {
        int raw = 0;
        esp_err_t err = adc_oneshot_read(s_adc, s_chan, &raw);
        if (err != ESP_OK) {
            battery_set_divider(false);
            return err;
        }
        sum += raw;
    }
    battery_set_divider(false);

    int raw_avg = sum / BAT_SAMPLES;
    int mv = 0;
    if (s_cali_ok) {
        adc_cali_raw_to_voltage(s_cali, raw_avg, &mv);
    } else {
        mv = raw_avg * ADC_FULLSCALE_MV / 4095;
    }

    if (vadc_mv) {
        *vadc_mv = mv;
    }
    if (vbat_mv) {
        *vbat_mv = mv * (BAT_DIV_R_TOP_OHM + BAT_DIV_R_BOT_OHM) / BAT_DIV_R_BOT_OHM;
    }
    return ESP_OK;
}
