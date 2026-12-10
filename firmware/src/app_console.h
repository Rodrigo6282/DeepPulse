#pragma once
#include "esp_err.h"

/* Interactive bring-up console over the native USB (USB-Serial-JTAG).
 * Type "help" for the command list. */
esp_err_t app_console_start(void);

/* Quick automatic test run at boot and by the "selftest" command. */
void app_selftest(void);

/* Human-readable reason of the last reset (esp_reset_reason). */
const char *reset_reason_str(void);
