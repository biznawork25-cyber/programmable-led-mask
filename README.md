# Programmable LED Halloween Mask

ESP32 DevKit firmware for two 8x8 WS2812B eyes and an 8-pixel mouth strip. It provides six expressions, analog sound response, MPU-6500 tilt override, battery diagnostics, phone controls, OTA updates, and saved presets.

![ESP32 CI](https://github.com/biznawork25-cyber/programmable-led-mask/actions/workflows/ci.yml/badge.svg)

See [WIRING.md](WIRING.md) for electrical safety and pin-level assembly, and [BOM.md](BOM.md) for the full parts list.

## Hardware and wiring

| Part | Connection |
| --- | --- |
| WS2812B data input | ESP32 GPIO 13, through a 330-470 ohm series resistor |
| Mode button | GPIO 14 to GND; firmware uses `INPUT_PULLUP` |
| KY-037 analog output (AO) | GPIO 34 (ADC1 input); power the sensor from 3.3 V so AO cannot exceed ESP32 limits |
| KY-037 digital output (DO), optional | GPIO 27 only when analog sound is disabled in the sketch |
| Battery divider midpoint | GPIO 35 through a 100 kOhm / 100 kOhm divider |
| MPU-6500 SDA | GPIO 21 |
| MPU-6500 SCL | GPIO 22 |
| Onboard diagnostic LED | GPIO 2 on boards that expose it |
| Grounds | ESP32, LED supply, and sensor grounds connected together |

LED order expected by the sketch is left eye `0-63`, right eye `64-127`, and mouth `128-135`. The eye renderer assumes each matrix is row-major, left-to-right and top-to-bottom. Change `eyeLedIndex()` if your matrix is wired serpentine or rotated.

The quoted parts list has one 8x8 matrix, while this build needs two. It also needs a regulated 5 V LED supply capable of the actual load, a 1000 uF (or larger, 6.3 V minimum) capacitor across LED 5 V/GND near the strip, and the series data resistor. A 74AHCT125/74HCT245 level shifter is recommended between the ESP32's 3.3 V data output and 5 V WS2812B input. Use a common ground. Do not power the LED chain from an ESP32 GPIO or its 3.3 V pin.

A four-cell NiMH holder is nominally 4.8 V and may sag under LED load; it is not a regulated 5 V source. Use a suitable 5 V boost/regulator and verify its current rating, or use a regulated USB power bank. The firmware limits FastLED brightness to 70/255, but that is not a substitute for correctly rated power wiring. Test the mask off your face first, check for heat, and keep LEDs from shining directly into the eyes.

## Features and hardware notes

- Button cycles nine expressions: Friendly, Angry, Scanner, Neon Pulse, Spooky, Spectrum, Happy, Sad, and Dead. Mode and brightness are saved in ESP32 nonvolatile storage and restored after reboot.
- An optional NEC IR remote on GPIO 26 can power the display on/off, select expressions by number, and cycle modes. The IR receiver is not required for normal operation; see `WIRING.md` for the key map.
- Hold the mode button for eight seconds to restore settings to defaults. Temporary tilt glitches are only an output overlay; they do not alter the selected mode.
- Sound amplitude is sampled from KY-037 AO on GPIO 34 and drives the mouth bar. Adjust `MIC_NOISE_GATE` and `MIC_FULL_SCALE` in the sketch for the microphone and environment. The default analog mode does not read DO, so GPIO 27 can remain disconnected. To use digital-trigger fallback instead, set `USE_ANALOG_SOUND` to `false` and wire DO to GPIO 27. Never apply more than 3.3 V to ESP32 GPIO 34; power the sensor from 3.3 V or use a suitable divider if its AO can exceed that.
- The analog microphone path tracks a slow baseline and a fast-attack/slow-release envelope. A rail-stuck AO is reported and falls back to DO, then a soft breathing mouth if no sound is detected.
- Battery voltage uses GPIO 35 with a 100 kOhm/100 kOhm divider. Enter a multimeter reading in the dashboard to calibrate the divider scale. The displayed percentage is still only a rough NiMH estimate, not a chemistry-aware fuel gauge. Below 4.6 V the mouth flashes orange; below 4.4 V brightness is clamped while Wi-Fi remains available.
- The MPU-6500 is read directly over I2C. Roll is derived from accelerometer gravity, with a 35 degree trigger and 20 degree release threshold. Gyroscope readings are not required for static tilt detection. Sensor mounting orientation may require changing the roll calculation.
- Tap **Calibrate upright** after donning the mask to store the current roll as neutral. The web controls also tune brightness cap, tilt trigger/hysteresis, microphone gate/scale, blink interval, and current mode color. Five save/load preset slots are available.
- The pixel editor saves a 128-pixel RGB face (two 8x8 eyes) to NVS; it overlays the animated eyes while leaving the mouth reactive. A `.txt`/`.hex` upload can also provide exactly 128 six-digit RGB values (commas and whitespace allowed). Choose **Use animated eyes** to return to the expression renderer.
- The mask always starts its own Wi-Fi AP, so controls remain available even when STA credentials fail. Up to three optional networks can be configured for mDNS and ArduinoOTA. A captive DNS redirect points phone browsers to the control page; it does not provide internet access.
- Live diagnostics use WebSocket at about 5 Hz and show battery, sound, roll, FPS, firmware version, uptime, and Wi-Fi state. HTTP routes use ESPAsyncWebServer so file transfers do not require synchronous `handleClient()` polling. `http://halloweenmask.local` is advertised with mDNS.
- PlatformIO OTA and authenticated browser firmware upload are available. The HTTP upload login is `admin`; set a unique OTA password in local secrets before using it. Hold the button eight seconds for a factory reset.
- Optional MQTT publishes JSON status to `programmable-led-mask/status` and accepts `mode:<0-8>`, `brightness:<1-70>`, `power:on`, or `power:off` on `programmable-led-mask/command`. Home Assistant MQTT discovery creates battery, sound, roll, FPS, firmware, expression, brightness, and display-power entities. Set `MQTT_HOST` and credentials in local `secrets.h`; discovery is disabled with MQTT when the host is empty. The broker must be reachable over a configured STA network.
- Battery divider calibration uses a multimeter reading entered in the dashboard and stores a bounded scale correction in NVS. It calibrates the measurement, not NiMH state-of-charge chemistry.
- A task watchdog reboots the MCU if the main loop stops making progress. The hardware brownout detector remains enabled; correct supply sag instead of disabling it.
- GPIO 2 status LED: solid with a STA connection, slow blink in AP-only mode, fast blink when IMU or mic diagnostics report a fault. Board LED polarity/availability varies.
- Auto-cycle rotates expressions at a saved interval (5-120 seconds), pausing while the display is off or a tilt glitch is active. Manual selection and presets remain available.
- Night mode applies an additional output cap without raising the configured brightness ceiling. The Flutter companion app exposes both controls under Settings > Automation.
- Status reports firmware `release` (1.4.0), boot count, auto-cycle, and night-mode state while keeping the legacy `version` field for compatibility.

## Arduino IDE

1. Copy `firmware/programmable_led_mask/secrets.h.example` to `firmware/programmable_led_mask/secrets.h` and set unique AP/OTA passwords. `secrets.h` is ignored by Git.
2. Open the `firmware/programmable_led_mask` folder as the sketch; its `.ino` file and folder already have matching names.
3. Install **FastLED**, **ESPAsyncWebServer**, **AsyncTCP**, **WebSockets**, **PubSubClient**, and **IRremote** through Library Manager. (PlatformIO installs them automatically.)
4. Install the Espressif ESP32 board package and select an ESP32 Dev Module board and the correct serial port.
5. Open `firmware/programmable_led_mask/programmable_led_mask.ino`, select an OTA-capable 4 MB partition scheme matching `partitions.csv`, then compile and upload. The Arduino IDE's default partition scheme may not have room for OTA.
6. Open Serial Monitor at 115200 baud. Join the AP name in `secrets.h` and visit `http://192.168.4.1` or `http://halloweenmask.local`.

Never commit `secrets.h`. If it is absent, firmware uses placeholder AP/OTA passwords; replace them before use. iOS may report that the mask network has no internet; remain connected to it to use controls.

## PlatformIO build

With PlatformIO installed, run:

```sh
pio run
pio device monitor -b 115200
```

The build target is `esp32dev` with a custom 4 MB dual-OTA partition table in `partitions.csv`; the generated firmware is `.pio/build/esp32dev/firmware.bin`. OTA on the local network uses `halloweenmask.local`; the OTA password is configured in `secrets.h`. Use PlatformIO for the custom partition layout; Arduino IDE users must select/build with an equivalent OTA-capable partition table before expecting OTA to work.
PlatformIO uses `platformio_src/main.cpp` as its entry point; the Arduino IDE opens only the matching `.ino` sketch in `firmware/programmable_led_mask`.

## GitHub releases

The workflow at `.github/workflows/ci.yml` builds on pushes and pull requests. `.github/workflows/release.yml` builds and attaches firmware to a GitHub Release when a version tag such as `v1.3.0` is pushed.

## Hardware-dependent and future integrations

An external antenna requires a specific ESP32 module with an antenna connector and RF-path selection; many DevKit boards do not support it. MQTT/Home Assistant needs a reachable broker and credentials. Deep sleep is available from the UI and wakes on GPIO 14; verify the exact board's RTC pin/wake behavior before sealing the mask. Battery percentage remains an estimate even after divider calibration. Verify all safety thresholds and sensor calibrations on the assembled hardware.
