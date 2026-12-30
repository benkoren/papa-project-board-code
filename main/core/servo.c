#include "driver/ledc.h"
#include "driver/gpio.h"
#include "esp_err.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/semphr.h"
#include "core/nvs_storage.h"
#include "nvs.h"
#include "soc/soc_caps.h"
#include "core/servo.h"
#include <stdio.h>
#include <string.h>

static const char *TAG = "servo";

// Servo angle and pulse parameters
#define SERVO_MIN_ANGLE_DEG      0.0f
#define SERVO_MAX_ANGLE_DEG      180.0f
#define SERVO_SNAP_THRESHOLD_DEG 0.5f
#define SERVO_DECEL_MARGIN_DEG   2.0f
#define SERVO_MIN_PULSE_US       500
#define SERVO_MAX_PULSE_US       2500

// PWM parameters
#define SERVO_PWM_FREQ_HZ 50
#define SERVO_PWM_RES_BITS 13

// Max LEDC channels supported by the active ESP32 target (6 on ESP32-C6)
#define SERVO_MAX_CHANNELS SOC_LEDC_CHANNEL_NUM

// Servo smooth movement parameters
#define SERVO_SMOOTH_TASK_PRIORITY 5
#define SERVO_SMOOTH_STACK_SIZE    4096  // Extra headroom for deferred NVS commits
#define SERVO_SMOOTH_UPDATE_HZ     50    // 50 Hz update rate

// NVS position memory parameters
#define SERVO_NVS_NAMESPACE        "servo_pos"
#define SERVO_NVS_KEY_MAX_LEN      15    // ESP-IDF NVS key limit (excluding NUL)
#define SERVO_NVS_SETTLE_MS        1000  // Wait after motion stops before committing to flash

// Default motion profile parameters
// These correspond to pulse widths moving at reasonable speeds
// 180 degrees ≈ 2000µs range, so 144 deg/s ≈ 1600µs/s
#define SERVO_DEFAULT_MAX_VELOCITY  144.0   // degrees/s (80% of max physical)
#define SERVO_DEFAULT_ACCELERATION  360.0   // degrees/s²
#define SERVO_DEFAULT_DECELERATION  540.0   // degrees/s² (higher for sharper stops)

// Maximum number of servos we can track (bounded by hardware LEDC channels)
#define SERVO_MAX_SERVOS SERVO_MAX_CHANNELS

// Internal per-servo hardware & NVS persistence state (guarded by smooth_state_lock)
typedef struct {
    ledc_channel_t channel;
    bool remember_position;
    char nvs_key[SERVO_NVS_KEY_MAX_LEN + 1];
    int32_t last_saved_angle_tenths;
    bool has_saved_angle;
    bool save_pending;
    TickType_t settled_since_tick;
} servo_memory_state_t;

typedef struct {
    int index;
    char key[SERVO_NVS_KEY_MAX_LEN + 1];
    int32_t angle_tenths;
} servo_pending_nvs_write_t;

static servo_smooth_state_t smooth_states[SERVO_MAX_SERVOS] = {0};
static servo_memory_state_t memory_states[SERVO_MAX_SERVOS] = {0};
static SemaphoreHandle_t smooth_state_lock = NULL;
static TaskHandle_t smooth_task_handle = NULL;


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

// Convert clamped [0..180] angle to integer tenths of a degree for exact NVS storage/comparison
static inline int32_t angle_to_tenths(float angle)
{
    float clamped = constrain(angle, SERVO_MIN_ANGLE_DEG, SERVO_MAX_ANGLE_DEG);
    return (int32_t)(clamped * 10.0f + 0.5f);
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

// Open the dedicated servo NVS namespace, initializing NVS flash first if needed
static esp_err_t servo_nvs_open(nvs_handle_t *out_handle)
{
    esp_err_t err = nvs_storage_init();
    if (err != ESP_OK) {
        return err;
    }
    return nvs_open(SERVO_NVS_NAMESPACE, NVS_READWRITE, out_handle);
}

static bool servo_nvs_load_angle(const char *key, int32_t *out_tenths)
{
    nvs_handle_t handle;
    esp_err_t err = servo_nvs_open(&handle);
    if (err != ESP_OK) {
        ESP_LOGW(TAG, "Failed to open NVS namespace '%s': %s", SERVO_NVS_NAMESPACE, esp_err_to_name(err));
        return false;
    }

    int32_t value = 0;
    err = nvs_get_i32(handle, key, &value);
    nvs_close(handle);

    if (err == ESP_OK && value >= 0 && value <= 1800) {
        *out_tenths = value;
        return true;
    }
    if (err != ESP_ERR_NVS_NOT_FOUND && err != ESP_OK) {
        ESP_LOGW(TAG, "Failed to read NVS key '%s': %s", key, esp_err_to_name(err));
    }
    return false;
}

static bool servo_nvs_save_angle(const char *key, int32_t tenths)
{
    nvs_handle_t handle;
    esp_err_t err = servo_nvs_open(&handle);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Failed to open NVS namespace '%s' for save: %s", SERVO_NVS_NAMESPACE, esp_err_to_name(err));
        return false;
    }

    err = nvs_set_i32(handle, key, tenths);
    if (err == ESP_OK) {
        err = nvs_commit(handle);
    }
    nvs_close(handle);

    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Failed to save NVS key '%s': %s", key, esp_err_to_name(err));
        return false;
    }

    ESP_LOGI(TAG, "Saved servo position '%s' = %.1f deg", key, tenths / 10.0f);
    return true;
}

static bool servo_build_nvs_key(int gpio_pin, const char *custom_key, char *out_key, size_t out_size)
{
    if (custom_key && custom_key[0] != '\0') {
        size_t len = strlen(custom_key);
        if (len > SERVO_NVS_KEY_MAX_LEN) {
            ESP_LOGE(TAG, "Servo NVS key '%s' exceeds %d-char NVS limit", custom_key, SERVO_NVS_KEY_MAX_LEN);
            return false;
        }
        strncpy(out_key, custom_key, out_size - 1);
        out_key[out_size - 1] = '\0';
        return true;
    }
    int written = snprintf(out_key, out_size, "srv_gpio_%d", gpio_pin);
    return written > 0 && (size_t)written < out_size;
}

// Check whether another initialized servo already uses this NVS key (caller holds smooth_state_lock)
static bool servo_nvs_key_in_use(const char *key)
{
    for (int i = 0; i < SERVO_MAX_SERVOS; i++) {
        if (smooth_states[i].is_initialized &&
            memory_states[i].remember_position &&
            strcmp(memory_states[i].nvs_key, key) == 0) {
            return true;
        }
    }
    return false;
}

// Low-level LEDC PWM update without touching smooth state or NVS persistence
static void servo_apply_pwm(float angle, ledc_channel_t ch)
{
    angle = constrain(angle, SERVO_MIN_ANGLE_DEG, SERVO_MAX_ANGLE_DEG);

    // Map angle -> pulse width
    const float fraction = angle / SERVO_MAX_ANGLE_DEG;
    const int pulse_us = (int)((1.0f - fraction) * SERVO_MIN_PULSE_US + fraction * SERVO_MAX_PULSE_US);

    const int period_us = 1000000 / SERVO_PWM_FREQ_HZ; // e.g., 20000us
    const int max_duty = (1 << SERVO_PWM_RES_BITS) - 1;

    // duty proportional to pulse width over period
    uint32_t duty = (uint32_t)((uint64_t)pulse_us * max_duty / period_us);

    // Apply duty
    ledc_set_duty(LEDC_LOW_SPEED_MODE, ch, duty);
    ledc_update_duty(LEDC_LOW_SPEED_MODE, ch);
}

bool servo_get_state_copy(int gpio_pin, servo_smooth_state_t *out_state)
{
    if (!smooth_state_lock || !out_state) return false;

    bool found = false;
    xSemaphoreTake(smooth_state_lock, portMAX_DELAY);

    int index = find_servo_index(gpio_pin);
    if (index >= 0) {
        *out_state = smooth_states[index];
        found = true;
    }

    xSemaphoreGive(smooth_state_lock);
    return found;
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
    if (!smooth_state_lock) {
        ESP_LOGE(TAG, "Servo not initialized for GPIO %d", servo_gpio_pin);
        return;
    }

    angle = constrain(angle, SERVO_MIN_ANGLE_DEG, SERVO_MAX_ANGLE_DEG);

    xSemaphoreTake(smooth_state_lock, portMAX_DELAY);
    int index = find_servo_index(servo_gpio_pin);
    if (index >= 0) {
        servo_apply_pwm(angle, memory_states[index].channel);
        smooth_states[index].current_angle = angle;
        smooth_states[index].target_angle = angle;
        smooth_states[index].velocity = 0.0f;
        if (memory_states[index].remember_position) {
            memory_states[index].save_pending = true;
            memory_states[index].settled_since_tick = xTaskGetTickCount();
        }
    } else {
        ESP_LOGE(TAG, "Servo not found for GPIO %d", servo_gpio_pin);
    }
    xSemaphoreGive(smooth_state_lock);
}

static void servo_smooth_task(void *arg)
{
    ESP_LOGI(TAG, "Smooth servo task started");
    
    const float dt = 1.0f / SERVO_SMOOTH_UPDATE_HZ;  // Time step in seconds
    const TickType_t delay_ticks = pdMS_TO_TICKS(1000 / SERVO_SMOOTH_UPDATE_HZ);
    const TickType_t settle_ticks = pdMS_TO_TICKS(SERVO_NVS_SETTLE_MS);
    
    while (1) {
        servo_pending_nvs_write_t pending_writes[SERVO_MAX_SERVOS];
        int pending_count = 0;
        TickType_t now = xTaskGetTickCount();
        
        xSemaphoreTake(smooth_state_lock, portMAX_DELAY);
        
        for (int i = 0; i < SERVO_MAX_SERVOS; i++) {
            if (!smooth_states[i].is_initialized) continue;
            
            servo_smooth_state_t *state = &smooth_states[i];
            servo_memory_state_t *mem = &memory_states[i];
            
            float error = state->target_angle - state->current_angle;
            
            // If we're very close to target, snap to it and stop
            if (fabs_inline(error) < SERVO_SNAP_THRESHOLD_DEG) {
                if (state->current_angle != state->target_angle) {
                    state->current_angle = state->target_angle;
                    servo_apply_pwm(state->current_angle, mem->channel);
                }
                state->velocity = 0.0f;

                // Deferred NVS save: wait until settled for SERVO_NVS_SETTLE_MS and only write if changed
                if (mem->remember_position && mem->save_pending) {
                    if (mem->settled_since_tick == 0) {
                        mem->settled_since_tick = now;
                    } else if ((now - mem->settled_since_tick) >= settle_ticks) {
                        int32_t new_tenths = angle_to_tenths(state->current_angle);
                        mem->save_pending = false;
                        if (!mem->has_saved_angle || new_tenths != mem->last_saved_angle_tenths) {
                            pending_writes[pending_count].index = i;
                            strncpy(pending_writes[pending_count].key, mem->nvs_key, SERVO_NVS_KEY_MAX_LEN);
                            pending_writes[pending_count].key[SERVO_NVS_KEY_MAX_LEN] = '\0';
                            pending_writes[pending_count].angle_tenths = new_tenths;
                            pending_count++;
                        }
                    }
                }
                continue;
            }
            
            // Servo is actively moving: reset settle timer
            mem->settled_since_tick = 0;
            
            // Calculate stopping distance: d = v² / (2a)
            float stopping_distance = (state->velocity * state->velocity) / (2.0f * state->deceleration);
            
            // Add a small margin to ensure smooth deceleration
            const float margin = SERVO_DECEL_MARGIN_DEG;
            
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
            state->current_angle = constrain(state->current_angle, SERVO_MIN_ANGLE_DEG, SERVO_MAX_ANGLE_DEG);
            
            // Set the angle (we still hold the lock, which is okay for quick PWM update)
            servo_apply_pwm(state->current_angle, mem->channel);
        }
        
        xSemaphoreGive(smooth_state_lock);

        // Commit any settled position updates to NVS outside the mutex
        for (int w = 0; w < pending_count; w++) {
            if (servo_nvs_save_angle(pending_writes[w].key, pending_writes[w].angle_tenths)) {
                xSemaphoreTake(smooth_state_lock, portMAX_DELAY);
                int idx = pending_writes[w].index;
                if (smooth_states[idx].is_initialized) {
                    memory_states[idx].last_saved_angle_tenths = pending_writes[w].angle_tenths;
                    memory_states[idx].has_saved_angle = true;
                }
                xSemaphoreGive(smooth_state_lock);
            }
        }
        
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
    angle = constrain(angle, SERVO_MIN_ANGLE_DEG, SERVO_MAX_ANGLE_DEG);
    
    xSemaphoreTake(smooth_state_lock, portMAX_DELAY);
    
    int index = find_servo_index(servo_gpio_pin);
    if (index >= 0) {
        smooth_states[index].target_angle = angle;
        if (memory_states[index].remember_position) {
            memory_states[index].save_pending = true;
            memory_states[index].settled_since_tick = 0;
        }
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

void servo_init_with_config(int servo_gpio_pin, const servo_config_t *config)
{
    servo_config_t cfg = SERVO_CONFIG_DEFAULT();
    if (config) {
        cfg = *config;
    }

    float initial_angle = constrain(cfg.initial_angle, SERVO_MIN_ANGLE_DEG, SERVO_MAX_ANGLE_DEG);
    servo_memory_state_t mem_init = {0};
    mem_init.remember_position = cfg.remember_position;

    if (cfg.remember_position) {
        if (!servo_build_nvs_key(servo_gpio_pin, cfg.nvs_key, mem_init.nvs_key, sizeof(mem_init.nvs_key))) {
            ESP_LOGE(TAG, "Aborting servo init for GPIO %d due to invalid NVS key", servo_gpio_pin);
            return;
        }
        int32_t saved_tenths = 0;
        if (servo_nvs_load_angle(mem_init.nvs_key, &saved_tenths)) {
            initial_angle = saved_tenths / 10.0f;
            mem_init.last_saved_angle_tenths = saved_tenths;
            mem_init.has_saved_angle = true;
            ESP_LOGI(TAG, "Restored GPIO %d position from NVS '%s': %.1f deg",
                     servo_gpio_pin, mem_init.nvs_key, initial_angle);
        } else {
            ESP_LOGI(TAG, "No saved position in NVS '%s' for GPIO %d; using initial %.1f deg",
                     mem_init.nvs_key, servo_gpio_pin, initial_angle);
        }
    }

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
    
    // Reject duplicate NVS keys across initialized servos
    if (cfg.remember_position && servo_nvs_key_in_use(mem_init.nvs_key)) {
        ESP_LOGE(TAG, "Servo NVS key '%s' is already in use by another servo", mem_init.nvs_key);
        xSemaphoreGive(smooth_state_lock);
        return;
    }

    // Find a free slot (slot index maps 1:1 to a free hardware LEDC channel)
    index = find_free_slot();
    if (index < 0) {
        ESP_LOGE(TAG, "No free LEDC channels available for GPIO %d (max %d)", servo_gpio_pin, SERVO_MAX_SERVOS);
        xSemaphoreGive(smooth_state_lock);
        return;
    }

    ledc_channel_t ch = (ledc_channel_t)index;
    mem_init.channel = ch;

    // Configure timer (idempotent if same config used)
    ledc_timer_config_t timer_conf = {
        .speed_mode = LEDC_LOW_SPEED_MODE,
        .timer_num = LEDC_TIMER_0,
        .duty_resolution = SERVO_PWM_RES_BITS,
        .freq_hz = SERVO_PWM_FREQ_HZ,
        .clk_cfg = LEDC_AUTO_CLK,
    };
    esp_err_t err = ledc_timer_config(&timer_conf);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "ledc_timer_config failed for GPIO %d: %s", servo_gpio_pin, esp_err_to_name(err));
        xSemaphoreGive(smooth_state_lock);
        return;
    }

    // Configure channel for this GPIO
    ledc_channel_config_t ch_conf = {
        .gpio_num = servo_gpio_pin,
        .speed_mode = LEDC_LOW_SPEED_MODE,
        .channel = ch,
        .intr_type = LEDC_INTR_DISABLE,
        .timer_sel = LEDC_TIMER_0,
        .duty = 0,
        .hpoint = 0,
    };
    err = ledc_channel_config(&ch_conf);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "ledc_channel_config failed for GPIO %d (ch %d): %s", servo_gpio_pin, ch, esp_err_to_name(err));
        xSemaphoreGive(smooth_state_lock);
        return;
    }

    // Initialize the servo state now that LEDC setup succeeded
    smooth_states[index] = (servo_smooth_state_t){
        .current_angle = initial_angle,
        .target_angle = initial_angle,
        .velocity = 0.0f,
        .gpio_pin = servo_gpio_pin,
        .is_initialized = true,
        .remember_position = cfg.remember_position,
        .max_velocity = SERVO_DEFAULT_MAX_VELOCITY,
        .acceleration = SERVO_DEFAULT_ACCELERATION,
        .deceleration = SERVO_DEFAULT_DECELERATION,
    };
    memory_states[index] = mem_init;

    servo_apply_pwm(initial_angle, ch);

    xSemaphoreGive(smooth_state_lock);

    // Create the smooth task only once (it will handle all servos)
    if (!smooth_task_handle) {
        BaseType_t ret = xTaskCreatePinnedToCore(
            servo_smooth_task,
            "servo_smooth_task",
            SERVO_SMOOTH_STACK_SIZE,
            NULL,
            SERVO_SMOOTH_TASK_PRIORITY,
            &smooth_task_handle,
            0  // Core 0
        );
        if (ret != pdPASS) {
            ESP_LOGE(TAG, "Failed to create servo_smooth_task");
        }
    }
    
    ESP_LOGI(TAG, "Servo initialized on GPIO %d (angle=%.1f, memory=%s)",
             servo_gpio_pin, initial_angle, cfg.remember_position ? "on" : "off");
}

void servo_init(int servo_gpio_pin)
{
    servo_init_with_config(servo_gpio_pin, NULL);
}
