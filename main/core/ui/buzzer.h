#ifndef BUZZER_H
#define BUZZER_H

#include "esp_err.h"
#include "driver/ledc.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"


typedef enum {
    BEEP_SHORT   = 0,   // ~120 ms
    BEEP_MEDIUM  = 1,   // ~350 ms
    BEEP_LONG    = 2,   // ~800 ms
    BEEP_DOUBLE  = 3,   // two quick beeps
} beep_type_t;

void buzzer_init(void);
bool buzzer_beep_async(beep_type_t type);

#endif