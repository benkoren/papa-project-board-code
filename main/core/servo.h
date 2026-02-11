// Simple servo interface using ESP-IDF LEDC
#ifndef CORE_SERVO_H
#define CORE_SERVO_H

#include "esp_err.h"
#include <stdbool.h>

// Structure to hold smooth servo movement state
typedef struct {
    float current_angle;
    float target_angle;
    float velocity;          // degrees per second
    int gpio_pin;
    bool is_initialized;
    // Motion profile parameters (can be customized per servo)
    float max_velocity;      // degrees/s
    float acceleration;      // degrees/s²
    float deceleration;      // degrees/s²
} servo_smooth_state_t;

// Initialize a servo on the specified GPIO pin.
// Must be called before using other servo functions for this pin.
void servo_init(int servo_gpio_pin);

// Set servo angle quickly without smoothing (immediate jump to target angle).
void servo_set_angle(float angle, int servo_gpio_pin);

// Set servo angle smoothly and asynchronously over time, to reduce wear on the servo.
void servo_set_angle_smooth(float angle, int servo_gpio_pin);

// Get the current state of a servo by GPIO pin.
// Returns pointer to state structure or NULL if servo not found.
// The returned pointer is valid only while the servo remains initialized.
servo_smooth_state_t* servo_get_state(int gpio_pin);

// Set motion profile parameters for a servo.
// max_velocity: Maximum speed in degrees/second (e.g., 180.0 for fast movement)
// acceleration: Acceleration in degrees/second² (e.g., 400.0)
// deceleration: Deceleration in degrees/second² (e.g., 600.0, often higher than accel)
void servo_set_motion_profile(int gpio_pin, float max_velocity, float acceleration, float deceleration);

#endif // CORE_SERVO_H