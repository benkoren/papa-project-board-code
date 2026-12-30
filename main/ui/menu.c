#include "configurator_definitions.h"
#include "core/config.h"
#include "core/ui/buzzer.h"
#include "core/ui/manager.h"
#include "esp_log.h"
#include "ui/menu.h"

static const char *TAG = "ui_menu";

static menu_config_t submenu_config;
static void ui_menu_play_beep(void);
static void ui_menu_play_double_beep(void);
static void ui_menu_example_int_saved(void);


// -- Menu Definitions -- 

static const menu_item_config_t main_menu_items[] = {
    { .label = "Back", .handler = ui_manager_menu_exit },
    { .label = "Play Beep", .handler = ui_menu_play_beep },
    { .label = "Play Double Beep", .handler = ui_menu_play_double_beep },
    { .label = "Settings", .submenu = &submenu_config },
    {0},  // sentinel
};

menu_config_t main_menu_config = {
    .title = "Main Menu",
    .items = main_menu_items
};


static const menu_item_config_t submenu_items[] = {
    { .label = "Back", .submenu = &main_menu_config },
    // post_configurator_handler is optional: it runs after the configurator saves and exits.
    { .label = "Config example int", .configurator = CONFIG_VAR_EXAMPLE_INT, .post_configurator_handler = ui_menu_example_int_saved },
    { .label = "Config example int 2", .configurator = CONFIG_VAR_EXAMPLE_INT_2 },
    {0},  // sentinel
};

static menu_config_t submenu_config = {
    .title = "Settings",
    .items = submenu_items
};


// -- Menu Item Handlers --

static void ui_menu_play_beep(void)
{
    buzzer_beep_async(BEEP_SHORT);

    ui_manager_menu_exit();
}

static void ui_menu_play_double_beep(void)
{
    buzzer_beep_async(BEEP_DOUBLE);

    ui_manager_menu_exit();
}

static void ui_menu_example_int_saved(void)
{
    int32_t value = config_get_int(CONFIG_VAR_EXAMPLE_INT);
    ESP_LOGI(TAG, "%s changed to %ld", CONFIG_VAR_EXAMPLE_INT, value);

    // React to the changed value here (e.g. apply the new setting to your project).
}
