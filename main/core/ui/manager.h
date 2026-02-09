// High-level display & menu manager
#ifndef UI_MANAGER_H
#define UI_MANAGER_H

#include "driver/gpio.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "stdint.h"


typedef struct {
    int32_t *value_ptr;      // Pointer to the integer to configure
    int32_t min_value;       // Minimum allowed value
    int32_t max_value;       // Maximum allowed value
    int32_t step;            // Increment/decrement step size
    const char *unit;        // Optional unit string (e.g., "ms", "%", "°C")
} configurator_t;

// Menu item handler function type
typedef void (*menu_item_handler_t)(void);

// Menu item configuration structure
typedef struct menu_item_config {
    const char *label;
    menu_item_handler_t handler;
    struct menu_item_config *submenu;
    const char *configurator;
} menu_item_config_t;


void ui_manager_init(void);

void ui_manager_menu_enter(void);
void ui_manager_menu_exit(void);

void ui_manager_configurator_enter(const char *var_name);
void ui_manager_configurator_exit(void);

void ui_manager_rotary_encoder_press(void);
void ui_manager_rotary_encoder_rotate(int diff);


#endif // UI_MANAGER_H
