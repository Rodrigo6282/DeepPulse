#pragma once
#include <stdint.h>
#include "esp_err.h"

/* Buzzer on J2 (net HAPTIC, low-side NMOS Q2, flyback diode D2).
 *
 * The buzzer type on rev.A is not confirmed yet:
 *  - ACTIVE  buzzer: has its own oscillator -> drive IO5 as a plain DC on/off.
 *  - PASSIVE buzzer: needs a square wave at its resonant frequency -> LEDC PWM.
 * Both modes are selectable at runtime from the console ("buzzmode"). */
typedef enum {
    BUZZER_MODE_ACTIVE = 0,
    BUZZER_MODE_PASSIVE,
} buzzer_mode_t;

#define BUZZER_DEFAULT_MODE     BUZZER_MODE_ACTIVE
#define BUZZER_DEFAULT_FREQ_HZ  2700

esp_err_t buzzer_init(buzzer_mode_t mode);
esp_err_t buzzer_set_mode(buzzer_mode_t mode);
buzzer_mode_t buzzer_get_mode(void);
const char *buzzer_mode_str(buzzer_mode_t mode);

/* freq_hz is ignored in ACTIVE mode. */
void buzzer_on(uint32_t freq_hz);
void buzzer_off(void);
/* Blocking beep. */
void buzzer_beep(uint32_t ms, uint32_t freq_hz);
