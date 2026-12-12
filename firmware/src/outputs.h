#pragma once
#include <stdbool.h>
#include <stdint.h>
#include "esp_err.h"

/* Alert outputs: J2 (IO5, on board) and TP4 (GPIO20, rev.A rework).
 * Each one is configured as NONE, BUZZER or MOTOR. Both run on a 20 kHz LEDC
 * timer (inaudible), so the duty cycle sets the buzzer volume or the motor
 * vibration intensity. */

typedef enum {
    OUT_NONE = 0,
    OUT_BUZZER = 1,
    OUT_MOTOR = 2,
} out_type_t;

enum { OUT_J2 = 0, OUT_TP4 = 1, OUT_COUNT = 2 };

esp_err_t outputs_init(void);
/* (Re)assign what is connected to each output. Safe to call at runtime. */
esp_err_t outputs_configure(out_type_t j2, out_type_t tp4);
out_type_t outputs_type(int idx);
const char *outputs_type_str(out_type_t t);
bool outputs_type_from_str(const char *s, out_type_t *out);

/* Drive every buzzer/motor output. Duty comes from settings (volume, intensity). */
void outputs_alert(bool buzzer_on, bool motor_on);
void outputs_off(void);
/* Console testing: raw duty 0..100 % on one output. */
void outputs_raw(int idx, uint8_t duty_pct);
