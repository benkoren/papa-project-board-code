// Simple servo interface using ESP-IDF LEDC
#ifndef MAIN_SERVO_H
#define MAIN_SERVO_H

#include "esp_err.h"

// Set servo angle (degrees). Valid range: 0..180.
// servo_gpio_pin: GPIO number connected to servo signal line.
// Returns ESP_OK on success or an esp_err_t on failure.
esp_err_t servo_set_angle(float angle, int servo_gpio_pin);

#endif // MAIN_SERVO_H
