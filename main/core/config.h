// Persistent configuration storage using ESP32 NVS
#ifndef CONFIG_H
#define CONFIG_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

// Configuration value types
typedef enum {
    CONFIG_TYPE_INT32,
    CONFIG_TYPE_STRING,
} config_type_t;

// Configuration storage backend: persistent NVS (default) or RAM global variable
typedef enum {
    CONFIG_STORAGE_PERSISTENT = 0,
    CONFIG_STORAGE_GLOBAL_VAR,
} config_storage_t;

typedef enum {
    CONFIG_UNIT_HOURS,
    CONFIG_UNIT_MINUTES,
    CONFIG_UNIT_PERCENT,
    CONFIG_UNIT_DEGREES,
    CONFIG_UNIT_TEMPERATURE_F,
    CONFIG_UNIT_COUNT
} config_unit_t;

// Display format for CONFIG_UNIT_HOURS entries in the configurator
typedef enum {
    CONFIG_HOURS_DISPLAY_DURATION = 0,  // Default: compact duration (e.g. "2h0m", "18d0h")
    CONFIG_HOURS_DISPLAY_PLAIN,         // Plain integer with unit (e.g. "432 hrs")
} config_hours_display_t;

// This is the safe, idiomatic way in modern C
static const char * const config_unit_names[] = {
    [CONFIG_UNIT_HOURS]   = "hrs",
    [CONFIG_UNIT_MINUTES] = "mins",
    [CONFIG_UNIT_PERCENT] = "%",
    [CONFIG_UNIT_DEGREES] = "deg",
    [CONFIG_UNIT_TEMPERATURE_F] = " degF",
    // Keep this array in the same order as the enum
};

static inline const char *config_unit_to_string(config_unit_t unit) {
    if (unit < 0 || unit >= CONFIG_UNIT_COUNT) {
        return "???";
    }
    return config_unit_names[unit];
}

// Configuration variable metadata
typedef struct {
    const char *name;           // Variable name (used as NVS key for persistent entries)
    config_type_t type;         // Data type (CONFIG_TYPE_INT32 or CONFIG_TYPE_STRING)
    config_storage_t storage;   // Storage backend (0/omitted = CONFIG_STORAGE_PERSISTENT)
    
    // For integer types
    int32_t default_int;        // Default value
    int32_t min_value;          // Minimum allowed value
    int32_t max_value;          // Maximum allowed value
    int32_t step;               // Increment/decrement step
    config_unit_t unit;         // Unit for display purposes (e.g. "hrs", "%", "deg", "degF")
    config_hours_display_t hours_display; // Optional (CONFIG_UNIT_HOURS): 0/omitted = duration ("2h0m"), CONFIG_HOURS_DISPLAY_PLAIN = plain hours

    // For global variable support (used when .storage == CONFIG_STORAGE_GLOBAL_VAR).
    // When .type == CONFIG_TYPE_STRING, global_str must point to a caller-owned buffer
    // of at least max_length bytes (including space for the NUL terminator), and max_length > 0.
    union {
        int32_t *global_int;    // Pointer to a caller-owned int32_t in RAM
        char *global_str;       // Pointer to a caller-owned string buffer in RAM
    } global_ptr;
    
    // For string types
    const char *default_str;    // Default string value
    size_t max_length;          // Maximum string length (for global_str: total buffer size including NUL)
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