#include "configurator_definitions.h"
#include "core/ui/buzzer.h"
#include "core/ui/manager.h"
#include "esp_log.h"
#include "ui/menu.h"

static const char *TAG = "ui_menu";


// -- Menu Definitions -- 

const menu_item_config_t submenu_config[] = {
    { .label = "Back", .submenu = main_menu_config },
    { .label = "Config example int", .configurator = CONFIG_VAR_EXAMPLE_INT },
    { .label = "Config example int 2", .configurator = CONFIG_VAR_EXAMPLE_INT_2 },
    {0},  // sentinel
};

const menu_item_config_t main_menu_config[] = {
    { .label = "Back", .handler = ui_manager_menu_exit },
    { .label = "Play Beep", .handler = ui_menu_play_beep },
    { .label = "Play Double Beep", .handler = ui_menu_play_double_beep },
    { .label = "Go to Submenu", .submenu = submenu_config },
    {0},  // sentinel
};


// -- Menu Item Handlers --

void ui_menu_play_beep(void)
{
    buzzer_beep_async(BEEP_SHORT);

    ui_manager_menu_exit();
}

void ui_menu_play_double_beep(void)
{
    buzzer_beep_async(BEEP_DOUBLE);

    ui_manager_menu_exit();
}
