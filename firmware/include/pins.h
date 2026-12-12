/*
 * pins.h — DSD_DeepPulse_ESP v1.0 rev.A pin map
 *
 * Source of truth: hardware/SHC-DSD_DeepPulse_ESP_v1.0 rev.A(24-02-2025).pdf, page 1
 * (single sheet). Every assignment below was cross-checked against the Altium
 * net cross-reference embedded in the PDF text (e.g. "PIU103 ... NLBTN01" =
 * U1 pin 3 on net BTN_1) and the module pinout drawn on the same page.
 *
 * NOTE: this differs from the initial (unverified) pin list:
 *   BTN_1 is IO4 (not IO3), HAPTIC is IO5 (not IO4), BAT_MON_EN is IO6 (not IO5),
 *   LED_B is IO3 (not IO2), and IO2 is not connected.
 *
 * Do not change a pin here without checking the schematic first.
 */
#pragma once

#include "driver/gpio.h"

/* ---------------------------------------------------------------------------
 * U1 ESP32-C3-WROOM-02-H4
 *
 * Mod.pin  GPIO   Net          Function
 *   1      3V3    VDD          3.3 V rail (TPS78533 output)
 *   2      EN     EN           R1 10k pull-up, TP1 (no RC cap, see docs)
 *   3      IO4    BTN_1        Button on J6, R15 10k pull-up, active LOW
 *   4      IO5    HAPTIC       Q2 gate (R9 1k, R10 10k pull-down), J2 buzzer/haptic, active HIGH
 *   5      IO6    BAT_MON_EN   Q1 gate (R17 10k pull-down), active HIGH
 *   6      IO7    BAT_MON      VBAT/11 divider (R16 10k / R18 1k)  ** NO ADC ON IO7 **
 *   7      IO8    CHG_END      MCP73833 STAT2, open drain, R19 10k pull-up  (strapping)
 *   8      IO9    BOOT         TP6 only                                    (strapping)
 *  10      IO10   CHG          MCP73833 STAT1, open drain, R20 10k pull-up
 *  11      RXD    DEBUG_RX     TP4 (GPIO20) — optional 2nd alert output (rework)
 *  12      TXD    DEBUG_TX     TP5 (GPIO21)
 *  13      IO18   USB_N        USB D-
 *  14      IO19   USB_P        USB D+
 *  15      IO3    LED_B        R4 680R -> J5.4, active LOW (common anode on J5.1 = VDD)
 *  16      IO2    (NC)         strapping, left floating on rev.A
 *  17      IO1    LED_R        R3 680R -> J5.3, active LOW
 *  18      IO0    LED_G        R2 680R -> J5.2, active LOW
 * 9,19-39  GND
 * ------------------------------------------------------------------------- */

/* RGB LED (off-board, connector J5, common anode)
 *
 * Green and blue are SWAPPED with respect to the net names. The schematic routes
 * net LED_G (IO0) to J5.2 and net LED_B (IO3) to J5.4, but on the assembled unit
 * driving IO0 lights the blue die (pure green notifications showed blue,
 * observed by the user on 2026-12-09/12). The LED wired to J5 has a different
 * pin order than the schematic assumes (see the "B R G" silkscreen next to J5).
 * Fix for rev.B: align the J5 pinout with the LED used. */
#define PIN_LED_R           GPIO_NUM_1  /* net LED_R */
#define PIN_LED_G           GPIO_NUM_3  /* net LED_B -> green die */
#define PIN_LED_B           GPIO_NUM_0  /* net LED_G -> blue die */
#define LED_ACTIVE_LEVEL    0           /* sink current: LOW = on */

/* Button (off-board, connector J6) */
#define PIN_BTN_1           GPIO_NUM_4
#define BTN_ACTIVE_LEVEL    0           /* external pull-up, pressed = LOW */

/* Alert outputs (buzzer and/or vibration motor), PWM driven, active HIGH.
 *  - J2: net HAPTIC, low-side NMOS Q2 with flyback D2 (on the board).
 *  - TP4: net DEBUG_RX (GPIO20). Unused by firmware (console is on native USB);
 *    rev.A REWORK needed: external low-side NMOS + flyback diode + gate pull-down.
 * What is connected to each one is a setting (none / buzzer / motor). */
#define PIN_OUT_J2          GPIO_NUM_5
#define PIN_OUT_TP4         GPIO_NUM_20
#define OUT_ACTIVE_LEVEL    1

/* Battery monitor */
#define PIN_BAT_MON_EN      GPIO_NUM_6
#define PIN_BAT_MON         GPIO_NUM_7  /* rev.A: IO7 has no ADC channel. If the board is
                                           reworked to route BAT_MON to an ADC1 pin
                                           (GPIO0..GPIO4), change this define. */
#define BAT_DIV_R_TOP_OHM   10000       /* R16 */
#define BAT_DIV_R_BOT_OHM   1000        /* R18 */
#define BAT_MON_SETTLE_MS   5

/* Charger MCP73833 status (open drain outputs with pull-ups to VDD) */
#define PIN_CHG_STAT1       GPIO_NUM_10 /* net CHG     */
#define PIN_CHG_STAT2       GPIO_NUM_8  /* net CHG_END (strapping pin) */

/* Boot / debug (documentation only, not driven by firmware) */
#define PIN_BOOT            GPIO_NUM_9
#define PIN_DEBUG_TX        GPIO_NUM_21
#define PIN_USB_N           GPIO_NUM_18
#define PIN_USB_P           GPIO_NUM_19
