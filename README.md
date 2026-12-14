# Programmable LED Halloween Mask

ESP32 DevKit firmware for two 8x8 WS2812B eye matrices and an 8-pixel WS2812B mouth strip (136 pixels total). It provides 14 expressions/modes, scrolling text, gesture control, analog sound response, MPU-6500 tilt override, battery diagnostics, phone controls, MQTT/Home Assistant integration, OTA updates, and saved presets. Firmware version: `1.5.1`.

![ESP32 CI](https://github.com/biznawork25-cyber/programmable-led-mask/actions/workflows/ci.yml)

## Documentation map

| Document | Contents |
| --- | --- |
| [WIRING.md](WIRING.md) | Pin map, level shifter, battery divider, IR receiver, power budget, safety notes |
| [BOM.md](BOM.md) | Parts list, including fuse and protection parts |
| [USER_GUIDE.md](USER_GUIDE.md) | Everyday operation: modes, gestures, presets, pixel editor, deep sleep |
| [API.md](API.md) | HTTP routes, WebSocket status schema, MQTT topics and Home Assistant |
| [CONFIG.md](CONFIG.md) | Firmware constants, NVS keys, eye mapping customization |
| [SECURITY.md](SECURITY.md) | Passwords, plaintext-HTTP reality, secrets hygiene |
| [TROUBLESHOOTING.md](TROUBLESHOOTING.md) | Diagnostics, brownout, watchdog, sensor faults |
| [TESTING.md](TESTING.md) | Pre-wear verification checklist and bench tests |
| [CHANGELOG.md](CHANGELOG.md) | Version history |

## Safety first

- **Eye safety**: keep LEDs diffused and out of direct line of sight into the eyes.
- **Thermal check**: test the fully assembled mask off your face first; check for hot wiring, regulator heating, and LED heat before wearing it.
- **Power protection**: use a fuse and, ideally, reverse-polarity protection on the LED supply. See [BOM.md](BOM.md) and [WIRING.md](WIRING.md).
- **Insulation**: insulate all soldered joints inside the mask.
- **Charging**: never charge batteries while the mask is worn or powered on. Use a charger designed for the cell chemistry.
- **Not a toy for unsupervised children, not a medical device.**
- **Verify on hardware**: all thresholds (battery, tilt, microphone) assume the described wiring; verify them on the assembled mask.

## Hardware and wiring

| Part | Connection |
| --- | --- |
| WS2812B data input | ESP32 GPIO 13, through a 330-470 ohm series resistor (level shifter recommended) |
| Mode button | GPIO 14 to GND; firmware uses `INPUT_PULLUP` |
| KY-037 analog output (AO) | GPIO 34 (ADC1 input); power the sensor from 3.3 V so AO cannot exceed ESP32 limits |
| KY-037 digital output (DO), optional | GPIO 27 only when analog sound is disabled in the sketch |
| IR receiver signal, optional | GPIO 26; 3.3 V power; NEC protocol only |
| Battery divider midpoint | GPIO 35 through a 100 kOhm / 100 kOhm divider |
| MPU-6500 SDA | GPIO 21 |
| MPU-6500 SCL | GPIO 22 |
| Onboard diagnostic LED | GPIO 2 on boards that expose it |
| Grounds | ESP32, LED supply, and sensor grounds connected together |

LED order expected by the sketch is left eye `0-63`, right eye `64-127`, and mouth `128-135`. The eye renderer assumes each matrix is row-major, left-to-right and top-to-bottom. Change `eyeLedIndex()` if your matrix is wired serpentine or rotated (see [CONFIG.md](CONFIG.md)).

### Mode index

Button short-press, `/mode?value=N`, IR numeric keys, and MQTT `mode:<N>` all use this index. `MODE_COUNT` is 14, so valid values are `0-13`.

| Mode | Name | Notes |
| ---: | --- | --- |
| 0 | Friendly | Blinking eyes; blink interval tunable |
| 1 | Angry | |
| 2 | Scanner | Horizontal sweep |
| 3 | Neon pulse | |
| 4 | Spooky | |
| 5 | Spectrum | Hue follows sound level |
| 6 | Happy | |
| 7 | Sad | |
| 8 | Dead | Crossed eyes |
| 9 | Matrix rain | |
| 10 | Heartbeat | Pulsing heart |
| 11 | Skeleton | Skull face |
| 12 | Holiday | Twinkling lights and snowflakes |
| 13 | Party | Strobe and rotating rings (photosensitivity: strobing output) |

The Home Assistant `select` entity published via MQTT discovery currently lists only the original nine names (`Friendly`...`Dead`, modes 0-8); numeric MQTT commands still accept `0-13`.

### Power

The build needs **two** 8x8 matrices plus the 8-pixel mouth — see [BOM.md](BOM.md). Use a regulated 5 V LED supply rated for the actual load (worst case is several amps; see the power-budget table in [WIRING.md](WIRING.md)), a capacitor across the LED supply near the chain input, and a series data resistor. A 74AHCT125/74HCT245 level shifter is recommended between the ESP32's 3.3 V data output and the 5 V WS2812B input. Use a common ground. Do not power the LED chain from an ESP32 GPIO or its 3.3 V pin.

A four-cell NiMH holder is nominally 4.8 V and may sag under LED load; it is not a regulated 5 V source. Use a suitable 5 V boost/regulator and verify its current rating, or use a regulated USB power bank. The firmware limits FastLED brightness to 70/255 (`HARD_BRIGHTNESS_LIMIT`), but brightness limiting is not a substitute for correctly rated power wiring. A fresh 4-cell NiMH pack can exceed 5.3 V — within WS2812B tolerance but above the nominal 5 V rail; see [WIRING.md](WIRING.md) for the battery notes.

## Features

- Button short-press cycles the 14 modes above. Mode and brightness are saved in ESP32 nonvolatile storage (NVS, namespace `led-mask`) and restored after reboot.
- Holding the button for 8 seconds performs a **factory reset**: it clears *all* stored preferences (NVS `preferences.clear()`) and reboots. It does not touch compiled-in defaults from `secrets.h` or the sketch — after reboot the firmware starts from sketch/`secrets.h` defaults. There is no separate softer "restore defaults" gesture.
- Optional NEC IR remote on GPIO 26: power on/off, expression selection by remote key, cycle forward/back. The IR receiver is not required for normal operation; key map in [WIRING.md](WIRING.md).
- Sound amplitude is sampled from KY-037 AO on GPIO 34 and drives the mouth bar. Adjust `MIC_NOISE_GATE` and `MIC_FULL_SCALE` in the sketch (or the web UI) for the microphone and environment. The default analog mode does not read DO, so GPIO 27 can remain disconnected. To use digital-trigger fallback instead, set `USE_ANALOG_SOUND` to `false` and wire DO to GPIO 27. Never apply more than 3.3 V to ESP32 GPIO 34.
- The analog microphone path tracks a slow baseline and a fast-attack/slow-release envelope. A rail-stuck AO (held at or near 0 or 4095 for over 1 second) is reported as `soundFault` and falls back to DO, then a soft breathing mouth if no sound is detected.
- Battery voltage uses GPIO 35 with a 100 kOhm/100 kOhm divider, read with `analogReadMilliVolts()` and smoothed. Enter a multimeter reading in the dashboard to calibrate the divider scale. Below 4.6 V the mouth flashes orange; below 4.4 V brightness is clamped to 12/255 while Wi-Fi remains available. The displayed percentage is a rough linear NiMH estimate, not a chemistry-aware fuel gauge. Thresholds assume a 4-cell NiMH pack.
- The MPU-6500 is read directly over I2C (addresses `0x68`/`0x69`, `WHO_AM_I` must return `0x70`). Roll is derived from accelerometer gravity, with a 35 degree trigger and 20 degree release threshold (both tunable). Gyroscope readings are not required. If the sensor is missing or read fails, tilt override is disabled and the status LED fast-blinks.
- Optional gesture control (toggle in the web UI): a roll change greater than 25 degrees (with 800 ms debounce) cycles modes — tilt right for next, left for previous.
- Scrolling text: up to 120 characters scroll across both eyes with a chosen color. The speed parameter is accepted by `/scroll` but the firmware currently uses a fixed 120 ms scroll step (`SCROLL_STEP_MS`).
- Tap **Calibrate upright** after donning the mask to store the current roll as neutral. The web controls also tune brightness cap, tilt trigger/hysteresis, microphone gate/scale, blink interval, and current mode color. Five save/load preset slots are available.
- The pixel editor saves a 128-pixel RGB face (two 8x8 eyes) to NVS; it overlays the animated eyes while leaving the mouth reactive. A `.txt`/`.hex` upload can also provide exactly 128 six-digit RGB values (commas and whitespace allowed, max 1024 bytes). Choose **Use animated eyes** to return to the expression renderer.
- The mask always starts its own Wi-Fi AP, so controls remain available even when STA credentials fail. Up to three optional STA networks can be configured for mDNS and ArduinoOTA. A captive DNS redirect points phone browsers to the control page; it does not provide internet access.
- Live diagnostics use WebSocket on port 81 at about 5 Hz (200 ms broadcast) and show battery, sound, roll, FPS, firmware version, uptime, Wi-Fi/MQTT state, auto-cycle, night mode, and boot count. `http://halloweenmask.local` is advertised with mDNS. See [API.md](API.md) for the schema.
- PlatformIO OTA and authenticated browser firmware upload are available. The HTTP upload login is `admin`; the password is `MASK_OTA_PASSWORD` from `secrets.h`. Both HTTP and OTA are plaintext on a trusted LAN only — see [SECURITY.md](SECURITY.md). The pixel-editor face endpoints are **not** authenticated; see [SECURITY.md](SECURITY.md).
- Optional MQTT publishes the same status JSON to `programmable-led-mask/status` once per second and accepts `mode:<0-13>`, `brightness:<1-70>`, `power:on`, or `power:off` on `programmable-led-mask/command`. Home Assistant MQTT discovery creates battery, sound, roll, FPS, firmware, expression, brightness, and display-power entities. Set `MQTT_HOST` and credentials in `secrets.h`; discovery is disabled when the host is empty. There is no TLS; the broker must be reachable over a configured STA network. See [API.md](API.md).
- A task watchdog reboots the MCU if the main loop stops making progress (5 second timeout). The hardware brownout detector remains enabled; correct supply sag instead of disabling it.
- GPIO 2 status LED: solid with a STA connection, slow blink in AP-only mode, fast blink when IMU or mic diagnostics report a fault. Board LED polarity/availability varies.
- Auto-cycle rotates modes at a saved interval (5-120 seconds), pausing while the display is off or a tilt glitch is active. Manual selection and presets remain available.
- Night mode applies an additional output cap (default 12/255) without raising the configured brightness ceiling. The Flutter companion app exposes auto-cycle and night mode under Settings > Automation; see `apps/led_mask_controller/README.md`.
- Status reports `release` (`1.5.1`) and boot count in addition to the legacy `version` field for compatibility.

## Build

### Canonical source

`firmware/programmable_led_mask/programmable_led_mask.ino` is the single source of truth. `platformio_src/main.cpp` contains only `#include "programmable_led_mask.ino"`, so the PlatformIO and Arduino builds cannot drift from each other by construction. TODO: consider a CI check that `platformio_src/main.cpp` still contains exactly that include (a one-line guard against accidental edits).

### Arduino IDE

1. Copy `firmware/programmable_led_mask/secrets.h.example` to `firmware/programmable_led_mask/secrets.h` and set unique AP/OTA passwords. `secrets.h` is ignored by Git.
2. Open the `firmware/programmable_led_mask` folder as the sketch; its `.ino` file and folder already have matching names.
3. Install **FastLED**, **ESPAsyncWebServer**, **AsyncTCP**, **WebSockets**, **PubSubClient**, and **IRremote** through Library Manager. (PlatformIO installs pinned versions automatically; see `platformio.ini`.)
4. Install the Espressif ESP32 board package and select an ESP32 Dev Module board and the correct serial port. TODO: pin and document the tested ESP32 Arduino core version.
5. Open `firmware/programmable_led_mask/programmable_led_mask.ino`, select a partition scheme with two OTA app slots of at least 1.5 MB each (matching `partitions.csv`: two `0x170000` app partitions plus 1 MB SPIFFS), then compile and upload. TODO: name the exact built-in Arduino IDE scheme that matches; the custom `partitions.csv` itself is PlatformIO-specific.
6. Open Serial Monitor at 115200 baud. Join the AP name in `secrets.h` and visit `http://192.168.4.1` or `http://halloweenmask.local`.

Never commit `secrets.h`. If it is absent, firmware compiles with placeholder AP/OTA passwords (`change-this-password` / `change-this-ota-password`); replace them before real use. iOS may report that the mask network has no internet; remain connected to it to use controls.

### PlatformIO build

With PlatformIO installed, run:

```sh
pio run
pio device monitor -b 115200
```

Library versions are pinned in `platformio.ini`: FastLED `^3.6.0`, ESPAsyncWebServer `^3.6.0`, AsyncTCP `^3.3.2`, WebSockets `^2.6.1`, PubSubClient `^2.8`, IRremote `^4.4.1`. TODO: record the tested ESP32 Arduino core (`espressif32` platform) version and confirm the ESP32Async ESPAsyncWebServer/AsyncTCP fork's compatibility with core 2.x vs 3.x. The build target is `esp32dev` with a custom 4 MB dual-OTA partition table in `partitions.csv`; the generated firmware is `.pio/build/esp32dev/firmware.bin`. OTA on the local network uses `halloweenmask.local`; the OTA password is configured in `secrets.h`.

## Releases and CI

- `.github/workflows/ci.yml` builds the PlatformIO firmware on every push/pull request and runs `flutter analyze` + `flutter test` for the companion app.
- `.github/workflows/release.yml` builds and attaches `firmware.bin` to a GitHub Release when a version tag such as `v1.5.1` is pushed.
- TODO: releases currently attach only `firmware.bin`. A merged serial-flash image, SHA256 checksums, and release notes would make flashing from scratch easier; see [CHANGELOG.md](CHANGELOG.md).
- TODO: recommended additional CI checks: firmware `version` constant vs git tag consistency, `secrets.h` absence secret scan, and checksum generation. The `.ino`/`main.cpp` sync check is trivial today because `main.cpp` only includes the `.ino`.
- TODO: add a LICENSE file and third-party notices for the bundled/depended-on libraries.

## Hardware-dependent and future integrations

An external antenna requires a specific ESP32 module with an antenna connector and RF-path selection; many DevKit boards do not support it. MQTT/Home Assistant needs a reachable broker and credentials. Deep sleep is available from the UI and wakes on GPIO 14 (active-low); verify the exact board's RTC pin/wake behavior before sealing the mask. Battery percentage remains an estimate even after divider calibration. Verify all safety thresholds and sensor calibrations on the assembled hardware.

## Known limitations

- HTTP (including OTA upload) is plaintext; there is no TLS anywhere. Trusted-LAN use only.
- The pixel face upload/`/face` endpoints are not authenticated.
- MQTT status/config are plaintext (no TLS), discovery `select` covers only modes 0-8 by name, and there is no MQTT availability/LWT topic.
- The `/scroll` `speed` parameter is accepted but unused (fixed 120 ms step).
- Diagnostics do not yet include reset reason, free heap, RSSI, IP address, or explicit OTA state — see [TROUBLESHOOTING.md](TROUBLESHOOTING.md).
- Battery percentage is a linear 4.4-5.6 V estimate, not a fuel gauge.
- No LICENSE file in the repository. TODO: add one.
