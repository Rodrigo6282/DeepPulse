#include "app_console.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "pins.h"
#include "led.h"
#include "outputs.h"
#include "config_api.h"
#include "button.h"
#include "battery.h"
#include "charger.h"
#include "notify.h"
#include "dp_ble.h"
#include "settings.h"
#include "portal.h"
#include "esp_console.h"
#include "esp_chip_info.h"
#include "esp_idf_version.h"
#include "esp_timer.h"
#include "esp_system.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

const char *reset_reason_str(void)
{
    switch (esp_reset_reason()) {
    case ESP_RST_POWERON:   return "power-on";
    case ESP_RST_SW:        return "software restart";
    case ESP_RST_PANIC:     return "PANIC (crash)";
    case ESP_RST_INT_WDT:   return "interrupt watchdog";
    case ESP_RST_TASK_WDT:  return "task watchdog";
    case ESP_RST_WDT:       return "other watchdog";
    case ESP_RST_BROWNOUT:  return "BROWNOUT (supply dropped)";
    case ESP_RST_USB:       return "USB (flash/monitor reset)";
    case ESP_RST_EXT:       return "external pin (EN)";
    case ESP_RST_DEEPSLEEP: return "deep sleep wake";
    default:                return "unknown";
    }
}

static int clamp_255(int v)
{
    return v < 0 ? 0 : (v > 255 ? 255 : v);
}

/* ---------------------------------------------------------------- info */
static int cmd_info(int argc, char **argv)
{
    esp_chip_info_t chip;
    esp_chip_info(&chip);
    printf("DeepPulse firmware %s | HW DSD_DeepPulse_ESP v1.0 rev.A\n", DP_FW_VERSION);
    printf("Chip ESP32-C3 rev %d.%d, %d core(s) | ESP-IDF %s\n",
           chip.revision / 100, chip.revision % 100, chip.cores, esp_get_idf_version());
    printf("Pins: LED R/G/B=IO%d/IO%d/IO%d (active LOW)  BTN_1=IO%d  OUT J2=IO%d TP4=GPIO%d\n",
           PIN_LED_R, PIN_LED_G, PIN_LED_B, PIN_BTN_1, PIN_OUT_J2, PIN_OUT_TP4);
    printf("      BAT_MON_EN=IO%d  BAT_MON=IO%d  CHG(STAT1)=IO%d  CHG_END(STAT2)=IO%d\n",
           PIN_BAT_MON_EN, PIN_BAT_MON, PIN_CHG_STAT1, PIN_CHG_STAT2);
    printf("Uptime %lld s | last reset: %s | heap free %lu (min %lu) bytes\n", esp_timer_get_time() / 1000000,
           reset_reason_str(), (unsigned long)esp_get_free_heap_size(), (unsigned long)esp_get_minimum_free_heap_size());
    printf("Outputs: J2=%s TP4=%s | Battery ADC: %s\n", outputs_type_str(outputs_type(OUT_J2)),
           outputs_type_str(outputs_type(OUT_TP4)),
           battery_adc_available() ? (battery_adc_calibrated() ? "OK (calibrated)" : "OK (uncalibrated)")
                                   : "NOT AVAILABLE (IO7 has no ADC on rev.A)");
    return 0;
}

/* ---------------------------------------------------------------- LED */
static int cmd_led(int argc, char **argv)
{
    if (argc != 4) {
        printf("usage: led <r> <g> <b>   (0..255 each)\n");
        return 1;
    }
    led_set_rgb(clamp_255(atoi(argv[1])), clamp_255(atoi(argv[2])), clamp_255(atoi(argv[3])));
    return 0;
}

static void led_sequence(int step_ms)
{
    static const struct { const char *name; uint8_t r, g, b; } seq[] = {
        { "red",   255, 0,   0   },
        { "green", 0,   255, 0   },
        { "blue",  0,   0,   255 },
        { "white", 255, 255, 255 },
    };
    for (size_t i = 0; i < sizeof(seq) / sizeof(seq[0]); i++) {
        printf("  LED %s\n", seq[i].name);
        led_set_rgb(seq[i].r, seq[i].g, seq[i].b);
        vTaskDelay(pdMS_TO_TICKS(step_ms));
    }
    led_off();
}

static int cmd_ledtest(int argc, char **argv)
{
    printf("LED test: red, green, blue, white (1 s each). Green/blue are expected to be dim "
           "on rev.A (680R with Vf ~3.2 V).\n");
    led_sequence(1000);
    printf("  fade red 0->255\n");
    for (int v = 0; v <= 255; v += 5) {
        led_set_rgb(v, 0, 0);
        vTaskDelay(pdMS_TO_TICKS(20));
    }
    led_off();
    return 0;
}

/* ---------------------------------------------------------------- button */
static int cmd_btn(int argc, char **argv)
{
    int secs = (argc > 1) ? atoi(argv[1]) : 10;
    if (secs <= 0) {
        secs = 10;
    }
    printf("Button monitor for %d s (BTN_1 / IO%d). Current: %s\n", secs, PIN_BTN_1,
           button_is_pressed() ? "PRESSED" : "released");
    button_flush();
    int presses = 0;
    int64_t end = esp_timer_get_time() + (int64_t)secs * 1000000;
    while (esp_timer_get_time() < end) {
        button_event_t ev;
        if (button_wait_event(&ev, 100)) {
            if (ev.pressed) {
                presses++;
                printf("  [%lu ms] PRESS #%d\n", (unsigned long)ev.t_ms, presses);
                led_set_rgb(0, 0, 255);
            } else {
                printf("  [%lu ms] release (held %lu ms)\n", (unsigned long)ev.t_ms,
                       (unsigned long)ev.held_ms);
                led_off();
            }
        }
    }
    led_off();
    printf("Done: %d press(es)\n", presses);
    return 0;
}

/* ---------------------------------------------------------------- outputs */
static void pulse_outputs(bool buzzer, bool motor, int ms)
{
    outputs_alert(buzzer, motor);
    vTaskDelay(pdMS_TO_TICKS(ms));
    outputs_off();
}

static int cmd_buzz(int argc, char **argv)
{
    int ms = (argc > 1) ? atoi(argv[1]) : 200;
    if (ms <= 0 || ms > 5000) {
        printf("usage: buzz [ms=200]   (1..5000, volume from settings: %u%%)\n", settings_get()->volume);
        return 1;
    }
    printf("Buzzer outputs on for %d ms at %u%%\n", ms, settings_get()->volume);
    pulse_outputs(true, false, ms);
    return 0;
}

static int cmd_vib(int argc, char **argv)
{
    int ms = (argc > 1) ? atoi(argv[1]) : 400;
    if (ms <= 0 || ms > 5000) {
        printf("usage: vib [ms=400]   (1..5000, intensity from settings: %u%%)\n", settings_get()->vib_intensity);
        return 1;
    }
    printf("Motor outputs on for %d ms at %u%%\n", ms, settings_get()->vib_intensity);
    pulse_outputs(false, true, ms);
    return 0;
}

static int out_index(const char *s)
{
    if (!strcmp(s, "j2")) {
        return OUT_J2;
    }
    if (!strcmp(s, "tp4")) {
        return OUT_TP4;
    }
    return -1;
}

static int cmd_out(int argc, char **argv)
{
    settings_t *st = settings_get();
    if (argc == 1) {
        printf("J2 (IO%d): %s | TP4 (GPIO%d, needs rework): %s | volume %u%% | vibration %u%%\n",
               PIN_OUT_J2, outputs_type_str(outputs_type(OUT_J2)), PIN_OUT_TP4,
               outputs_type_str(outputs_type(OUT_TP4)), st->volume, st->vib_intensity);
        printf("usage: out <j2|tp4> <none|buzzer|motor>  |  out test <j2|tp4> [pct=100] [ms=300]\n");
        return 0;
    }
    if (argc >= 3 && !strcmp(argv[1], "test")) {
        int idx = out_index(argv[2]);
        int pct = (argc > 3) ? atoi(argv[3]) : 100;
        int ms = (argc > 4) ? atoi(argv[4]) : 300;
        if (idx < 0 || pct < 0 || pct > 100 || ms <= 0 || ms > 5000) {
            printf("usage: out test <j2|tp4> [pct 0..100] [ms 1..5000]\n");
            return 1;
        }
        if (outputs_type(idx) == OUT_NONE) {
            printf("%s is set to none; assign it first\n", argv[2]);
            return 1;
        }
        outputs_raw(idx, (uint8_t)pct);
        vTaskDelay(pdMS_TO_TICKS(ms));
        outputs_raw(idx, 0);
        return 0;
    }
    out_type_t t;
    int idx = (argc == 3) ? out_index(argv[1]) : -1;
    if (idx < 0 || !outputs_type_from_str(argv[2], &t)) {
        printf("usage: out <j2|tp4> <none|buzzer|motor>\n");
        return 1;
    }
    if (idx == OUT_J2) {
        st->out_j2 = t;
    } else {
        st->out_tp4 = t;
    }
    outputs_configure(st->out_j2, st->out_tp4);
    esp_err_t err = settings_save();
    printf("%s = %s (%s)\n", argv[1], argv[2], err == ESP_OK ? "saved" : esp_err_to_name(err));
    return err == ESP_OK ? 0 : 1;
}

/* ---------------------------------------------------------------- battery */
static int cmd_bat(int argc, char **argv)
{
    int vbat = 0, vadc = 0;
    esp_err_t err = battery_read_mv(&vbat, &vadc);
    if (err == ESP_ERR_NOT_SUPPORTED) {
        printf("Battery ADC not available: BAT_MON is on IO%d, which has no ADC on ESP32-C3.\n"
               "Manual check: run 'baten on', measure BAT_MON (R18 top) with a multimeter.\n"
               "Expected VBAT/11 (e.g. 4.2 V -> 0.38 V, 3.7 V -> 0.34 V). Then 'baten off'.\n",
               PIN_BAT_MON);
        return 1;
    }
    if (err != ESP_OK) {
        printf("Battery read failed: %s\n", esp_err_to_name(err));
        return 1;
    }
    printf("BAT_MON = %d mV  ->  VBAT = %d mV%s\n", vadc, vbat,
           battery_adc_calibrated() ? "" : "  (uncalibrated)");
    return 0;
}

static int cmd_baten(int argc, char **argv)
{
    if (argc != 2 || (strcmp(argv[1], "on") && strcmp(argv[1], "off"))) {
        printf("usage: baten on|off   (drives BAT_MON_EN / IO%d)\n", PIN_BAT_MON_EN);
        return 1;
    }
    bool on = strcmp(argv[1], "on") == 0;
    battery_set_divider(on);
    printf("BAT_MON_EN = %s%s\n", on ? "HIGH (divider on)" : "LOW (divider off)",
           on ? " -- remember 'baten off', it drains ~0.35 mA" : "");
    return 0;
}

/* ---------------------------------------------------------------- charger */
static void print_charger(void)
{
    int s1, s2;
    charger_state_t st = charger_get_state(&s1, &s2);
    printf("Charger: STAT1(CHG,IO%d)=%d  STAT2(CHG_END,IO%d)=%d  ->  %s\n",
           PIN_CHG_STAT1, s1, PIN_CHG_STAT2, s2, charger_state_str(st));
}

static int cmd_chg(int argc, char **argv)
{
    print_charger();
    return 0;
}

static int cmd_chgmon(int argc, char **argv)
{
    int secs = (argc > 1) ? atoi(argv[1]) : 30;
    if (secs <= 0) {
        secs = 30;
    }
    printf("Charger monitor for %d s: plug/unplug USB and battery, changes are printed.\n", secs);
    int last = -1;
    int64_t end = esp_timer_get_time() + (int64_t)secs * 1000000;
    while (esp_timer_get_time() < end) {
        int s1, s2;
        charger_get_state(&s1, &s2);
        int code = (s1 << 1) | s2;
        if (code != last) {
            last = code;
            printf("  [%lld ms] ", esp_timer_get_time() / 1000);
            print_charger();
        }
        vTaskDelay(pdMS_TO_TICKS(50));
    }
    return 0;
}

/* ---------------------------------------------------------------- selftest */
void app_selftest(void)
{
    printf("\n=== DeepPulse rev.A self-test ===\n");
    led_sequence(300);
    printf("  outputs: J2=%s TP4=%s, short pulse\n", outputs_type_str(outputs_type(OUT_J2)),
           outputs_type_str(outputs_type(OUT_TP4)));
    pulse_outputs(true, true, 100);
    printf("  button: %s\n", button_is_pressed() ? "PRESSED" : "released");
    printf("  ");
    print_charger();
    int vbat, vadc;
    if (battery_read_mv(&vbat, &vadc) == ESP_OK) {
        printf("  battery: %d mV (BAT_MON %d mV)\n", vbat, vadc);
    } else {
        printf("  battery: not measurable on rev.A (IO7 has no ADC)\n");
    }
    printf("=== self-test done. Type 'help' for commands ===\n\n");
}

static int cmd_selftest(int argc, char **argv)
{
    app_selftest();
    return 0;
}

/* ---------------------------------------------------------------- BLE / notifications */
static int cmd_ble(int argc, char **argv)
{
    printf("BLE: %s | encrypted: %s | stored bonds: %d | fw %s\n",
           dp_ble_peer_str(dp_ble_peer()), dp_ble_encrypted() ? "yes" : "no",
           dp_ble_bond_count(), DP_FW_VERSION);
    return 0;
}

static int cmd_bleforget(int argc, char **argv)
{
    esp_err_t err = dp_ble_forget_all();
    printf("Bonds %s. Also remove 'DeepPulse' from the phone's Bluetooth list before pairing again.\n",
           err == ESP_OK ? "deleted" : "could not be deleted");
    return err == ESP_OK ? 0 : 1;
}

static int cmd_rules(int argc, char **argv)
{
    printf("%-10s %-4s %-13s %-22s %s\n", "rule", "on", "color", "pattern", "matches");
    for (size_t i = 0; i < notify_rule_count(); i++) {
        const notify_rule_t *r = notify_rule_get(i);
        char color[16], pattern[32];
        snprintf(color, sizeof(color), "%u,%u,%u", r->r, r->g, r->b);
        snprintf(pattern, sizeof(pattern), "%ux%ums gap%u x%u", r->beeps, r->beep_ms, r->gap_ms, r->repeats);
        printf("%-10s %-4s %-13s %-22s ", r->key, r->enabled ? "yes" : "no", color, pattern);
        if (r->category >= 0) {
            printf("category %d", r->category);
        }
        for (int k = 0; k < NOTIFY_MAX_IDS && r->ids[k]; k++) {
            printf("%s%s", k ? ", " : "", r->ids[k]);
        }
        if (r->category < 0 && !r->ids[0]) {
            printf("anything else");
        }
        printf("\n");
    }
    return 0;
}

static int cmd_notify(int argc, char **argv)
{
    if (argc < 2) {
        printf("usage: notify <rule|app_id> [category]\n"
               "  e.g. notify whatsapp | notify com.Slack | notify call | notify x.y.z 6\n");
        return 1;
    }
    const char *app = argv[1];
    uint8_t cat = (argc > 2) ? (uint8_t)atoi(argv[2]) : NOTIFY_CAT_OTHER;
    /* Allow rule names as shortcuts: use the rule's first id or its category. */
    for (size_t i = 0; i < notify_rule_count(); i++) {
        const notify_rule_t *r = notify_rule_get(i);
        if (strcmp(app, r->key) == 0) {
            if (r->category >= 0) {
                cat = (uint8_t)r->category;
            }
            app = r->ids[0] ? r->ids[0] : "console.test";
            break;
        }
    }
    printf("Simulating notification app=%s category=%u -> rule '%s'\n", app, cat, notify_match(app, cat)->key);
    notify_post(app, cat, NOTIFY_SRC_CONSOLE);
    return 0;
}

/* ---------------------------------------------------------------- portal */
static int cmd_portal(int argc, char **argv)
{
    if (argc == 2 && (!strcmp(argv[1], "on") || !strcmp(argv[1], "off"))) {
        portal_request(strcmp(argv[1], "on") == 0);
        printf("Portal %s requested\n", argv[1]);
        return 0;
    }
    const settings_t *st = settings_get();
    int hh, mm;
    bool t = settings_local_time(&hh, &mm);
    printf("Portal: %s | WiFi \"%s\" (%s) | http://%s\n", portal_active() ? "ON" : "off", portal_ssid(),
           strlen(st->ap_pass) < 8 ? "open" : "WPA2", PORTAL_AP_IP);
    printf("Settings: brightness %u%%, sound %s (%u%%), vibration %s (%u%%), quiet %s %02u:00-%02u:00, tz %+d min, clock %s",
           st->brightness, st->sound ? "on" : "off", st->volume, st->vibrate ? "on" : "off",
           st->vib_intensity, st->quiet_en ? "on" : "off", st->quiet_start,
           st->quiet_end, st->tz_offset_min, t ? "" : "not set");
    if (t) {
        printf("%02d:%02d%s", hh, mm, settings_in_quiet_hours() ? " (quiet now)" : "");
    }
    printf("\nusage: portal [on|off]\n");
    return 0;
}

/* ---------------------------------------------------------------- config API */
static int cmd_api(int argc, char **argv)
{
    if (argc < 2 || argc > 3) {
        printf("usage: api <cmd> [args]   e.g. api get | api set wifi_ssid=Casa&wifi_pass=secreto | api ota_check\n");
        return 1;
    }
    char *resp = malloc(CONFIG_API_RESP_MAX);
    if (!resp) {
        return 1;
    }
    config_api_command(argv[1], argc == 3 ? argv[2] : "", resp, CONFIG_API_RESP_MAX);
    printf("%s\n", resp);
    free(resp);
    return 0;
}

/* ---------------------------------------------------------------- registration */
esp_err_t app_console_start(void)
{
    esp_console_repl_t *repl = NULL;
    esp_console_repl_config_t repl_cfg = ESP_CONSOLE_REPL_CONFIG_DEFAULT();
    repl_cfg.prompt = "deeppulse> ";
    esp_console_dev_usb_serial_jtag_config_t hw_cfg = ESP_CONSOLE_DEV_USB_SERIAL_JTAG_CONFIG_DEFAULT();
    esp_err_t err = esp_console_new_repl_usb_serial_jtag(&hw_cfg, &repl_cfg, &repl);
    if (err != ESP_OK) {
        return err;
    }

    esp_console_register_help_command();
    const esp_console_cmd_t cmds[] = {
        { .command = "info",     .help = "Board, chip and pin info",                       .func = cmd_info },
        { .command = "selftest", .help = "Quick test of all peripherals",                  .func = cmd_selftest },
        { .command = "led",      .help = "Set LED color: led <r> <g> <b> (0..255)",        .func = cmd_led },
        { .command = "ledtest",  .help = "Cycle red, green, blue, white and a fade",       .func = cmd_ledtest },
        { .command = "btn",      .help = "Monitor button events: btn [seconds=10]",        .func = cmd_btn },
        { .command = "buzz",     .help = "Pulse buzzer outputs: buzz [ms=200]",            .func = cmd_buzz },
        { .command = "vib",      .help = "Pulse motor outputs: vib [ms=400]",              .func = cmd_vib },
        { .command = "out",      .help = "Outputs: out | out <j2|tp4> <none|buzzer|motor> | out test", .func = cmd_out },
        { .command = "bat",      .help = "Read battery voltage (needs ADC pin)",           .func = cmd_bat },
        { .command = "baten",    .help = "Force battery divider: baten on|off",            .func = cmd_baten },
        { .command = "chg",      .help = "Read charger status (STAT1/STAT2)",              .func = cmd_chg },
        { .command = "chgmon",   .help = "Monitor charger status changes: chgmon [s=30]",  .func = cmd_chgmon },
        { .command = "ble",      .help = "BLE connection and pairing status",              .func = cmd_ble },
        { .command = "bleforget",.help = "Disconnect and delete all paired phones",        .func = cmd_bleforget },
        { .command = "rules",    .help = "List notification rules (app -> color/pattern)", .func = cmd_rules },
        { .command = "notify",   .help = "Simulate a notification: notify <rule|app_id> [cat]", .func = cmd_notify },
        { .command = "portal",   .help = "Config portal status, or portal on|off",         .func = cmd_portal },
        { .command = "api",      .help = "Config API (same as portal/app): api <cmd> [args]", .func = cmd_api },
    };
    for (size_t i = 0; i < sizeof(cmds) / sizeof(cmds[0]); i++) {
        err = esp_console_cmd_register(&cmds[i]);
        if (err != ESP_OK) {
            return err;
        }
    }
    return esp_console_start_repl(repl);
}
