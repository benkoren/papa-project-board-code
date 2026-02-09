#ifndef UI_MENU_H
#define UI_MENU_H

#include "core/ui/manager.h"

extern int32_t example_int_config_value;
extern const menu_item_config_t submenu_config[];
extern const menu_item_config_t main_menu_config[];

void ui_menu_play_beep(void);
void ui_menu_play_double_beep(void);

#endif // UI_MENU_H