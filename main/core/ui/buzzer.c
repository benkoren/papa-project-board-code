
#include "core/ui/buzzer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/queue.h"
#include "driver/gpio.h"
#include "esp_log.h"
#include "gpio_config.h"
#include <stdio.h>


#define QUEUE_LENGTH        8
#define BUZZER_TASK_STACK   2048
#define BUZZER_TASK_PRIO    8

#define BEEP_SHORT_MS       120
#define BEEP_MEDIUM_MS      350
#define BEEP_LONG_MS        800
#define BEEP_DOUBLE_ON_MS   80
#define BEEP_DOUBLE_GAP_MS  70
#define BEEP_INTER_GAP_MS   150

static const char *TAG = "buzzer";


typedef struct {
    beep_type_t type;
} beep_request_t;

static QueueHandle_t beep_queue = NULL;

static void buzzer_on(void)
{
    gpio_set_level(GPIO_BUZZER, 1);   // transistor ON → buzzer sounds
}

static void buzzer_off(void)
{
    gpio_set_level(GPIO_BUZZER, 0);   // transistor OFF → silent
}

// Blocking beeps — do not call directly from time-sensitive code
static void play_beep(beep_type_t type)
{
    switch (type) {
        case BEEP_SHORT:
            buzzer_on();
            vTaskDelay(pdMS_TO_TICKS(BEEP_SHORT_MS));
            buzzer_off();
            break;

        case BEEP_MEDIUM:
            buzzer_on();
            vTaskDelay(pdMS_TO_TICKS(BEEP_MEDIUM_MS));
            buzzer_off();
            break;

        case BEEP_LONG:
            buzzer_on();
            vTaskDelay(pdMS_TO_TICKS(BEEP_LONG_MS));
            buzzer_off();
            break;

        case BEEP_DOUBLE:
            buzzer_on();   vTaskDelay(pdMS_TO_TICKS(BEEP_DOUBLE_ON_MS));
            buzzer_off();  vTaskDelay(pdMS_TO_TICKS(BEEP_DOUBLE_GAP_MS));
            buzzer_on();   vTaskDelay(pdMS_TO_TICKS(BEEP_DOUBLE_ON_MS));
            buzzer_off();
            break;

        default:
            buzzer_off();
            break;
    }
}

// Buzzer consumer task — waits for requests, plays sequentially
static void buzzer_task(void *arg)
{
    beep_request_t req;

    buzzer_off();  // safe start

    for (;;) {
        // Blocks efficiently when queue is empty
        if (xQueueReceive(beep_queue, &req, portMAX_DELAY) == pdPASS) {
            ESP_LOGD(TAG, "Playing beep type %d", req.type);
            play_beep(req.type);

            // Optional inter-beep silence/gap
            vTaskDelay(pdMS_TO_TICKS(BEEP_INTER_GAP_MS));
        }
    }
}

// Non-blocking API — call from anywhere (tasks, timers, ISRs with FromISR variant)
bool buzzer_beep_async(beep_type_t type)
{
    beep_request_t req = { .type = type };

    // Non-blocking send (timeout = 0)
    if (xQueueSend(beep_queue, &req, 0) == pdPASS) {
        return true;
    }

    ESP_LOGW(TAG, "Beep request dropped — queue full (type %d)", type);
    return false;
}

void buzzer_init(void)
{
    gpio_config_t io_conf = {
        .pin_bit_mask = (1ULL << GPIO_BUZZER),
        .mode = GPIO_MODE_OUTPUT,
        .pull_up_en = GPIO_PULLUP_DISABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE,
    };
    gpio_config(&io_conf);
    buzzer_off();

    beep_queue = xQueueCreate(QUEUE_LENGTH, sizeof(beep_request_t));
    if (beep_queue == NULL) {
        ESP_LOGE(TAG, "Failed to create beep queue");
        return;
    }

    BaseType_t ret = xTaskCreate(
        buzzer_task,
        "buzzer_task",
        BUZZER_TASK_STACK,
        NULL,
        BUZZER_TASK_PRIO,
        NULL
    );

    if (ret != pdPASS) {
        ESP_LOGE(TAG, "Failed to create buzzer task");
        return;
    }

    ESP_LOGI(TAG, "Buzzer system ready (GPIO%d, queue length %d)", GPIO_BUZZER, QUEUE_LENGTH);
}
