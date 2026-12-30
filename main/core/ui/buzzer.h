#ifndef CORE_UI_BUZZER_H
#define CORE_UI_BUZZER_H

#include <stdbool.h>

typedef enum {
    BEEP_SHORT   = 0,   // ~120 ms
    BEEP_MEDIUM  = 1,   // ~350 ms
    BEEP_LONG    = 2,   // ~800 ms
    BEEP_DOUBLE  = 3,   // two quick beeps
} beep_type_t;

void buzzer_init(void);
bool buzzer_beep_async(beep_type_t type);

#endif // CORE_UI_BUZZER_H
