// Persistent configuration storage using ESP32 NVS
#ifndef CONFIG_H
#define CONFIG_H

#include <stdbool.h>
#include <stdio.h>

// Configuration value types
typedef enum {
    CONFIG_TYPE_INT32,
    CONFIG_TYPE_STRING,
} config_type_t;

// Configuration variable metadata
typedef struct {
    const char *name;           // Variable name (used as NVS key)
    config_type_t type;         // Data type
    
    // For integer types
    int32_t default_int;        // Default value
    int32_t min_value;          // Minimum allowed value
    int32_t max_value;          // Maximum allowed value
    int32_t step;               // Increment/decrement step
    const char *unit;           // Optional unit string (e.g., "ms", "%", "°C")
    
    // For string types
    const char *default_str;    // Default string value
    size_t max_length;          // Maximum string length
} config_var_t;

/**
 * Initialize the configuration system
 * Must be called before any other config functions
 */
void config_init(void);

/**
 * Register a configuration variable
 * Must be called for each variable before it can be used
 */
void config_register(const config_var_t *var);

/**
 * Register multiple configuration variables at once
 * Accepts an array of config_var_t terminated by a sentinel (all zeros)
 */
void config_register_multiple(const config_var_t *vars);

/**
 * Get an integer configuration value
 * Returns the stored value, or the default if not found
 */
int32_t config_get_int(const char *name);

/**
 * Set an integer configuration value
 * Returns true on success, false on failure
 */
bool config_set_int(const char *name, int32_t value);

/**
 * Get a string configuration value
 * Copies the value into the provided buffer
 * Returns true on success, false on failure
 */
bool config_get_str(const char *name, char *buffer, size_t buffer_size);

/**
 * Set a string configuration value
 * Returns true on success, false on failure
 */
bool config_set_str(const char *name, const char *value);

/**
 * Get the metadata for a configuration variable
 * Returns NULL if variable not found
 */
const config_var_t* config_get_metadata(const char *name);

/**
 * Reset a configuration variable to its default value
 */
void config_reset(const char *name);

/**
 * Reset all configuration variables to their default values
 */
void config_reset_all(void);

#endif // CONFIG_H