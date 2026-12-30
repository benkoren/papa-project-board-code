// Simple servo interface using ESP-IDF LEDC
#ifndef CORE_SERVO_H
#define CORE_SERVO_H

#include "esp_err.h"
#include <stdbool.h>

#define SERVO_DEFAULT_INITIAL_ANGLE 90.0f

// Structure to hold smooth servo movement state
typedef struct {
    float current_angle;
    float target_angle;
    float velocity; // degrees per second
    int gpio_pin;
    bool is_initialized;
    bool remember_position; // true if NVS position memory is enabled for this servo
    // Motion profile parameters (can be customized per servo)
    float max_velocity; // degrees/s
    float acceleration; // degrees/s²
    float deceleration; // degrees/s²
} servo_smooth_state_t;

// Optional per-servo configuration for servo_init_with_config()
typedef struct {
    // Fallback starting angle (0..180 deg) when position memory is off or no angle is saved yet.
    float initial_angle;
    // If true, restore the last saved angle from NVS on init and persist changes after moves settle.
    bool remember_position;
    // Optional custom NVS key (max 15 chars, stored in namespace "servo_pos").
    // If NULL or empty, a unique key is derived from the GPIO pin ("srv_gpio_<pin>").
    const char *nvs_key;
} servo_config_t;

#define SERVO_CONFIG_DEFAULT()                                                                                         \
    {                                                                                                                  \
        .initial_angle = SERVO_DEFAULT_INITIAL_ANGLE,                                                                  \
        .remember_position = false,                                                                                    \
        .nvs_key = NULL,                                                                                               \
    }

// Initialize a servo on the specified GPIO pin with default settings
// (90 deg initial angle, position memory disabled).
// Must be called before using other servo functions for this pin.
void servo_init(int servo_gpio_pin);

// Initialize a servo with explicit configuration, including optional NVS position memory.
// Passing NULL for config behaves identically to servo_init().
// When remember_position is true:
//   - On init, the last saved angle is restored from NVS (falling back to config->initial_angle
//     if nothing is saved yet) and applied immediately so there is no jump to center.
//   - After servo_set_angle() or servo_set_angle_smooth(), the angle is written to NVS only
//     once the servo has stopped moving and remained settled for SERVO_NVS_SETTLE_MS, and only
//     if the angle differs from the last saved value (to protect flash endurance).
void servo_init_with_config(int servo_gpio_pin, const servo_config_t *config);

// Set servo angle quickly without smoothing (immediate jump to target angle).
void servo_set_angle(float angle, int servo_gpio_pin);

// Set servo angle smoothly and asynchronously over time, to reduce wear on the servo.
void servo_set_angle_smooth(float angle, int servo_gpio_pin);

// Copy the current state of a servo by GPIO pin into *out_state (thread-safe).
// Returns true if found, false otherwise.
bool servo_get_state_copy(int gpio_pin, servo_smooth_state_t *out_state);

// Legacy pointer accessor (prefer servo_get_state_copy() for thread-safe reads).
servo_smooth_state_t *servo_get_state(int gpio_pin);

// Set motion profile parameters for a servo.
// max_velocity: Maximum speed in degrees/second (e.g., 180.0 for fast movement)
// acceleration: Acceleration in degrees/second² (e.g., 400.0)
// deceleration: Deceleration in degrees/second² (e.g., 600.0, often higher than accel)
void servo_set_motion_profile(int gpio_pin, float max_velocity, float acceleration, float deceleration);

#endif // CORE_SERVO_H
