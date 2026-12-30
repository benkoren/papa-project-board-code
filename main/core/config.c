#include "core/config.h"
#include "configurator_definitions.h"
#include "core/nvs_storage.h"
#include "esp_log.h"
#include "nvs.h"
#include "nvs_flash.h"
#include "string.h"

static const char *TAG = "config";
static const char *NVS_NAMESPACE = "config";

#define MAX_CONFIG_VARS 32

// Registry of all configuration variables
static const config_var_t *registered_vars[MAX_CONFIG_VARS];
static size_t num_registered_vars = 0;

static nvs_handle_t config_nvs_handle;
static bool nvs_initialized = false;

void config_init(void) {
    // Ensure NVS flash is initialized
    esp_err_t err = nvs_storage_init();
    ESP_ERROR_CHECK(err);

    // Open NVS namespace
    err = nvs_open(NVS_NAMESPACE, NVS_READWRITE, &config_nvs_handle);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Error opening NVS handle: %s", esp_err_to_name(err));
        return;
    }

    nvs_initialized = true;

    config_register_multiple(configurator_definitions);

    ESP_LOGI(TAG, "Configuration system initialized");
}

void config_register(const config_var_t *var) {
    if (!var || !var->name) {
        ESP_LOGE(TAG, "Cannot register NULL variable");
        return;
    }

    if (num_registered_vars >= MAX_CONFIG_VARS) {
        ESP_LOGE(TAG, "Maximum number of config variables reached");
        return;
    }

    // Check if already registered
    for (size_t i = 0; i < num_registered_vars; i++) {
        if (strcmp(registered_vars[i]->name, var->name) == 0) {
            ESP_LOGW(TAG, "Variable '%s' already registered", var->name);
            return;
        }
    }

    registered_vars[num_registered_vars++] = var;
    ESP_LOGD(TAG, "Registered config variable: %s (type=%d, storage=%d)", var->name, var->type, var->storage);
}

void config_register_multiple(const config_var_t *vars) {
    if (!vars) {
        ESP_LOGE(TAG, "Cannot register NULL variable array");
        return;
    }

    // Iterate through array until we hit a sentinel (all zeros)
    for (size_t i = 0; vars[i].name != NULL; i++) {
        config_register(&vars[i]);
    }
}

const config_var_t *config_get_metadata(const char *name) {
    if (!name)
        return NULL;

    for (size_t i = 0; i < num_registered_vars; i++) {
        if (strcmp(registered_vars[i]->name, name) == 0) {
            return registered_vars[i];
        }
    }

    ESP_LOGW(TAG, "Config variable '%s' not found", name);
    return NULL;
}

int32_t config_get_int(const char *name) {
    if (!nvs_initialized) {
        ESP_LOGE(TAG, "Config system not initialized");
        return 0;
    }

    const config_var_t *var = config_get_metadata(name);
    if (!var) {
        ESP_LOGE(TAG, "Variable '%s' not registered", name);
        return 0;
    }

    if (var->type != CONFIG_TYPE_INT32) {
        ESP_LOGE(TAG, "Variable '%s' is not an integer type", name);
        return 0;
    }

    // If mapped to a RAM global variable, read directly
    if (var->storage == CONFIG_STORAGE_GLOBAL_VAR) {
        if (var->global_ptr.global_int == NULL) {
            ESP_LOGW(TAG, "Global int pointer for '%s' is NULL, using default %ld", name, var->default_int);
            return var->default_int;
        }
        return *(var->global_ptr.global_int);
    }

    // Persistent (NVS) path
    int32_t value;
    esp_err_t err = nvs_get_i32(config_nvs_handle, name, &value);

    if (err == ESP_ERR_NVS_NOT_FOUND) {
        // Return default without eagerly writing to flash
        return var->default_int;
    } else if (err != ESP_OK) {
        ESP_LOGE(TAG, "Error reading '%s' from NVS: %s", name, esp_err_to_name(err));
        return var->default_int;
    }

    return value;
}

bool config_set_int(const char *name, int32_t value) {
    if (!nvs_initialized) {
        ESP_LOGE(TAG, "Config system not initialized");
        return false;
    }

    const config_var_t *var = config_get_metadata(name);
    if (!var) {
        ESP_LOGE(TAG, "Variable '%s' not registered", name);
        return false;
    }

    if (var->type != CONFIG_TYPE_INT32) {
        ESP_LOGE(TAG, "Variable '%s' is not an integer type", name);
        return false;
    }

    // Clamp value to valid range
    if (value < var->min_value)
        value = var->min_value;
    if (value > var->max_value)
        value = var->max_value;

    // If mapped to a RAM global variable, update directly without touching NVS
    if (var->storage == CONFIG_STORAGE_GLOBAL_VAR) {
        if (var->global_ptr.global_int == NULL) {
            ESP_LOGE(TAG, "Global int pointer for '%s' is NULL", name);
            return false;
        }
        *(var->global_ptr.global_int) = value;
        ESP_LOGI(TAG, "Updated global '%s' = %ld", name, value);
        return true;
    }

    // Persistent (NVS) path: skip flash write when value is unchanged
    int32_t existing = 0;
    if (nvs_get_i32(config_nvs_handle, name, &existing) == ESP_OK && existing == value) {
        return true;
    }

    esp_err_t err = nvs_set_i32(config_nvs_handle, name, value);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Error writing '%s' to NVS: %s", name, esp_err_to_name(err));
        return false;
    }

    // Commit to flash
    err = nvs_commit(config_nvs_handle);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Error committing NVS: %s", esp_err_to_name(err));
        return false;
    }

    ESP_LOGI(TAG, "Saved '%s' = %ld", name, value);
    return true;
}

bool config_get_str(const char *name, char *buffer, size_t buffer_size) {
    if (!nvs_initialized) {
        ESP_LOGE(TAG, "Config system not initialized");
        return false;
    }

    if (!buffer || buffer_size == 0) {
        ESP_LOGE(TAG, "Invalid buffer");
        return false;
    }

    const config_var_t *var = config_get_metadata(name);
    if (!var) {
        ESP_LOGE(TAG, "Variable '%s' not registered", name);
        return false;
    }

    if (var->type != CONFIG_TYPE_STRING) {
        ESP_LOGE(TAG, "Variable '%s' is not a string type", name);
        return false;
    }

    // RAM global string
    if (var->storage == CONFIG_STORAGE_GLOBAL_VAR) {
        if (var->global_ptr.global_str == NULL) {
            ESP_LOGW(TAG, "Global str pointer for '%s' is NULL", name);
            return false;
        }
        strncpy(buffer, var->global_ptr.global_str, buffer_size - 1);
        buffer[buffer_size - 1] = '\0';
        return true;
    }

    // Persistent (NVS) path
    size_t length = buffer_size;
    esp_err_t err = nvs_get_str(config_nvs_handle, name, buffer, &length);

    if (err == ESP_ERR_NVS_NOT_FOUND) {
        // Return default without eagerly writing to flash
        if (var->default_str) {
            strncpy(buffer, var->default_str, buffer_size - 1);
            buffer[buffer_size - 1] = '\0';
        } else {
            buffer[0] = '\0';
        }
        return true;
    } else if (err != ESP_OK) {
        ESP_LOGE(TAG, "Error reading '%s' from NVS: %s", name, esp_err_to_name(err));
        return false;
    }

    return true;
}

bool config_set_str(const char *name, const char *value) {
    if (!nvs_initialized) {
        ESP_LOGE(TAG, "Config system not initialized");
        return false;
    }
    if (!value) {
        ESP_LOGE(TAG, "Cannot set NULL string for '%s'", name ? name : "NULL");
        return false;
    }

    const config_var_t *var = config_get_metadata(name);
    if (!var) {
        ESP_LOGE(TAG, "Variable '%s' not registered", name);
        return false;
    }

    if (var->type != CONFIG_TYPE_STRING) {
        ESP_LOGE(TAG, "Variable '%s' is not a string type", name);
        return false;
    }

    // RAM global string (caller-owned buffer of at least var->max_length bytes including NUL)
    if (var->storage == CONFIG_STORAGE_GLOBAL_VAR) {
        if (var->global_ptr.global_str == NULL || var->max_length == 0) {
            ESP_LOGE(TAG, "Global str pointer or max_length invalid for '%s'", name);
            return false;
        }
        strncpy(var->global_ptr.global_str, value, var->max_length - 1);
        var->global_ptr.global_str[var->max_length - 1] = '\0';
        ESP_LOGI(TAG, "Updated global str '%s' = %s", name, var->global_ptr.global_str);
        return true;
    }

    // Persistent (NVS) path: enforce max_length (buffer size including NUL) consistently
    char truncated_buf[128];
    const char *to_store = value;
    if (var->max_length > 0) {
        size_t limit = var->max_length;
        if (limit > sizeof(truncated_buf)) {
            limit = sizeof(truncated_buf);
        }
        if (strlen(value) >= limit) {
            ESP_LOGW(TAG, "String too long for '%s', truncating to %u chars", name, (unsigned)(limit - 1));
            strncpy(truncated_buf, value, limit - 1);
            truncated_buf[limit - 1] = '\0';
            to_store = truncated_buf;
        }
    }

    // Skip flash write when value is unchanged
    char existing_buf[128];
    size_t existing_len = sizeof(existing_buf);
    if (nvs_get_str(config_nvs_handle, name, existing_buf, &existing_len) == ESP_OK &&
        strcmp(existing_buf, to_store) == 0) {
        return true;
    }

    esp_err_t err = nvs_set_str(config_nvs_handle, name, to_store);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Error writing '%s' to NVS: %s", name, esp_err_to_name(err));
        return false;
    }

    // Commit to flash
    err = nvs_commit(config_nvs_handle);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Error committing NVS: %s", esp_err_to_name(err));
        return false;
    }

    ESP_LOGI(TAG, "Saved '%s' = %s", name, value);
    return true;
}

void config_reset(const char *name) {
    if (!nvs_initialized) {
        ESP_LOGE(TAG, "Config system not initialized");
        return;
    }

    const config_var_t *var = config_get_metadata(name);
    if (!var) {
        ESP_LOGE(TAG, "Variable '%s' not registered", name);
        return;
    }

    if (var->type == CONFIG_TYPE_INT32) {
        config_set_int(name, var->default_int);
    } else if (var->type == CONFIG_TYPE_STRING) {
        config_set_str(name, var->default_str ? var->default_str : "");
    }

    ESP_LOGI(TAG, "Reset '%s' to default", name);
}

void config_reset_all(void) {
    if (!nvs_initialized) {
        ESP_LOGE(TAG, "Config system not initialized");
        return;
    }

    for (size_t i = 0; i < num_registered_vars; i++) {
        config_reset(registered_vars[i]->name);
    }

    ESP_LOGI(TAG, "Reset all config variables to defaults");
}