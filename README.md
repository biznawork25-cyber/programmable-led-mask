# Programmable LED Halloween Mask

ESP32 DevKit firmware for two 8x8 WS2812B eyes and an 8-pixel mouth strip. It provides four expressions, a sound-triggered mouth animation, an MPU-6500 tilt glitch, and a phone control page hosted directly by the ESP32.

## Hardware and wiring

| Part | Connection |
| --- | --- |
| WS2812B data input | ESP32 GPIO 13, through a 330-470 ohm series resistor |
| Mode button | GPIO 14 to GND; firmware uses `INPUT_PULLUP` |
| KY-037 analog output (AO) | GPIO 34 (ADC1 input); power the sensor from 3.3 V so AO cannot exceed ESP32 limits |
| KY-037 digital output (DO), optional | GPIO 27 only when analog sound is disabled in the sketch |
| MPU-6500 SDA | GPIO 21 |
| MPU-6500 SCL | GPIO 22 |
| Grounds | ESP32, LED supply, and sensor grounds connected together |

LED order expected by the sketch is left eye `0-63`, right eye `64-127`, and mouth `128-135`. The eye renderer assumes each matrix is row-major, left-to-right and top-to-bottom. Change `eyeLedIndex()` if your matrix is wired serpentine or rotated.

The quoted parts list has one 8x8 matrix, while this build needs two. It also needs a regulated 5 V LED supply capable of the actual load, a 1000 uF (or larger, 6.3 V minimum) capacitor across LED 5 V/GND near the strip, and the series data resistor. A 74AHCT125/74HCT245 level shifter is recommended between the ESP32's 3.3 V data output and 5 V WS2812B input. Use a common ground. Do not power the LED chain from an ESP32 GPIO or its 3.3 V pin.

A four-cell NiMH holder is nominally 4.8 V and may sag under LED load; it is not a regulated 5 V source. Use a suitable 5 V boost/regulator and verify its current rating, or use a regulated USB power bank. The firmware limits FastLED brightness to 70/255, but that is not a substitute for correctly rated power wiring. Test the mask off your face first, check for heat, and keep LEDs from shining directly into the eyes.

## Features and hardware notes

- Button cycles six expressions: Friendly, Angry, Scanner, Neon Pulse, Spooky, and Spectrum. Mode and brightness are saved in ESP32 nonvolatile storage and restored after reboot.
- Sound amplitude is sampled from KY-037 AO on GPIO 34 and drives the mouth bar. Adjust `MIC_NOISE_GATE` and `MIC_FULL_SCALE` in the sketch for the microphone and environment. The default analog mode does not read DO, so GPIO 27 can remain disconnected. To use digital-trigger fallback instead, set `USE_ANALOG_SOUND` to `false` and wire DO to GPIO 27. Never apply more than 3.3 V to ESP32 GPIO 34; power the sensor from 3.3 V or use a suitable divider if its AO can exceed that.
- The MPU-6500 is read directly over I2C. Roll is derived from accelerometer gravity, with a 35 degree trigger and 20 degree release threshold. Gyroscope readings are not required for static tilt detection. Sensor mounting orientation may require changing the roll calculation.
- The Wi-Fi access point works with iOS and Android browsers; it does not provide internet access.

## Arduino IDE

1. Open the `firmware/programmable_led_mask` folder as the sketch; its `.ino` file and folder already have matching names.
2. Install the **FastLED** library through Library Manager.
3. Install the Espressif ESP32 board package and select an ESP32 Dev Module board and the correct serial port.
4. Open `firmware/programmable_led_mask/programmable_led_mask.ino`, edit the Wi-Fi password near the top of the sketch, then compile and upload.
5. Open Serial Monitor at 115200 baud. Join the `LED-Mask-Control` Wi-Fi network using the password you set, then visit `http://192.168.4.1` from the phone browser.

The default password in the source is a placeholder. Change it before use. iOS may report that the mask network has no internet; remain connected to it to use the controls.

## PlatformIO build

With PlatformIO installed, run:

```sh
pio run
pio device monitor -b 115200
```

The build target is `esp32dev`; the generated firmware is `.pio/build/esp32dev/firmware.bin`.
PlatformIO uses `firmware/programmable_led_mask/main.cpp` as its entry point; the Arduino IDE uses the matching `.ino` sketch in the same folder.

## GitHub releases

The workflow at `.github/workflows/release.yml` builds the ESP32 firmware and attaches `programmable-led-mask-esp32.bin` to a GitHub Release when a version tag such as `v1.0.0` is pushed. After creating a GitHub repository and pushing this project, create and push a tag to publish a release.
