#include "driver/ledc.h"
#include "driver/gpio.h"
#include "esp_err.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/semphr.h"
#include "servo.h"
#include <stdio.h>

static const char *TAG = "servo";

// Servo pulse parameters (microseconds)
#define SERVO_MIN_PULSE_US 500
#define SERVO_MAX_PULSE_US 2500

// PWM parameters
#define SERVO_PWM_FREQ_HZ 50
#define SERVO_PWM_RES_BITS 13

// Max LEDC channels to map pins onto (ESP32 commonly has 8)
#define SERVO_MAX_CHANNELS 8

// Servo smooth movement parameters
#define SERVO_SMOOTH_TASK_PRIORITY 5
#define SERVO_SMOOTH_STACK_SIZE    2048
#define SERVO_SMOOTH_UPDATE_HZ     50  // 50 Hz update rate

// Default motion profile parameters
// These correspond to pulse widths moving at reasonable speeds
// 180 degrees ≈ 2000µs range, so 144 deg/s ≈ 1600µs/s
#define SERVO_DEFAULT_MAX_VELOCITY  144.0   // degrees/s (80% of max physical)
#define SERVO_DEFAULT_ACCELERATION  360.0   // degrees/s²
#define SERVO_DEFAULT_DECELERATION  540.0   // degrees/s² (higher for sharper stops)

// Maximum number of servos we can track
#define SERVO_MAX_SERVOS 8

static servo_smooth_state_t smooth_states[SERVO_MAX_SERVOS] = {0};
static SemaphoreHandle_t smooth_state_lock = NULL;
static TaskHandle_t smooth_task_handle = NULL;

// Map a GPIO pin deterministically to a LEDC channel
static inline ledc_channel_t channel_for_pin(int pin)
{
    return (ledc_channel_t)(pin % SERVO_MAX_CHANNELS);
}

// Constrain a value between min and max
static inline float constrain(float value, float min, float max)
{
    if (value < min) return min;
    if (value > max) return max;
    return value;
}

// Absolute value for float
static inline float fabs_inline(float x)
{
    return x < 0 ? -x : x;
}

// Find the index of a servo state by GPIO pin (-1 if not found)
static int find_servo_index(int gpio_pin)
{
    for (int i = 0; i < SERVO_MAX_SERVOS; i++) {
        if (smooth_states[i].is_initialized && smooth_states[i].gpio_pin == gpio_pin) {
            return i;
        }
    }
    return -1;
}

// Find a free slot for a new servo (-1 if no slots available)
static int find_free_slot(void)
{
    for (int i = 0; i < SERVO_MAX_SERVOS; i++) {
        if (!smooth_states[i].is_initialized) {
            return i;
        }
    }
    return -1;
}

// Get servo state for a given GPIO pin (NULL if not found)
servo_smooth_state_t* servo_get_state(int gpio_pin)
{
    if (!smooth_state_lock) return NULL;
    
    servo_smooth_state_t* result = NULL;
    xSemaphoreTake(smooth_state_lock, portMAX_DELAY);
    
    int index = find_servo_index(gpio_pin);
    if (index >= 0) {
        result = &smooth_states[index];
    }
    
    xSemaphoreGive(smooth_state_lock);
    return result;
}

void servo_set_angle(float angle, int servo_gpio_pin)
{
    // Map angle -> pulse width
    const float fraction = angle / 180.0f;
    const int pulse_us = (int)((1.0f - fraction) * SERVO_MIN_PULSE_US + fraction * SERVO_MAX_PULSE_US);

    const int period_us = 1000000 / SERVO_PWM_FREQ_HZ; // e.g., 20000us
    const int max_duty = (1 << SERVO_PWM_RES_BITS) - 1;

    ledc_channel_t ch = channel_for_pin(servo_gpio_pin);

    // duty proportional to pulse width over period
    uint32_t duty = (uint32_t)((uint64_t)pulse_us * max_duty / period_us);

    // Apply duty
    ledc_set_duty(LEDC_LOW_SPEED_MODE, ch, duty);
    ledc_update_duty(LEDC_LOW_SPEED_MODE, ch);

    //ESP_LOGI(TAG, "Set GPIO %d -> angle %.1f deg (pulse %d us, duty %u)", servo_gpio_pin, angle, pulse_us, duty);
}

static void servo_smooth_task(void *arg)
{
    ESP_LOGI(TAG, "Smooth servo task started");
    
    const float dt = 1.0f / SERVO_SMOOTH_UPDATE_HZ;  // Time step in seconds
    const TickType_t delay_ticks = pdMS_TO_TICKS(1000 / SERVO_SMOOTH_UPDATE_HZ);
    
    while (1) {
        bool any_moving = false;
        
        xSemaphoreTake(smooth_state_lock, portMAX_DELAY);
        
        for (int i = 0; i < SERVO_MAX_SERVOS; i++) {
            if (!smooth_states[i].is_initialized) continue;
            
            servo_smooth_state_t *state = &smooth_states[i];
            
            float error = state->target_angle - state->current_angle;
            
            // If we're very close to target, snap to it and stop
            if (fabs_inline(error) < 0.5f) {
                state->current_angle = state->target_angle;
                state->velocity = 0.0f;
                continue;
            }
            
            any_moving = true;
            
            // Calculate stopping distance: d = v² / (2a)
            float stopping_distance = (state->velocity * state->velocity) / (2.0f * state->deceleration);
            
            // Add a small margin to ensure smooth deceleration
            const float margin = 2.0f;  // degrees
            
            if (fabs_inline(error) > stopping_distance + margin) {
                // Accelerate toward target
                float accel_direction = (error > 0) ? 1.0f : -1.0f;
                state->velocity += accel_direction * state->acceleration * dt;
                state->velocity = constrain(state->velocity, -state->max_velocity, state->max_velocity);
            } else {
                // Decelerate to stop at target
                float decel_direction = (state->velocity > 0) ? -1.0f : 1.0f;
                state->velocity += decel_direction * state->deceleration * dt;
                
                // Prevent overshooting by limiting velocity
                if (error > 0 && state->velocity < 0) {
                    state->velocity = 0;
                } else if (error < 0 && state->velocity > 0) {
                    state->velocity = 0;
                }
            }
            
            // Update position
            state->current_angle += state->velocity * dt;
            
            // Clamp to valid servo range
            state->current_angle = constrain(state->current_angle, 0.0f, 180.0f);
            
            //ESP_LOGI(TAG, "GPIO %d: pos=%.1f, vel=%.1f, target=%.1f, err=%.1f", 
            //         state->gpio_pin, state->current_angle, state->velocity, 
            //         state->target_angle, error);
            
            // Set the angle (we still hold the lock, which is okay for quick PWM update)
            servo_set_angle(state->current_angle, state->gpio_pin);
        }
        
        xSemaphoreGive(smooth_state_lock);
        
        // Always run at fixed update rate
        vTaskDelay(delay_ticks);
    }
}

void servo_set_angle_smooth(float angle, int servo_gpio_pin)
{
    ESP_LOGI(TAG, "Moving Servo GPIO_%d to angle: %.1f", servo_gpio_pin, angle);

    if (!smooth_state_lock) {
        ESP_LOGE(TAG, "Servo not initialized for GPIO %d", servo_gpio_pin);
        return;
    }
    
    // Clamp angle to valid range
    angle = constrain(angle, 0.0f, 180.0f);
    
    xSemaphoreTake(smooth_state_lock, portMAX_DELAY);
    
    int index = find_servo_index(servo_gpio_pin);
    if (index >= 0) {
        smooth_states[index].target_angle = angle;
    } else {
        ESP_LOGE(TAG, "Servo not found for GPIO %d", servo_gpio_pin);
    }
    
    xSemaphoreGive(smooth_state_lock);
}

void servo_set_motion_profile(int gpio_pin, float max_velocity, float acceleration, float deceleration)
{
    if (!smooth_state_lock) {
        ESP_LOGE(TAG, "Servo not initialized for GPIO %d", gpio_pin);
        return;
    }
    
    xSemaphoreTake(smooth_state_lock, portMAX_DELAY);
    
    int index = find_servo_index(gpio_pin);
    if (index >= 0) {
        smooth_states[index].max_velocity = max_velocity;
        smooth_states[index].acceleration = acceleration;
        smooth_states[index].deceleration = deceleration;
        ESP_LOGI(TAG, "Motion profile updated for GPIO %d: max_vel=%.1f, accel=%.1f, decel=%.1f",
                 gpio_pin, max_velocity, acceleration, deceleration);
    } else {
        ESP_LOGE(TAG, "Servo not found for GPIO %d", gpio_pin);
    }
    
    xSemaphoreGive(smooth_state_lock);
}

void servo_init(int servo_gpio_pin)
{
    // Create mutex if not already created
    if (!smooth_state_lock) {
        smooth_state_lock = xSemaphoreCreateMutex();
    }
    
    xSemaphoreTake(smooth_state_lock, portMAX_DELAY);
    
    // Check if this GPIO is already initialized
    int index = find_servo_index(servo_gpio_pin);
    if (index >= 0) {
        ESP_LOGW(TAG, "Servo already initialized for GPIO %d", servo_gpio_pin);
        xSemaphoreGive(smooth_state_lock);
        return;
    }
    
    // Find a free slot
    index = find_free_slot();
    if (index < 0) {
        ESP_LOGE(TAG, "No free slots available for GPIO %d", servo_gpio_pin);
        xSemaphoreGive(smooth_state_lock);
        return;
    }
    
    // Initialize the servo state
    int initial_angle = 90;
    smooth_states[index] = (servo_smooth_state_t){
        .current_angle = initial_angle,
        .target_angle = initial_angle,
        .velocity = 0.0f,
        .gpio_pin = servo_gpio_pin,
        .is_initialized = true,
        .max_velocity = SERVO_DEFAULT_MAX_VELOCITY,
        .acceleration = SERVO_DEFAULT_ACCELERATION,
        .deceleration = SERVO_DEFAULT_DECELERATION,
    };
    
    xSemaphoreGive(smooth_state_lock);
    
    // Configure timer (idempotent if same config used)
    ledc_timer_config_t timer_conf = {
        .speed_mode = LEDC_LOW_SPEED_MODE,
        .timer_num = LEDC_TIMER_0,
        .duty_resolution = SERVO_PWM_RES_BITS,
        .freq_hz = SERVO_PWM_FREQ_HZ,
        .clk_cfg = LEDC_AUTO_CLK,
    };
    ledc_timer_config(&timer_conf);

    // Configure channel for this GPIO
    ledc_channel_t ch = channel_for_pin(servo_gpio_pin);
    ledc_channel_config_t ch_conf = {
        .gpio_num = servo_gpio_pin,
        .speed_mode = LEDC_LOW_SPEED_MODE,
        .channel = ch,
        .intr_type = LEDC_INTR_DISABLE,
        .timer_sel = LEDC_TIMER_0,
        .duty = 0,
        .hpoint = 0,
    };
    
    ledc_channel_config(&ch_conf);

    // Create the smooth task only once (it will handle all servos)
    if (!smooth_task_handle) {
        xTaskCreatePinnedToCore(
            servo_smooth_task,
            "servo_smooth_task",
            SERVO_SMOOTH_STACK_SIZE,
            NULL,
            SERVO_SMOOTH_TASK_PRIORITY,
            &smooth_task_handle,
            0  // Core 0
        );
    }

    servo_set_angle(initial_angle, servo_gpio_pin);
    
    ESP_LOGI(TAG, "Servo initialized on GPIO %d", servo_gpio_pin);
}