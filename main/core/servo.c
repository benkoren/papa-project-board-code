#include "servo.h"

#include <stdio.h>
#include "driver/ledc.h"
#include "driver/gpio.h"
#include "esp_err.h"
#include "esp_log.h"

static const char *TAG = "servo";

// Servo pulse parameters (microseconds)
#define SERVO_MIN_PULSE_US 500
#define SERVO_MAX_PULSE_US 2500

// PWM parameters
#define SERVO_PWM_FREQ_HZ 50
#define SERVO_PWM_RES_BITS 13

// Max LEDC channels to map pins onto (ESP32 commonly has 8)
#define SERVO_MAX_CHANNELS 8

// Map a GPIO pin deterministically to a LEDC channel
static inline ledc_channel_t channel_for_pin(int pin)
{
    return (ledc_channel_t)(pin % SERVO_MAX_CHANNELS);
}

esp_err_t servo_set_angle(float angle, int servo_gpio_pin)
{
    if (angle < 0.0f || angle > 180.0f) {
        ESP_LOGW(TAG, "angle out of range: %f", angle);
        return ESP_ERR_INVALID_ARG;
    }
    if (servo_gpio_pin < 0 || servo_gpio_pin > 39) {
        ESP_LOGW(TAG, "invalid GPIO: %d", servo_gpio_pin);
        return ESP_ERR_INVALID_ARG;
    }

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
        ESP_LOGE(TAG, "ledc_timer_config failed: %d", err);
        return err;
    }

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
    err = ledc_channel_config(&ch_conf);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "ledc_channel_config failed: %d", err);
        return err;
    }

    // Map angle -> pulse width
    const float fraction = angle / 180.0f;
    const int pulse_us = (int)((1.0f - fraction) * SERVO_MIN_PULSE_US + fraction * SERVO_MAX_PULSE_US);

    const int period_us = 1000000 / SERVO_PWM_FREQ_HZ; // e.g., 20000us
    const int max_duty = (1 << SERVO_PWM_RES_BITS) - 1;

    // duty proportional to pulse width over period
    uint32_t duty = (uint32_t)((uint64_t)pulse_us * max_duty / period_us);

    // Apply duty
    err = ledc_set_duty(LEDC_LOW_SPEED_MODE, ch, duty);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "ledc_set_duty failed: %d", err);
        return err;
    }
    err = ledc_update_duty(LEDC_LOW_SPEED_MODE, ch);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "ledc_update_duty failed: %d", err);
        return err;
    }

    ESP_LOGI(TAG, "Set GPIO %d -> angle %.1f deg (pulse %d us, duty %u)", servo_gpio_pin, angle, pulse_us, duty);
    return ESP_OK;
}
