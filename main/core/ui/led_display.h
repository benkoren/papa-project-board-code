// Simple SH1106 manager for status display
#ifndef CORE_UI_LED_DISPLAY_H
#define CORE_UI_LED_DISPLAY_H

#include "esp_err.h"
#include <stdint.h>

#define LED_DISPLAY_LINE_HEIGHT 10

// Drawing primitives used by the higher-level display manager
void led_display_draw_string_on_line(int line_index, const char *s, int x);
void led_display_draw_char(int x, int y, char c);

// Clear the internal display buffer (does not flush to screen)
void led_display_clear_buffer(void);

// Initialize the SH1106 display using GPIO numbers for SCL and SDA.
// Returns ESP_OK on success.
esp_err_t led_display_init(int scl_gpio, int sda_gpio);

// Flush the internal display buffer to the OLED panel.
void led_display_update(void);

// Clear the display buffer and send to screen.
esp_err_t led_display_clear(void);

// Deinitialize and free resources.
void led_display_deinit(void);

#endif // CORE_UI_LED_DISPLAY_H
