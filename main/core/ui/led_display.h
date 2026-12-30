// Simple SH1106 manager for status display
#ifndef LED_DISPLAY_H
#define LED_DISPLAY_H

#include "esp_err.h"
#include "stdint.h"


typedef enum {
    DISPLAY_MODE_STATUS = 0,
    DISPLAY_MODE_MENU,
} display_mode_t;

// Drawing primitives used by the higher-level display manager
void led_display_draw_string_on_line(int line_index, const char *s, int x);
void led_display_draw_char(int x, int y, char c);

// Clear the internal display buffer (does not flush to screen)
void led_display_clear_buffer(void);

// Initialize the SH1106 display using GPIO numbers for SCL and SDA.
// Returns ESP_OK on success.
esp_err_t led_display_init(int scl_gpio, int sda_gpio);

// Update the display with status values or menu (depending on current mode).
void led_display_update();

// Low-level display control remains here (initialization, update, clear)

// Clear the display buffer and send to screen.
esp_err_t led_display_clear(void);

// Deinitialize and free resources.
void led_display_deinit(void);

#endif // LED_DISPLAY_H
