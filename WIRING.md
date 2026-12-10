# Wiring and Electrical Notes

## ESP32 connections

| Signal | ESP32 DevKit pin | Notes |
| --- | --- | --- |
| WS2812B data | GPIO 13 | Use a 330-470 ohm series resistor near the first LED. A 74AHCT125/74HCT245 level shifter is recommended. |
| Mode/reset button | GPIO 14 to GND | Internal pull-up enabled. Short press cycles expressions; hold 8 seconds for factory reset. |
| KY-037 analog output (AO) | GPIO 34 | ADC1 input. Power the module from 3.3 V; do not allow AO above 3.3 V. |
| KY-037 digital output (DO) | GPIO 27 | Optional digital fallback when `USE_ANALOG_SOUND` is set false. |
| Battery divider midpoint | GPIO 35 | ADC1 input. Use two 100 kOhm resistors. |
| MPU-6500 SDA | GPIO 21 | I2C SDA. |
| MPU-6500 SCL | GPIO 22 | I2C SCL. |
| Diagnostic LED | GPIO 2 | Onboard LED on many DevKit boards; polarity/availability varies by board. |
| IR receiver signal | GPIO 26 | Optional 38 kHz NEC receiver module; power it from 3.3 V and share ground. |

GPIO 2 is solid when a station network is connected, slow blinking while operating from the mask AP only, and fast blinking for an IMU or microphone fault. The LED is optional; the board's built-in LED polarity varies. Hold the GPIO 14 button for eight seconds to clear firmware preferences and reboot.

## Optional IR remote

Connect a 38 kHz NEC receiver module output to GPIO 26, VCC to 3.3 V, and GND to common ground. The IR receiver is optional; the existing button and phone UI remain available without it. NEC remote key mapping: Power toggles LEDs, 0 Friendly, 1 Angry, 2 Happy, 3 Sad, 4 Neon Pulse, 5 Spectrum, 6 Scanner, 7 Dead, 8 Spooky, EQ cycles forward, and VOL- cycles backward. Other NEC keys are ignored.

## Battery monitor divider

Connect battery positive to a 100 kOhm resistor, the resistor's other end to GPIO 35, and a second 100 kOhm resistor from GPIO 35 to common ground. The ADC sees half the pack voltage: a 4.4-5.6 V battery becomes about 2.2-2.8 V. Firmware multiplies the measured pin voltage by 2.0. Use 1% resistors if available and verify the actual divider voltage with a meter before connecting the ESP32.

The displayed percentage is a rough linear estimate from 4.4 V (empty warning region) to 5.6 V (freshly charged pack), not a chemistry-aware state-of-charge measurement. NiMH voltage is relatively flat over much of its discharge curve. Battery warning starts below 4.6 V; below 4.4 V the LED brightness is clamped to 12/255. Wi-Fi remains active so diagnostics stay available.

For divider calibration, measure the pack at GPIO 35's corresponding battery terminals with a multimeter while the mask is powered under a representative load. Enter that measured pack voltage in the phone dashboard and select **Calibrate divider**. The correction factor is stored in NVS and clamped to avoid extreme readings. Recalibrate if the divider resistors or wiring change. This corrects ADC/divider scale only; it does not turn the displayed percentage into a precise NiMH fuel gauge.

## LED power and grounding

The complete chain is 136 WS2812B pixels: left matrix indices 0-63, right matrix 64-127, mouth 128-135. The eye mapping assumes row-major wiring. Join ESP32, sensors, regulator, and LED supply grounds.

Do not power the LED chain from an ESP32 GPIO or 3.3 V pin. Four AA NiMH cells need a properly rated regulated 5 V boost supply for this application. Use a converter rated for at least 2 A with suitable wiring and thermal margin; 3 A or more is preferable when measured LED load calls for it. Brightness limiting does not replace current-capable power hardware.

Place a 1000 uF or larger capacitor (6.3 V minimum) across 5 V/GND close to the LED chain input. Keep the 330-470 ohm resistor in series with data. A 5 V WS2812B data threshold may not reliably accept 3.3 V ESP32 data, so use a 5 V AHCT/HCT level shifter. Power the shifter from 5 V and share ground.

Test the regulator and mask off-face first. Check for hot wiring, regulator heating, and direct LED exposure to the eyes. Keep the ESP32 brownout detector enabled; fix supply sag rather than lowering its protection threshold. A task watchdog reboots the MCU if the main loop stops responding. The UI can request deep sleep; GPIO 14 is configured as the active-low wake source on supported ESP32 DevKit boards.

## Assembly map

```text
4xAA NiMH -> regulated 5 V boost -> LED +5 V
                               +-> ESP32 5 V/VIN (only if board/regulator ratings permit)
Battery + -- 100k --+-- GPIO 35
                   +-- 100k -- common GND
ESP32 GPIO 13 -> 330-470R -> AHCT/HCT level shifter -> WS2812B DIN
ESP32 GPIO 14 <-> momentary button <-> GND
KY-037 VCC -> 3.3 V; AO -> GPIO 34; DO -> GPIO 27 only for digital fallback
MPU-6500 VCC -> 3.3 V; SDA -> GPIO 21; SCL -> GPIO 22
All grounds tied together
```

Confirm the DevKit's power input path before connecting its VIN/5V pin to the boost output. Never connect two independently regulated 5 V sources together.
