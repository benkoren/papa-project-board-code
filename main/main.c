#include "core/config.h"
#include "core/nvs_storage.h"
#include "core/servo.h"
#include "core/ui/manager.h"
#include "core/wifi.h"
#include "esp_log.h"
#include "gpio_config.h"
#include "ui/menu.h"

static const char *TAG = "main";

#define MAIN_LOOP_UPDATE_MS 100


void app_main(void)
{   
    // Initialize WiFi. Be sure to run 'idf.py menuconfig' to set SSID/password.
    // wifi_init(NULL);

    ESP_ERROR_CHECK(nvs_storage_init());

    config_init();

    // Initialize UI manager (LED display, rotary encoder, buttons).
    // For more details and customization, take a look at the following files:
    //      - ui/input.c: input handlers (i.e. buttons, rotary encoder)
    //      - ui/menu.c: defines the menu structure and handlers
    //      - ui/status.c: renders the status screen
    ui_manager_init();

    servo_init(GPIO_SERVO_1);
    servo_set_motion_profile(GPIO_SERVO_1, 120.0f, 150.0f, 200.0f);

    while (1) {
        // Main loop can be used for whatever you need to do for your project;
        // all of the functionality provided in this example is provided using
        // asynchronous FreeRTOS tasks, so you can just leave this empty if you want.

        vTaskDelay(pdMS_TO_TICKS(MAIN_LOOP_UPDATE_MS));
    }
}
