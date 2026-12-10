#include "charger.h"
#include "pins.h"
#include "driver/gpio.h"

esp_err_t charger_init(void)
{
    gpio_config_t cfg = {
        .pin_bit_mask = (1ULL << PIN_CHG_STAT1) | (1ULL << PIN_CHG_STAT2),
        .mode = GPIO_MODE_INPUT,
        /* External pull-ups R19/R20 exist; keep internal pulls off so the reading
         * reflects the board, not the chip. */
        .pull_up_en = GPIO_PULLUP_DISABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE,
    };
    return gpio_config(&cfg);
}

charger_state_t charger_get_state(int *stat1, int *stat2)
{
    int s1 = gpio_get_level(PIN_CHG_STAT1);
    int s2 = gpio_get_level(PIN_CHG_STAT2);
    if (stat1) {
        *stat1 = s1;
    }
    if (stat2) {
        *stat2 = s2;
    }
    if (!s1 && s2) {
        return CHG_STATE_CHARGING;
    }
    if (s1 && !s2) {
        return CHG_STATE_COMPLETE;
    }
    if (s1 && s2) {
        return CHG_STATE_IDLE_OR_FAULT;
    }
    return CHG_STATE_UNEXPECTED;
}

const char *charger_state_str(charger_state_t s)
{
    switch (s) {
    case CHG_STATE_CHARGING:       return "CHARGING";
    case CHG_STATE_COMPLETE:       return "COMPLETE";
    case CHG_STATE_IDLE_OR_FAULT:  return "NO USB / STANDBY / FAULT";
    default:                       return "UNEXPECTED (both LOW)";
    }
}
