# FreeCAD Touchscreen Controller v1.0

A USB touchscreen for common FreeCAD commands. It runs on a Freenove FNK0104S ESP32-S3 display and switches between a Main keypad and a Sketcher keypad as you work. Tap a button to run its default command. Press and hold a grouped button to choose a related tool.

## What it does

- **Main** puts Fit All, New Sketch, Pad, Pocket, and other modeling commands on a 12-slot keypad. Measure is in the upper-right slot.
- **Sketcher** appears when you enter sketch edit mode. The Circle button defaults to Centered Circle, and Construction Geometry has its own button.
- Buttons dim when FreeCAD reports that their commands are unavailable. Active Sketcher toggles such as Construction Geometry and Section View can show a green outline.
- **Rev09** adds clearer screen titles and connection messages. Command feedback clears after about five seconds. After two minutes disconnected, the backlight turns off. A touch or a FreeCAD reconnect wakes the panel.

## Requirements

- Freenove **FNK0104S**, the 4-inch ESP32-S3 capacitive touchscreen, in **480 × 320 landscape**.
- A USB-C **data** cable and a Windows PC. The FreeCAD controller uses Windows serial APIs. The documented setup uses Windows 11 and FreeCAD 26.3.
- VS Code with PlatformIO, or the PlatformIO CLI.

## Install

### 1. Build and flash the firmware

Open [`Firmware`](Firmware/) in VS Code. Select the `fnk0104s_touch_test` environment, then **Build** and **Upload**. Windows Device Manager shows the panel's COM port under **Ports (COM & LPT)**. Close any serial monitor or FreeCAD controller using that port before uploading.

From the repository root, the equivalent CLI commands are:

```sh
pio run -d Firmware -e fnk0104s_touch_test
pio run -d Firmware -e fnk0104s_touch_test -t upload
```

If PlatformIO picks the wrong port, append `--upload-port COM7` to the upload command, replacing `COM7` with the panel's port.

### 2. Set up the FreeCAD controller

Choose one startup method so that only one controller opens the COM port.

- **Start with FreeCAD.** Run `App.getUserAppDataDir()` in the FreeCAD Python console to find your user data folder. Close FreeCAD, back up any existing `Mod/TouchscreenController` folder, and copy the supplied [TouchscreenController](FreeCAD_Controller/TouchscreenController/) folder into `Mod`. Restart FreeCAD and open **Touchscreen → Touchscreen Settings**.
- **Run as a macro.** Disable any installed auto-start controller, then copy [FreeCAD_Touch_Controller.FCMacro](FreeCAD_Controller/FreeCAD_Touch_Controller.FCMacro) to your FreeCAD macro directory and execute it. The macro opens its settings window.

Select the panel's COM port and click **Connect**. The controller remembers the port after a successful handshake and retries the connection when the port becomes available. **Disconnect** pauses automatic reconnect for the current FreeCAD session. Existing Rev08, Rev09, and Rev10 controllers can also connect to v1.0 firmware. They use serial protocol 1.

## What's new in v1.0

- Multi-Transform uses a fixed two-line label on the Main button and in its submenu.
- Three dots in the upper-right corner of a button indicate a long-press submenu.
- The connection indicator is a solid green dot when connected and a hollow circle when disconnected.

### Standby reconnect (carried forward from Rev10)

The panel starts a fresh handshake after FreeCAD wakes it from standby. If the initial screen or command states fail to arrive, the panel automatically retries the handshake. This addresses the Rev09 case where Main could stay dimmed with a green connection dot until FreeCAD was restarted again.

To check the fix, close FreeCAD, leave the panel powered until it goes dark, then start FreeCAD once. Open a model and try **Fit All**. Open a sketch for editing and confirm that the panel switches to Sketcher.

## First run

1. Open a model with visible geometry. Confirm the connection dot is green and tap **Fit All**.
2. Open a sketch for editing. The panel switches to Sketcher. Tap **Centered Circle**, or hold it for both circle tools. Choose **Back** to dismiss the submenu. Exit sketch editing to return to Main.
3. Close FreeCAD while leaving the panel powered. After about two minutes, check that the screen goes dark. Touch it to wake it, then repeat the standby check and launch FreeCAD to test waking over USB.

## Troubleshooting

| Symptom | Check |
| --- | --- |
| No COM port appears | Try a known USB data cable and check Device Manager while unplugging and reconnecting the panel. |
| COM port is busy | Close the PlatformIO Serial Monitor and any other macro, controller, or FreeCAD instance using the same port. |
| Main shows dimmed buttons after waking | Open a model with visible geometry and try **Fit All**. With FreeCAD on its start page, the connected panel can show Main with every command disabled. If the buttons stay dim with a model open, note the connection dot color and the firmware and controller revisions. |
| Sketcher keypad does not appear | Open an actual sketch for editing. Selecting the Sketcher workbench alone leaves the panel on Main. |

## Source layout

| Path | Role |
| --- | --- |
| [`Firmware/src/main.cpp`](Firmware/src/main.cpp) | Panel UI, touch actions, serial protocol, connection state, and standby. |
| [`Firmware/src/menus.h`](Firmware/src/menus.h) | Button labels, FreeCAD command IDs, and long-press menus. |
| [`Firmware/src/display.cpp`](Firmware/src/display.cpp) | LCD and capacitive touch integration with LVGL. |
| [`FreeCAD_Controller/`](FreeCAD_Controller/) | Windows host code in background add-on and manual macro forms. |

The panel owns the labels, layout, icons, and submenus. FreeCAD selects the active screen, reports command availability, and executes requested commands. The two communicate over USB serial at 115200 baud using newline-delimited protocol 1 messages.

## Credits

The display setup is based on Freenove's LVGL example and uses bundled libraries. FreeCAD toolbar artwork attribution is in [`touch_icons.h`](Firmware/src/touch_icons.h). The display fonts are based on DejaVu Sans. See the [DejaVu license](Firmware/artwork/LICENSE_DEJAVU).
