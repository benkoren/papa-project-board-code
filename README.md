# Papa Project Board (Code)

This repo contains the code for the universal controller board known as [Papa's Project Board](https://github.com/benkoren/papa-project-board). It is intended to be a default starting point (template) for the ESP32-C6-DevkitC-1-N8 that the board is built around, written with C and the ESP-IDF ecosystem.

My intent was to write the code to be as self-documenting as possible, so diving straight into the code will be helpful, but here is an overview to get you started:
 - `/main/main.c`: Entry point for the code. This is what kicks everything off, and will be the first place you'll need to build out for your particular project.
 - `/main/core/*`: Contains supporting logic for the out-of-the-box functionality - generally, you won't need to modify the contents, since customization points are designed to be elsewhere (see below). Working with microcontrollers often requires low-level logic to get done what you want (ex: debouncing for buttons), so this is the folder under which all of that mess gets stuffed. For servos (`/main/core/servo.h`), use `servo_init(pin)` for default 90 deg startup or `servo_init_with_config(pin, &cfg)` with `.remember_position = true` to restore and persist a servo's angle in NVS after moves settle.
 - `/main/gpio_config.h`: Defines which GPIO pins are used for what.
 - `/main/configurator_definitions.c`: Defines configuration variables exposed through the menu/configurator system. By default entries are saved to persistent NVS storage (`.storage = CONFIG_STORAGE_PERSISTENT`); set `.storage = CONFIG_STORAGE_GLOBAL_VAR` and `.global_ptr` to edit an in-memory RAM variable without writing to NVS. For `CONFIG_UNIT_HOURS` entries, the configurator displays a compact duration (e.g. `18d0h`) by default; set `.hours_display = CONFIG_HOURS_DISPLAY_PLAIN` to show plain hours instead.
 - `/main/ui/*`: Contains user interface (UI) related functionality.
 - `/main/ui/input.c`: Contains input handlers - these functions are fired when the user provides input, namely via the rotary encoder switch (SW1) and the two momentary press buttons (SW2 & SW3).
 - `/main/ui/menu.c`: Defines the menu structure and corresponding handlers. The menu is rendered to the OLED, and navigated via the rotary encoder.
 - `/main/ui/status.c`: Controls the display of the status screen, which is the default view shown on the OLED. Pressing the rotary encoder switch enters the user into Menu Mode.
 - `/.vscode`: Portable shared VS Code settings for ESP-IDF v5.5.2 and `esp32c6` with JTAG flashing and debugging enabled. Machine-specific paths (such as `idf.currentSetup`) belong in VS Code User settings, not in this folder.

Much information is provided via the ESP-IDF Monitor tool, so fire that up while you use the device to gain a better understanding of what events are being fired when.

Take a look at the video linked in the main board repository for a demonstration of the user interface in action.

## Included template features

- **Scrolling OLED menus** (`/main/core/ui/manager.c`): Menus longer than `UI_MENU_VISIBLE_ROWS` (4 rows below the title) scroll automatically with top/bottom wrap-around.
- **Post-configurator callbacks** (`/main/core/ui/manager.h`, example in `/main/ui/menu.c`): Set optional `.post_configurator_handler` on a menu item to run a callback right after the configurator saves and exits.
- **Persistent and RAM-backed config entries** (`/main/core/config.h`): Persistent NVS storage is the default; set `.storage = CONFIG_STORAGE_GLOBAL_VAR` and `.global_ptr` to edit a RAM variable from the menu without writing to flash.
- **Duration formatting & unit helpers** (`/main/core/util.h`, `/main/core/config.h`): `ms_to_duration()` formats compact durations (e.g. `18d0h`), used by default for `CONFIG_UNIT_HOURS` entries unless `.hours_display = CONFIG_HOURS_DISPLAY_PLAIN` is set.
- **Generous display task stack** (`/main/core/ui/manager.c`): `UI_DISPLAY_TASK_STACK_SIZE` defaults to `8192` bytes so richer status screens do not overflow the display task.
- **Opt-in servo position memory** (`/main/core/servo.h`): Use `servo_init_with_config()` with `.remember_position = true` to restore a servo's last angle on boot and save changes to NVS only after motion settles.

## Tasks & priorities

| Task | Module | Stack (bytes) | Priority | Notes |
|------|--------|---------------|----------|-------|
| `buzzer_task` | `main/core/ui/buzzer.c` | `2048` | `8` | Plays queued async beeps |
| `ui_manager_gpio_task` | `main/core/ui/manager.c` | `UI_GPIO_TASK_STACK_SIZE` (`2048`) | `7` | Debounces SW2/SW3 |
| `ui_manager_rotary_encoder_task` | `main/core/ui/manager.c` | `UI_ENCODER_TASK_STACK_SIZE` (`2048`) | `7` | Handles encoder & callbacks |
| `ui_manager_display_task` | `main/core/ui/manager.c` | `UI_DISPLAY_TASK_STACK_SIZE` (`8192`) | `5` | Renders OLED at 10 Hz |
| `servo_smooth_task` | `main/core/servo.c` | `SERVO_SMOOTH_STACK_SIZE` (`4096`) | `5` | 50 Hz smoothing & deferred NVS |

When adding heavy user callbacks or status screens, check stack headroom on hardware with `uxTaskGetStackHighWaterMark(NULL)`.

## Fresh laptop setup (Linux)

This project targets **ESP-IDF v5.5.2** on the **ESP32-C6-DevKitC-1-N8** using local VS Code and JTAG/OpenOCD flashing and debugging.

### 1. Install Linux prerequisites and permissions

Install the ESP-IDF system packages (Ubuntu/Debian example):

```bash
sudo apt-get update
sudo apt-get install -y git wget flex bison gperf python3 python3-pip python3-venv cmake ninja-build ccache libffi-dev libssl-dev dfu-util libusb-1.0-0
```

Add your user to the `dialout` group so you can access `/dev/ttyACM*` without root, then **log out and back in**:

```bash
sudo usermod -a -G dialout "$USER"
```

Install Espressif's OpenOCD udev rules so OpenOCD can claim the ESP32-C6 built-in USB-Serial-JTAG interface without `LIBUSB_ERROR_ACCESS`:

```bash
sudo wget -O /etc/udev/rules.d/60-openocd.rules https://raw.githubusercontent.com/espressif/openocd-esp32/master/contrib/60-openocd.rules
sudo udevadm control --reload-rules
sudo udevadm trigger
```

### 2. Install VS Code extensions and ESP-IDF v5.5.2

1. Open this repository in VS Code and accept the recommended extensions (`espressif.esp-idf-extension` and `ms-vscode.cpptools`).
2. Press `F1`, run **ESP-IDF: Open ESP-IDF Installation Manager**, and install **ESP-IDF v5.5.2** with **esp32c6** tools.
3. Press `F1`, run **ESP-IDF: Select Current ESP-IDF Version**, and choose your **v5.5.2** setup (save it to **Global / User** scope so no local paths are written into `.vscode/settings.json`).
4. Run **ESP-IDF: Doctor Command** to verify the installation.

### 3. Build, flash (JTAG), monitor, and debug

Plug a data-capable USB cable into the ESP32-C6-DevKitC-1 **USB** port (the native USB-Serial-JTAG connector, not UART). Verify the port appears:

```bash
ls -l /dev/serial/by-id/ /dev/ttyACM*
```

In VS Code:
- **Select port:** Press `F1` -> **ESP-IDF: Select Port to Use** (or leave `"idf.port": "detect"` in `.vscode/settings.json`).
- **Build:** Click the Build icon in the status bar (or run `idf.py build` in an ESP-IDF terminal). The first build generates `build/compile_commands.json` so C/C++ IntelliSense resolves all ESP-IDF headers.
- **Flash over JTAG:** Click the Flash icon (shared settings default to `"idf.flashType": "JTAG"` with `board/esp32c6-builtin.cfg`).
- **Monitor:** Click the Monitor icon, or run from an ESP-IDF terminal (exit with `Ctrl+]`):

```bash
idf.py -p /dev/ttyACM0 monitor
```

- **Debug:** Start OpenOCD from the status bar (or **ESP-IDF: OpenOCD Manager**), then press `F5` using the **ESP-IDF** launch configuration.

From the command line (without VS Code), `sdkconfig.defaults` automatically selects `esp32c6` and 8 MB flash:

```bash
idf.py build
```

### 4. OpenOCD troubleshooting (ESP32-C6 USB-Serial-JTAG)

Because the ESP32-C6's native USB-Serial-JTAG interface shares one USB device for both CDC serial (`/dev/ttyACM0`) and JTAG, OpenOCD can get stuck after a board reset, brownout, or failed session:

- **Stale USB handle after reset or replug (`LIBUSB_ERROR_NO_DEVICE` / `LIBUSB_ERROR_IO`):** OpenOCD does not automatically reconnect when the USB device re-enumerates. Stop and restart OpenOCD via **ESP-IDF: OpenOCD Manager** -> **Stop OpenOCD** -> **Start OpenOCD**.
- **Orphaned OpenOCD process holding ports 3333/4444/6666:** Kill any leftover instance and retry:

```bash
pkill -f openocd || true
```

- **Permission denied (`LIBUSB_ERROR_ACCESS`):** Re-check that `/etc/udev/rules.d/60-openocd.rules` is installed, udev was reloaded, and the USB cable was replugged afterward.
- **Serial monitor contention:** `.vscode/settings.json` sets `"idf.launchMonitorOnDebugSession": false` so starting a debug session does not auto-spawn a competing monitor. If JTAG flashing hangs while a monitor is open, close the monitor terminal, restart OpenOCD, and retry.

## CI and Host Unit Tests

- **Host unit tests:** Pure-C logic tests (duration formatting and config/NVS flash-wear behavior) run locally without hardware:
  ```bash
  sh tests/host/run_tests.sh
  ```
- **Forgejo Actions CI:** `.forgejo/workflows/build.yml` runs the host unit tests and builds the `esp32c6` firmware in `espressif/idf:v5.5.2` on every push to `main` and on every pull request. See `docs/ci-runner-setup.md` for setting up a `forgejo-runner` on a Synology NAS.
