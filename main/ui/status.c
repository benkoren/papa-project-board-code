#include "ui/status.h"
#include "core/ui/led_display.h"
#include "esp_log.h"
#include <stdio.h>

void ui_status_render(void) {
    char line[64];
    snprintf(line, sizeof(line), "- Current Status -");
    led_display_draw_string_on_line(0, line, 0);

    snprintf(line, sizeof(line), "Uptime: %u seconds", (unsigned)(esp_log_timestamp() / 1000));
    led_display_draw_string_on_line(1, line, 0);

    led_display_draw_string_on_line(4, "Press for menu", 0);
}
