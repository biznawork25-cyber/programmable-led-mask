# Configuration Reference

Firmware constants, defaults, and NVS storage. The sketch is `firmware/programmable_led_mask/programmable_led_mask.ino` (PlatformIO includes it via `platformio_src/main.cpp`).

## Compile-time constants

| Constant | Value | Meaning |
| --- | --- | --- |
| `LED_PIN` | 13 | WS2812B data output |
| `LED_COUNT` | 136 | 64 left eye + 64 right eye + 8 mouth |
| `LEFT_EYE_START` / `RIGHT_EYE_START` / `MOUTH_START` | 0 / 64 / 128 | LED index ranges |
| `EYE_SIZE` | 8 | 8x8 matrices |
| `BUTTON_PIN` | 14 | Mode button, `INPUT_PULLUP`, active-low |
| `SOUND_ANALOG_PIN` | 34 | KY-037 AO (ADC1, input-only) |
| `SOUND_PIN` | 27 | KY-037 DO (digital fallback only) |
| `SOUND_ACTIVE_LEVEL` | `LOW` | Flip if your KY-037 DO is active-high |
| `USE_ANALOG_SOUND` | `true` | `false` switches to DO digital-trigger fallback |
| `BATTERY_SENSE_PIN` | 35 | Divider midpoint (ADC1, input-only) |
| `STATUS_LED_PIN` | 2 | Onboard diagnostic LED |
| `IR_RECEIVE_PIN` | 26 | NEC IR receiver (IRremote) |
| `I2C_SDA_PIN` / `I2C_SCL_PIN` | 21 / 22 | MPU-6500 bus |
| `HARD_BRIGHTNESS_LIMIT` | 70 | Absolute brightness ceiling (web/UI cap clamped to this) |
| `DEFAULT_BRIGHTNESS` | 45 | Default brightness |
| `MODE_COUNT` | 14 | Modes 0-13; see table in [README.md](README.md) |
| `DEFAULT_MIC_NOISE_GATE` | 28.0 | Envelope gate below which sound = 0 (UI range 0-1500) |
| `DEFAULT_MIC_FULL_SCALE` | 320.0 | Envelope that maps to full mouth (UI range 50-4095) |
| `BATTERY_DIVIDER_RATIO` | 2.0 | Multiplier for the 100k/100k divider |
| `BATTERY_LOW_WARNING_V` | 4.6 | Orange mouth flash threshold |
| `BATTERY_CRITICAL_V` | 4.4 | Brightness clamp to 12/255 |
| `BATTERY_EMPTY_V` / `BATTERY_FULL_V` | 4.4 / 5.6 | Linear percentage range (4-cell NiMH) |
| `nightBrightnessCap` default | 12 | Night-mode cap (configurable 1-70) |
| `tiltEnterDegrees` / `tiltExitDegrees` defaults | 35 / 20 | Tilt trigger / release (enter 10-80, exit >= 5 and < enter) |
| `blinkIntervalMs` default | 3600 | Friendly-mode blink interval (1000-15000, +0-800 ms jitter, 150 ms blink) |
| `MIN_AUTO_CYCLE_MS` / `MAX_AUTO_CYCLE_MS` | 5000 / 120000 | Auto-cycle interval range (default 15000, default off) |
| `FACTORY_RESET_HOLD_MS` | 8000 | Button hold for factory reset |
| `BUTTON_DEBOUNCE_MS` | 35 | Button debounce |
| `FRAME_INTERVAL_MS` | 30 | Render frame period (~33 fps target) |
| `IMU_INTERVAL_MS` | 20 | IMU read period |
| `MIC_SAMPLE_INTERVAL_MS` | 2 | Microphone sample period |
| `BATTERY_SAMPLE_INTERVAL_MS` | 500 | Battery read period |
| `SCROLL_STEP_MS` | 120 | Scroll step (fixed; `/scroll` speed param unused) |
| Watchdog timeout | 5000 ms | `esp_task_wdt`, panics on timeout |
| `FIRMWARE_VERSION_TEXT` / `RELEASE_VERSION_TEXT` | `"1.5.1"` | Reported in status `version`/`release` |

## secrets.h

Copy `secrets.h.example`. Keys: `MASK_AP_SSID`, `MASK_AP_PASSWORD`, `MASK_OTA_PASSWORD`, `WIFI_STA_SSID_1..3` + passwords, `MQTT_HOST`, `MQTT_PORT` (default 1883), `MQTT_USER`, `MQTT_PASSWORD`. Compile-time fallbacks if `secrets.h` is absent: SSID `HalloweenMask`, AP password `change-this-password`, OTA password `change-this-ota-password` — **replace before real use**.

## NVS storage

Namespace `led-mask` (Preferences library). Keys written by `saveSettings()`:

| Key | Type | Contents |
| --- | --- | --- |
| `mode` | uchar | Current mode |
| `brightness` | uchar | Brightness |
| `cap` | uchar | Brightness ceiling |
| `displayOn` | bool | Display power |
| `tiltEnter` / `tiltExit` | float | Tilt thresholds |
| `micGate` / `micScale` | float | Microphone tuning |
| `rollZero` | float | Upright calibration |
| `blink` | uint | Blink interval ms |
| `colors` | blob (14 x uint32) | Per-mode custom colors |
| `colorOn` | blob (14 x bool) | Per-mode custom-color enable |
| `facePx` | blob (128 x uint32) | Pixel-face RGB values |
| `faceOn` | bool | Pixel face enabled |
| `batteryScale` | float | Divider calibration, clamped 0.5-1.5 |
| `autoCycle` / `cycleMs` / `night` / `nightCap` | bool/uint/bool/uchar | Automation state |
| `boots` | uint | Lifetime boot counter |

### Preset slots

Slots 1-5, keys prefixed `p<slot>`: `p<slot>mode`, `p<slot>bright`, `p<slot>cap`, `p<slot>color`, `p<slot>colorOn`, `p<slot>valid`. A save writes all six; a load requires `p<slot>valid` true. TODO: presets carry no schema/version field; a firmware change to the preset layout would silently misread old slots — consider adding a version key before changing the format.

### NVS wear

Values are written only on explicit changes (mode change, setting save, preset save, boot counter increment once per boot) — not per frame. The Preferences/NVS layer does its own wear-leveling across the 20 kB `nvs` partition in `partitions.csv`; this usage pattern is well within flash endurance.

## Eye mapping customization

`eyeLedIndex(eyeStart, x, y)` maps matrix coordinates to LED indices and assumes **row-major, left-to-right, top-to-bottom** wiring per matrix. For a serpentine matrix, flip x on odd rows:

```cpp
uint16_t eyeLedIndex(uint16_t eyeStart, uint8_t x, uint8_t y) {
  if (y & 1) x = EYE_SIZE - 1 - x;   // serpentine: reverse odd rows
  return eyeStart + static_cast<uint16_t>(y) * EYE_SIZE + x;
}
```

For a rotated matrix, swap/transform `x`/`y` before indexing. TODO: this is currently a compile-time choice; making serpentine/rotation runtime-configurable (and persisted) would be a nice-to-have.

The pixel-face array (`facePx`, and the web editor grids) is indexed in raw LED order: 0-63 = left eye, 64-127 = right eye, in the same order the LEDs are wired — it bypasses `eyeLedIndex()`, so a serpentine matrix will show the face rows in wiring order.

## Making limits configurable (recommendation)

Currently compile-time only and not persisted: battery thresholds (`BATTERY_LOW_WARNING_V`/`BATTERY_CRITICAL_V`), night cap default, auto-cycle interval default. TODO: expose these in `/settings` and persist them in NVS if you need per-device tuning; the persisted `nightCap`, `cycleMs`, `batteryScale` are already configurable.
