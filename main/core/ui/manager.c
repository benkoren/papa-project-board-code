#include "core/config.h"
#include "core/ui/buzzer.h"
#include "core/ui/led_display.h"
#include "core/ui/manager.h"
#include "core/util.h"
#include "driver/gpio.h"
#include "encoder.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"
#include "gpio_config.h"
#include "ui/input.h"
#include "ui/menu.h"
#include "ui/status.h"
#include "stdio.h"


static const char *TAG = "ui_manager";

#define ROTARY_ENCODER_QUEUE_LENGTH 5
#define GPIO_SWITCH_QUEUE_LENGTH 10

#define INPUT_TASK_PRIORITY 7

#define DISPLAY_TASK_PRIORITY 5
#define DISPLAY_UPDATE_RATE_MS 100
#define UI_DISPLAY_TASK_STACK_SIZE 8192

#define MS_IN_HOUR (3600ULL * 1000ULL)


static QueueHandle_t gpio_evt_queue = NULL;

static QueueHandle_t rotary_encoder_queue;
static rotary_encoder_t rotary_encoder;


static menu_config_t* current_menu = NULL;
static int current_menu_count = 0;
static int selected_menu_item_index = 0;
static int menu_scroll_offset = 0;

#define UI_MENU_VISIBLE_ROWS 4  // Number of item rows available below the title line


static const char *current_configurator_variable_name = NULL;
static int32_t configurator_temporary_value = 0;
static menu_item_handler_t pending_post_configurator_handler = NULL;


// Adjust this value based on your button's bounce characteristics (30–80 ms typical)
#define DEBOUNCE_TIME_MS 80

// Static variables to track last valid press time per GPIO
static uint64_t last_press_time_sw2 = 0;
static uint64_t last_press_time_sw3 = 0;
static uint8_t sw2_is_pressed = 0;
static uint8_t sw3_is_pressed = 0;



static void IRAM_ATTR gpio_isr_handler(void* arg)
{
    uint32_t gpio_num = (uint32_t)(uintptr_t)arg;
    xQueueSendFromISR(gpio_evt_queue, &gpio_num, NULL);
}

static void ui_manager_handle_gpio_press(uint32_t gpio_num)
{
    int level = gpio_get_level(gpio_num);
    uint64_t now_ms = esp_timer_get_time() / 1000ULL;

    uint64_t *last_time_ptr = NULL;
    uint8_t *is_pressed_ptr = NULL;
    void (*press_handler)(void) = NULL;

    switch (gpio_num) {
        case GPIO_SW_2:
            last_time_ptr = &last_press_time_sw2;
            is_pressed_ptr = &sw2_is_pressed;
            press_handler = ui_input_sw_2_press;
            break;

        case GPIO_SW_3:
            last_time_ptr = &last_press_time_sw3;
            is_pressed_ptr = &sw3_is_pressed;
            press_handler = ui_input_sw_3_press;
            break;

        default:
            return;
    }

    // Debounce
    if (now_ms - *last_time_ptr < DEBOUNCE_TIME_MS) {
        return;
    }
    *last_time_ptr = now_ms;

    // Handle press/release state machine.
    // Trigger handlers on press (falling edge). Do not re-trigger while held;
    // only clear the pressed state on release (rising edge).
    if (level == 0 && !(*is_pressed_ptr)) {
        // Falling edge + not already pressed = valid press, mark pressed and call handler.
        *is_pressed_ptr = 1;
        if (press_handler != NULL) {
            press_handler();
        }
    } else if (level == 1 && *is_pressed_ptr) {
        // Rising edge + was pressed = valid release, clear pressed flag.
        *is_pressed_ptr = 0;
    }
}

static void ui_manager_gpio_task(void *arg)
{
    uint32_t io_num;
    while (1) {
        if (xQueueReceive(gpio_evt_queue, &io_num, portMAX_DELAY) == pdTRUE) {
            ui_manager_handle_gpio_press(io_num);
        }
    }
}


static const menu_item_config_t* ui_manager_get_selected_menu_item_config(void)
{
    if (selected_menu_item_index < current_menu_count) {
        return &current_menu->items[selected_menu_item_index];
    }
    return NULL;
}

static void ui_manager_select_menu_config(menu_config_t* menu)
{
    current_menu = menu;
    current_menu_count = 0;
    while (menu->items[current_menu_count].label != NULL) {
        current_menu_count++;
    }
    selected_menu_item_index = 0;
    menu_scroll_offset = 0;
}

static uint8_t ui_manager_is_in_menu(void)
{
    return current_menu != NULL;
}

static uint8_t ui_manager_is_in_configurator(void)
{
    return current_configurator_variable_name != NULL;
}

void ui_manager_menu_enter(void)
{
    ui_manager_select_menu_config(&main_menu_config);
    ESP_LOGI(TAG, "Entered menu mode");
}

void ui_manager_menu_exit(void)
{
    current_menu = NULL;
    ESP_LOGI(TAG, "Exited menu mode");
}

void ui_manager_configurator_enter(const char *var_name)
{
    if (!var_name) {
        ESP_LOGE(TAG, "Invalid configurator variable name");
        return;
    }

    current_configurator_variable_name = var_name;
    configurator_temporary_value = config_get_int(var_name);
    ESP_LOGI(TAG, "Entered config mode for '%s': %ld", var_name, configurator_temporary_value);
}

void ui_manager_configurator_exit(void)
{
    if (current_configurator_variable_name) {
        const char *var_name = current_configurator_variable_name;
        int32_t value = configurator_temporary_value;
        menu_item_handler_t handler = pending_post_configurator_handler;

        current_configurator_variable_name = NULL;
        pending_post_configurator_handler = NULL;

        // Save the configured value; only run the post-configurator handler on success
        if (config_set_int(var_name, value)) {
            ESP_LOGI(TAG, "Saved config '%s': %ld", var_name, value);
            if (handler != NULL) {
                handler();
            }
        } else {
            ESP_LOGE(TAG, "Failed to save config '%s'; skipping post_configurator_handler", var_name);
        }
    }
}

static void ui_manager_configurator_increment(void)
{
    // Handle new config variable system
    if (!current_configurator_variable_name) {
        ESP_LOGW(TAG, "Attempting to increment config value without active configurator");
        return;
    }


    const config_var_t *var = config_get_metadata(current_configurator_variable_name);
    
    if (!var) {
        ESP_LOGE(TAG, "Failed to get metadata for config variable '%s'", current_configurator_variable_name);
        return;
    }


    int32_t new_value = configurator_temporary_value + var->step;

    if (new_value <= var->max_value) {
        configurator_temporary_value = new_value;
    } else {
        configurator_temporary_value = var->max_value;
    }
    
    ESP_LOGI(TAG, "Config '%s' value: %ld", current_configurator_variable_name, configurator_temporary_value);
}

static void ui_manager_configurator_decrement(void)
{
    // Handle new config variable system
    if (!current_configurator_variable_name) {
        ESP_LOGW(TAG, "Attempting to decrement config value without active configurator");
        return;
    }


    const config_var_t *var = config_get_metadata(current_configurator_variable_name);
    if (!var) {
        ESP_LOGE(TAG, "Failed to get metadata for config variable '%s'", current_configurator_variable_name);
        return;
    }


    int32_t new_value = configurator_temporary_value - var->step;
    if (new_value >= var->min_value) {
        configurator_temporary_value = new_value;
    } else {
        configurator_temporary_value = var->min_value;
    }
    ESP_LOGI(TAG, "Config '%s' value: %ld", current_configurator_variable_name, configurator_temporary_value);
}

static void ui_manager_menu_up(void)
{
    if (current_menu_count <= 0) return;

    if (selected_menu_item_index > 0) selected_menu_item_index--;
    else selected_menu_item_index = current_menu_count - 1;

    // Scroll window up if selection moved above the visible area
    if (selected_menu_item_index < menu_scroll_offset) {
        menu_scroll_offset = selected_menu_item_index;
    } else if (selected_menu_item_index == current_menu_count - 1) {
        // Wrapped to bottom -- show the last page
        menu_scroll_offset = current_menu_count - UI_MENU_VISIBLE_ROWS;
        if (menu_scroll_offset < 0) menu_scroll_offset = 0;
    }
}

static void ui_manager_menu_down(void)
{
    if (current_menu_count <= 0) return;

    if (selected_menu_item_index < current_menu_count - 1) selected_menu_item_index++;
    else selected_menu_item_index = 0;

    // Scroll window down if selection moved below the visible area
    if (selected_menu_item_index >= menu_scroll_offset + UI_MENU_VISIBLE_ROWS) {
        menu_scroll_offset = selected_menu_item_index - UI_MENU_VISIBLE_ROWS + 1;
    } else if (selected_menu_item_index == 0) {
        // Wrapped to top -- reset scroll
        menu_scroll_offset = 0;
    }
}


static void ui_manager_rotary_encoder_task(void *arg)
{
    while (1) {
        rotary_encoder_event_t event;

        // Efficiently blocks when there are no events, and wakes up immediately when an event is posted by the rotary encoder ISR
        if (xQueueReceive(rotary_encoder_queue, &event, portMAX_DELAY) != pdTRUE) return;

        switch (event.type) {
            case RE_ET_BTN_PRESSED:
                ui_input_rotenc_press();
            break;
            case RE_ET_CHANGED:
                ui_input_rotenc_rotate(event.diff);
                break;
            default:
                break;
        }
    }   
}

void ui_manager_rotary_encoder_press(void) {
    if (ui_manager_is_in_configurator()) {
        ui_manager_configurator_exit();
    } else if (!ui_manager_is_in_menu()) {
        ui_manager_menu_enter();
    } else {
        const menu_item_config_t *cfg = ui_manager_get_selected_menu_item_config();
        ESP_LOGI(TAG, "Menu item selected: %s", cfg ? cfg->label : "NULL");
        
        if (cfg) {
            if (cfg->configurator) {
                pending_post_configurator_handler = cfg->post_configurator_handler;
                ui_manager_configurator_enter(cfg->configurator);
            } else if (cfg->handler) {
                cfg->handler();
            } else if (cfg->submenu) {
                ui_manager_select_menu_config((menu_config_t*)cfg->submenu);
            }
        }
    }
}

void ui_manager_rotary_encoder_rotate(int diff) {
    if (ui_manager_is_in_configurator()) {
        if (diff > 0) ui_manager_configurator_decrement(); else ui_manager_configurator_increment();
    } else if (ui_manager_is_in_menu()) {
        if (diff > 0) ui_manager_menu_down(); else ui_manager_menu_up();
    }
}


static void ui_manager_render(void)
{
    // Clear display buffer then render either menu or status using led_display primitives
    led_display_clear_buffer();

    if (ui_manager_is_in_configurator()) {
        const config_var_t *var_meta = NULL;
        int32_t current_value = 0;
        char current_value_str[16] = {0};
        const char *unit = NULL;
        int32_t min_val = 0;
        int32_t max_val = 0;

        if (!current_configurator_variable_name) {
            ESP_LOGE(TAG, "Inconsistent state: in configurator but variable name is NULL");
            return;
        }

        var_meta = config_get_metadata(current_configurator_variable_name);
        if (!var_meta) {
            ESP_LOGE(TAG, "Failed to get metadata for current configurator variable '%s'", current_configurator_variable_name);
            return;
        }

        char name_str[32];
        snprintf(name_str, sizeof(name_str), "%s:", var_meta->name);

        current_value = configurator_temporary_value;
        min_val = var_meta->min_value;
        max_val = var_meta->max_value;

        char value_str[32];
        if (var_meta->type == CONFIG_TYPE_INT32 &&
            var_meta->unit == CONFIG_UNIT_HOURS &&
            var_meta->hours_display == CONFIG_HOURS_DISPLAY_DURATION &&
            current_value >= 0) {
            ms_to_duration((uint64_t)current_value * MS_IN_HOUR, current_value_str, sizeof(current_value_str));
            snprintf(value_str, sizeof(value_str), "%s", current_value_str);
        } else {
            unit = config_unit_to_string(var_meta->unit);
            snprintf(value_str, sizeof(value_str), "%ld %s", current_value, unit);
        }

        led_display_draw_string_on_line(0, "- Configure -", 0);
        led_display_draw_string_on_line(2, name_str, 0);
        led_display_draw_string_on_line(3, value_str, 10);

        if (max_val > 0) {
            char range_str[32];
            snprintf(range_str, sizeof(range_str), "(%ld-%ld)", min_val, max_val);
            led_display_draw_string_on_line(4, range_str, 10);
        }
        
    } else if (ui_manager_is_in_menu()) {
        // Render menu view
        led_display_draw_string_on_line(0, current_menu->title, 0);
        for (int i = 0; i < UI_MENU_VISIBLE_ROWS; ++i) {
            int item_index = menu_scroll_offset + i;
            if (item_index >= current_menu_count) break;
            if (item_index == selected_menu_item_index) {
                led_display_draw_char(0, ((i + 1) * 10), '>');
            }
            led_display_draw_string_on_line(i + 1, current_menu->items[item_index].label, 10);
        }
    } else {
        // Render status view
        ui_status_render();
    }

    // Flush composed buffer to screen
    led_display_update();
}

static void ui_manager_display_task(void *arg)
{
    const TickType_t xUpdateRate = pdMS_TO_TICKS(DISPLAY_UPDATE_RATE_MS);
    TickType_t xLastWakeTime = xTaskGetTickCount();

    while (1) {
        ui_manager_render();
        vTaskDelayUntil(&xLastWakeTime, xUpdateRate);
    }
}


void ui_manager_init()
{
    led_display_init(GPIO_LED_DISPLAY_I2C_SCK, GPIO_LED_DISPLAY_I2C_SDA);

    buzzer_init();

    
    // Create event queue for rotary encoders
    rotary_encoder_queue = xQueueCreate(ROTARY_ENCODER_QUEUE_LENGTH, sizeof(rotary_encoder_event_t));

    // Setup rotary encoder library
    ESP_ERROR_CHECK(rotary_encoder_init(rotary_encoder_queue));

    // Add one encoder
    memset(&rotary_encoder, 0, sizeof(rotary_encoder_t));
    rotary_encoder.pin_a = GPIO_ROTARY_ENCODER_A;
    rotary_encoder.pin_b = GPIO_ROTARY_ENCODER_B;
    rotary_encoder.pin_btn = GPIO_ROTARY_ENCODER_SW;
    ESP_ERROR_CHECK(rotary_encoder_add(&rotary_encoder));

    // Configure momentary switch GPIOs with interrupts
    gpio_config_t io_conf = {
        .intr_type = GPIO_INTR_ANYEDGE,
        .mode = GPIO_MODE_INPUT,
        .pin_bit_mask = (1ULL << GPIO_SW_2) | (1ULL << GPIO_SW_3),
        .pull_up_en = GPIO_PULLUP_DISABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
    };
    gpio_config(&io_conf);

    gpio_evt_queue = xQueueCreate(GPIO_SWITCH_QUEUE_LENGTH, sizeof(uint32_t));
    gpio_install_isr_service(0);
    gpio_isr_handler_add(GPIO_SW_2, gpio_isr_handler, (void*)(uintptr_t)GPIO_SW_2);
    gpio_isr_handler_add(GPIO_SW_3, gpio_isr_handler, (void*)(uintptr_t)GPIO_SW_3);
    gpio_intr_enable(GPIO_SW_2);
    gpio_intr_enable(GPIO_SW_3);
    xTaskCreate(ui_manager_gpio_task, "ui_manager_gpio_task", 2048, NULL, INPUT_TASK_PRIORITY, NULL);

    xTaskCreate(ui_manager_rotary_encoder_task, "ui_manager_rotary_encoder_task", 2048, NULL, INPUT_TASK_PRIORITY, NULL);

    xTaskCreate(ui_manager_display_task, "ui_manager_display_task", UI_DISPLAY_TASK_STACK_SIZE, NULL, DISPLAY_TASK_PRIORITY, NULL);
}