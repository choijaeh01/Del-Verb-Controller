# DelVerb Ctrl

Minimal firmware for a Waveshare ESP32-S3-Touch-LCD-4.3B used as a USB MIDI host controller for a UAFX DelVerb.

## What It Does

- Starts a Wi-Fi AP named `DelVerb-Ctrl` with password `delverbctrl`.
- Serves the scene editor at `http://192.168.4.1`.
- Sends DelVerb MIDI CC sequences on MIDI channel 2.
- Reads footswitches on CH422G `DI0` / `DI1` (`EXIO0` / `EXIO5`).
- Detects `di0_single`, `di0_double`, `di0_long`, `di1_single`, `di1_double`, `di1_long`, and `both_press`.
- Lets each gesture run a scene, do nothing, go to the previous sent scene, or go to the next sent scene.
- Connects to one saved BLE MIDI controller named `FootCtrlPlus`.
- Maps BLE MIDI Program Change messages to scenes and passes BLE MIDI Control Change messages through to the DelVerb.
- Imports and exports the complete JSON config from the web UI.
- Displays the last sent scene, current CC-derived knob values, and selected delay/reverb algorithms in the right 3/5 safe area of the 800x480 LCD.
- Lets the LCD safe-area knobs be opened by touch, edited with a popup slider, then saved back to the scene or cancelled.
- Shows adjacent scene names on the bottom left/right safe-area row and lets that row switch to the adjacent scene.
- Opens a touch settings panel from the upper-right icon with a long press for switch-to-scene mappings.
- Shows a small Bluetooth icon at the safe-area top left; it turns blue when the saved BLE controller is connected.
- Normalizes DelVerb scene MIDI ordering so CC 14/15 come first with 110ms delay and other CCs use at least 50ms delay.

## Build And Upload

```powershell
python -m venv .venv
.\.venv\Scripts\python.exe -m pip install --upgrade pip platformio
.\.venv\Scripts\pio.exe run
.\.venv\Scripts\pio.exe run -t upload --upload-port COM5
```

After upload, the PC serial port can disappear because the firmware switches the ESP32-S3 native USB peripheral into USB Host mode.

## Use

1. Power the Waveshare board.
2. Connect the board USB-C to the DelVerb USB-C.
3. Join Wi-Fi network `DelVerb-Ctrl`, password `delverbctrl`.
4. Open `http://192.168.4.1`.
5. Edit scenes, assign them to gestures, and press `Save`.

The web UI can also run the selected scene immediately with `Run Scene`. `Import` loads a JSON config file and validates it on the controller. `Export` downloads the current scenes and mappings. Gesture mappings support `None`, `Previous Scene`, `Next Scene`, and a specific scene.

## BLE MIDI

The firmware scans for a BLE MIDI controller named `FootCtrlPlus`. If no BLE controller has been saved yet, the first matching device is connected and its address is stored in NVS. After that, automatic reconnection only accepts that saved address.

The web UI's `BLE PC Mapping` section maps Program Change numbers to scenes. Control Change messages received over BLE are forwarded unchanged to USB MIDI, preserving the received MIDI channel, controller number, and value. Use `/api/input-state` to inspect `bleMidi.ready`, `bleMidi.connected`, `bleMidi.paired`, and the stored address.

## Touch Editing

Run a scene first so the display has a target scene. Tap a knob to open its large edit popup, then drag the horizontal slider to change the value. Tap the delay or reverb algorithm label to choose an algorithm. Tap the scene name at the top to choose another scene. The bottom safe-area row shows adjacent scene names, with `-` where there is no adjacent scene, and can be tapped to switch left/right. The bottom safe-area buttons save the draft into the current scene or cancel it and resend the original scene. Long-press the upper-right settings icon to edit switch gesture scene mappings. If another scene/action is triggered before saving, the draft is discarded.

## Input Diagnostics

Use these APIs while connected to the `DelVerb-Ctrl` Wi-Fi AP:

```powershell
Invoke-RestMethod -Method Post http://192.168.4.1/api/input-log/clear
# Press one pattern: DI0 single, DI0 double, DI0 long, DI1 single, ...
Invoke-RestMethod http://192.168.4.1/api/input-log
Invoke-RestMethod http://192.168.4.1/api/input-state
```

`/api/input-log` returns recent `raw`, `press`, `release`, and `gesture` events with `millis()` timestamps. This is the data to compare before changing the single/double/long recognition thresholds.

## Hardware Notes

The Waveshare 4.3B uses ESP32-S3 USB D-/D+ on GPIO19/GPIO20, and DI0/DI1 are CH422G `EXIO0`/`EXIO5` according to Waveshare documentation. The firmware uses `ESP32_Host_MIDI` as a USB MIDI host, so the same USB-C path cannot simultaneously be a normal PC serial console.

`DELVERB_CH422_FORCE_INPUT_MODE=1` prioritizes the DI0/DI1 footswitch inputs. CH422G IO0-IO7 share one input/output mode, while the display/backlight library also uses the expander during panel init. If the safe-area display does not stay lit on your hardware, the controller functions should still work; set `DELVERB_ENABLE_DISPLAY=0` in `platformio.ini` if you want to remove display init entirely.

## Verification

```powershell
node --test tests/config-schema.test.mjs tests/gesture-detector.test.mjs tests/input-log.test.mjs tests/scene-history.test.mjs tests/web-ui.test.mjs tests/touch-draft.test.mjs tests/display-source.test.mjs tests/scene-steps.test.mjs
.\.venv\Scripts\pio.exe run
```

Sources used for hardware/library choices:

- Waveshare ESP32-S3-Touch-LCD-4.3B docs: https://docs.waveshare.com/ESP32-S3-Touch-LCD-4.3B
- ESP32_Host_MIDI: https://github.com/sauloverissimo/ESP32_Host_MIDI
- ESP32_Display_Panel: https://github.com/esp-arduino-libs/ESP32_Display_Panel
- ESP32_IO_Expander: https://github.com/esp-arduino-libs/ESP32_IO_Expander
