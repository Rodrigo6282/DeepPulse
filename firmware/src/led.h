#pragma once
#include <stdint.h>
#include "esp_err.h"

/* RGB LED on J5 (common anode to VDD, cathodes sunk by IO1/IO0/IO3 through 680R).
 * Driven with LEDC PWM, output inverted in hardware so 0 = off, 255 = full on. */
esp_err_t led_init(void);
void led_set_rgb(uint8_t r, uint8_t g, uint8_t b);
void led_off(void);
