#pragma once
#include "esp_err.h"

/* MCP73833 (U2) status outputs, open drain with 10k pull-ups to VDD:
 *   STAT1 -> net CHG     -> IO10
 *   STAT2 -> net CHG_END -> IO8 (strapping pin)
 *   PG    -> not connected on rev.A
 *
 * Decoding (MCP73833 datasheet, status output table — verify against the
 * datasheet revision in use):
 *   STAT1 STAT2
 *     L     H   charging (preconditioning / constant current / constant voltage)
 *     H     L   charge complete
 *     H     H   shutdown (no USB), standby, or temperature/timer FAULT.
 *               Without PG these cannot be told apart on rev.A.
 *     L     L   not expected in normal operation (test mode)
 *
 * Caveat (docs/hardware_review_revA.md, M1): the pull-ups go to VDD while U2 is powered
 * from VBUS. With USB unplugged the STAT pins may be clamped by U2, so "H H" might read
 * differently. Check it in the bring-up. */
typedef enum {
    CHG_STATE_IDLE_OR_FAULT = 0,
    CHG_STATE_CHARGING,
    CHG_STATE_COMPLETE,
    CHG_STATE_UNEXPECTED,
} charger_state_t;

esp_err_t charger_init(void);
charger_state_t charger_get_state(int *stat1, int *stat2);
const char *charger_state_str(charger_state_t s);
