#pragma once
#include <stdbool.h>
#include "esp_err.h"

/* Battery monitor: VBAT -> R16 10k -> Q1 (enabled by BAT_MON_EN, IO6) -> BAT_MON -> R18 1k -> GND.
 * Ratio 1:11 -> 3.0..4.2 V battery gives 0.27..0.38 V on BAT_MON (ADC 0 dB range).
 *
 * rev.A: BAT_MON is on IO7, which has NO ADC channel on the ESP32-C3. battery_init()
 * detects this and battery_read_mv() returns ESP_ERR_NOT_SUPPORTED. The enable path can
 * still be tested with battery_set_divider() and a multimeter on BAT_MON (R18). */
esp_err_t battery_init(void);
bool battery_adc_available(void);
bool battery_adc_calibrated(void);
void battery_set_divider(bool on);
esp_err_t battery_read_mv(int *vbat_mv, int *vadc_mv);
