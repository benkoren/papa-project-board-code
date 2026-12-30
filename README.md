# Papa Project Board (Code)

This repo contains the code for the universal controller board known as [Papa's Project Board](https://github.com/benkoren/papa-project-board). It is intended to be a default starting point (template) for the ESP32-C6-DevkitC-1-N8 that the board is built around, written with C and the ESP-IDF ecosystem.

My intent was to write the code to be as self-documenting as possible, so diving straight into the code will be helpful, but here is an overview to get you started:
 - `/main/main.c`: Entry point for the code. This is what kicks everything off, and will be the first place you'll need to build out for your particular project.
 - `/core/*`: Contains supporting logic for the out-of-the-box functionality - generally, you won't need to modify the contents, since customization points are designed to be elsewhere (see below). Working with microcontrollers often requires low-level logic to get done what you want (ex: debouncing for buttons), so this is the folder under which all of that mess gets stuffed. For servos (`/core/servo.h`), use `servo_init(pin)` for default 90 deg startup or `servo_init_with_config(pin, &cfg)` with `.remember_position = true` to restore and persist a servo's angle in NVS after moves settle.
 - `/gpio_config.h`: Defines which GPIO pins are used for what.
 - `/configurator_definitions.c`: Defines configuration variables exposed through the menu/configurator system. By default entries are saved to persistent NVS storage (`.storage = CONFIG_STORAGE_PERSISTENT`); set `.storage = CONFIG_STORAGE_GLOBAL_VAR` and `.global_ptr` to edit an in-memory RAM variable without writing to NVS. For `CONFIG_UNIT_HOURS` entries, the configurator displays a compact duration (e.g. `18d0h`) by default; set `.hours_display = CONFIG_HOURS_DISPLAY_PLAIN` to show plain hours instead.
 - `/ui/*`: Contains user interface (UI) related functionality.
 - `/ui/input.c`: Contains input handlers - these functions are fired when the user provides input, namely via the rotary encoder switch (SW1) and the two momentary press buttons (SW2 & SW3).
 - `/ui/menu.c`: Defines the menu structure and corresponding handlers. The menu is rendered to the OLED, and navigated via the rotary encoder.
 - `/ui/status.c`: Controls the display of the status screen, which is the default view shown on the OLED. Pressing the rotary encoder switch enters the user into Menu Mode.
 - `/.vscode`: This folder contains my personal settings; you'll need to remove/update it when you clone the template and adapt for your own purposes. Delete the folder, and then in VSCode, press Control+Shift+P and then run "ESP-IDF: Add VS Code configuration folder".

Much information is provided via the ESP-IDF Monitor tool, so fire that up while you use the device to gain a better understanding of what events are being fired when.

Take a look at the video linked in the main board repository for a demonstration of the user interface in action.
