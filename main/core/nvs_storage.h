// Shared NVS flash initialization helper
#ifndef CORE_NVS_STORAGE_H
#define CORE_NVS_STORAGE_H

#include "esp_err.h"

// Initialize the default NVS flash partition (idempotent).
// Logs a warning before erasing if NVS has no free pages or a newer version format.
esp_err_t nvs_storage_init(void);

#endif // CORE_NVS_STORAGE_H
