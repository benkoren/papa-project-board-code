#include "configurator_definitions.h"


// Example configuration values, along with their configurator details.
// Simply add new entries to the config_vars array below, and they will
// be automatically registered when ui_menu_init() is called.
//
// We use the #define constants from the header file for the variable
// .name fields so that we can reference them elsewhere without hardcoding
// the string literals multiple times.

const config_var_t configurator_definitions[] = {
    {
        .name = CONFIG_VAR_EXAMPLE_INT,
        .type = CONFIG_TYPE_INT32,
        .default_int = 100,
        .min_value = 0,
        .max_value = 1000,
        .step = 10,
        .unit = CONFIG_UNIT_MINUTES
    },
    {
        .name = CONFIG_VAR_EXAMPLE_INT_2,
        .type = CONFIG_TYPE_INT32,
        .default_int = 50,
        .min_value = 0,
        .max_value = 500,
        .step = 5,
        .unit = CONFIG_UNIT_PERCENT
    },
    {0}  // sentinel
};
