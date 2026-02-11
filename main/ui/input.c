#include "esp_log.h"
#include "core/servo.h"
#include "core/ui/buzzer.h"
#include "core/ui/manager.h"
#include "gpio_config.h"
#include "ui/input.h"

static const char *TAG = "ui_input";



// -- Input handlers --
// 
// NOTE: These all run asynchronously, so keep them efficient, non-blocking, 
// and be mindful of thread safety if accessing shared resources (race conditions,
// etc.).

void ui_input_sw_2_press(void)
{
    buzzer_beep_async(BEEP_SHORT);

    servo_set_angle_smooth(0, GPIO_SERVO_1);
}

void ui_input_sw_3_press(void)
{
    buzzer_beep_async(BEEP_DOUBLE);

    servo_set_angle_smooth(180, GPIO_SERVO_1);
}

void ui_input_rotenc_press(void)
{
    ESP_LOGI(TAG, "Rotary encoder button was pressed; handler was called");
    ui_manager_rotary_encoder_press();
}

void ui_input_rotenc_rotate(int diff)
{
    ESP_LOGI(TAG, "Rotary encoder was rotated by %d steps", diff);
    ui_manager_rotary_encoder_rotate(diff);
}
