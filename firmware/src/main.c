/*
 * DeepPulse firmware
 * Hardware: DSD_DeepPulse_ESP v1.0 rev.A (ESP32-C3-WROOM-02-H4)
 *
 * Phase 1: bring-up drivers (LED, buzzer/motor outputs, button, battery, charger) + console.
 * Phase 2: phone notifications over BLE (ANCS for iPhone, DeepPulse GATT service
 *          for the Android companion app) -> LED color + buzzer pattern per app.
 * Phase 3: configuration portal (WiFi AP + captive web page), settings in NVS.
 */
#include "esp_log.h"
#include "nvs_flash.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "led.h"
#include "outputs.h"
#include "esp_ota_ops.h"
#include "net.h"
#include "ota.h"
#include "slack.h"
#include "button.h"
#include "battery.h"
#include "charger.h"
#include "notify.h"
#include "dp_ble.h"
#include "settings.h"
#include "portal.h"
#include "app_console.h"

static const char *TAG = "main";

#define PORTAL_HOLD_MS 3000

/* Holding the button 3 s toggles the configuration portal. */
static void on_button_hold(void)
{
    portal_request(!portal_active());
}

static void check(const char *what, esp_err_t err)
{
    if (err == ESP_OK) {
        ESP_LOGI(TAG, "%-8s OK", what);
    } else {
        ESP_LOGW(TAG, "%-8s %s", what, esp_err_to_name(err));
    }
}

static esp_err_t nvs_init(void)
{
    esp_err_t err = nvs_flash_init();
    if (err == ESP_ERR_NVS_NO_FREE_PAGES || err == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_LOGW(TAG, "NVS partition reformatted (bonds lost)");
        nvs_flash_erase();
        err = nvs_flash_init();
    }
    return err;
}

void app_main(void)
{
    ESP_LOGI(TAG, "DeepPulse fw %s, last reset: %s", DP_FW_VERSION, reset_reason_str());
    check("nvs", nvs_init());          /* BLE bonds and PHY calibration */
    check("led", led_init());
    check("settings", settings_init());   /* outputs read their type and levels from here */
    check("outputs", outputs_init());
    check("button", button_init());
    check("battery", battery_init());   /* ESP_ERR_NOT_SUPPORTED expected on rev.A */
    check("charger", charger_init());

    /* Give the USB host time to open the port so the self-test output is visible. */
    vTaskDelay(pdMS_TO_TICKS(1500));
    app_selftest();

    notify_init();
    check("net", net_init());          /* home WiFi only if Slack or auto-update need it */
    check("ble", dp_ble_init());
    check("portal", portal_init());
    check("ota", ota_init());
    check("slack", slack_init());
    button_set_hold_cb(PORTAL_HOLD_MS, on_button_hold);

    esp_err_t err = app_console_start();
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "console failed: %s", esp_err_to_name(err));
    }

    /* Everything came up: keep this image. If an OTA image crashes before this
     * point, the bootloader rolls back to the previous one on the next reset. */
    esp_ota_img_states_t state;
    if (esp_ota_get_state_partition(esp_ota_get_running_partition(), &state) == ESP_OK &&
        state == ESP_OTA_IMG_PENDING_VERIFY) {
        ESP_LOGI(TAG, "new firmware verified, cancelling rollback");
        esp_ota_mark_app_valid_cancel_rollback();
    }
}
