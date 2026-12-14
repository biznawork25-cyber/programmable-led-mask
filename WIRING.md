# Wiring and Electrical Notes

## ESP32 connections

| Signal | ESP32 DevKit pin | Notes |
| --- | --- | --- |
| WS2812B data | GPIO 13 | Use a 330-470 ohm series resistor near the first LED. A 74AHCT125/74HCT245 level shifter is recommended (see below). |
| Mode/reset button | GPIO 14 to GND | Internal pull-up enabled. Short press cycles expressions; hold 8 seconds for factory reset. Doubles as the deep-sleep wake source. |
| KY-037 analog output (AO) | GPIO 34 | ADC1 input, **input-only** pin. Power the module from 3.3 V; do not allow AO above 3.3 V. |
| KY-037 digital output (DO) | GPIO 27 | Optional digital fallback when `USE_ANALOG_SOUND` is set false. GPIO 27 is also an ADC2 pin; use it as digital DO only, never for analog reads while Wi-Fi is on. |
| IR receiver signal | GPIO 26 | Optional 38 kHz NEC receiver; power from 3.3 V and share ground. NEC protocol only. IRremote and FastLED both use hardware timers/RMT resources — if you add or change drivers and IR stops decoding, check for resource conflicts. A 100 nF decoupling capacitor across the receiver's VCC/GND is recommended. |
| Battery divider midpoint | GPIO 35 | ADC1 input, **input-only** pin. Use two 100 kOhm resistors. Add a 100 nF capacitor from GPIO 35 to GND to stabilize ADC readings. |
| MPU-6500 SDA | GPIO 21 | I2C SDA. |
| MPU-6500 SCL | GPIO 22 | I2C SCL. |
| Diagnostic LED | GPIO 2 | Onboard LED on many DevKit boards; polarity/availability varies by board. GPIO 2 is a strapping pin — do not hold it low at reset. |

### Pin constraints summary

| Pin | Constraint |
| --- | --- |
| GPIO 34 | Input-only, ADC1. Analog microphone AO. Never drive it. |
| GPIO 35 | Input-only, ADC1. Battery divider. Never drive it. |
| GPIO 27 | ADC2-capable; used as digital DO only. ADC2 readings are unusable while Wi-Fi is active. |
| GPIO 2 | Strapping pin; must float/high at boot. Used for status LED output. |
| GPIO 14 | Button input with pull-up; RTC-capable, used as deep-sleep wake source (`ext0`, active-low). |
| GPIO 26 | IR receiver input (IRremote). |
| GPIO 13 | LED data output (FastLED). |

## Optional IR remote

Connect a 38 kHz NEC receiver module output to GPIO 26, VCC to 3.3 V, and GND to common ground. The IR receiver is optional; the existing button and phone UI remain available without it. The firmware decodes NEC only (`IrReceiver.decode()`, protocol `NEC`, repeat frames ignored).

Remote key mapping (by remote button; the numbers on the remote do not equal firmware mode indices):

| Remote key | NEC command byte | Action |
| --- | --- | --- |
| Power | `0xA2` | Toggle display on/off |
| 0 | `0x68` | Mode 0 Friendly |
| 1 | `0x30` | Mode 1 Angry |
| 2 | `0x18` | Mode 6 Happy |
| 3 | `0x7A` | Mode 7 Sad |
| 4 | `0x10` | Mode 3 Neon pulse |
| 5 | `0x38` | Mode 5 Spectrum |
| 6 | `0x5A` | Mode 2 Scanner |
| 7 | `0x42` | Mode 8 Dead |
| 8 | `0x4A` | Mode 4 Spooky |
| EQ | `0x98` | Next mode (wraps through all 14) |
| VOL- | `0xA8` | Previous mode |

Other NEC keys are ignored. TODO: no remote keys are mapped to modes 9-13 (Matrix rain, Heartbeat, Skeleton, Holiday, Party); use the button, web UI, or MQTT instead.

## Battery monitor divider

Connect battery positive to a 100 kOhm resistor, the resistor's other end to GPIO 35, and a second 100 kOhm resistor from GPIO 35 to common ground. The ADC sees half the pack voltage: a 4.4-5.6 V battery becomes about 2.2-2.8 V. Firmware multiplies the measured pin voltage by 2.0 (`BATTERY_DIVIDER_RATIO`). Use 1% resistors if available and verify the actual divider voltage with a meter before connecting the ESP32.

ADC guidance:

- Add a 100 nF ceramic capacitor from GPIO 35 to GND, close to the ESP32, to steady the sample.
- The firmware reads with `analogReadMilliVolts()` (calibrated millivolts, 12-bit resolution set in `setup()`), so no manual attenuation constant is needed; TODO: confirm the default 11 dB attenuation is in effect on the chosen core version (full-scale about 3.3 V, matching the halved pack voltage).
- Firmware additionally smooths readings (75/25 exponential) and rejects samples outside 2.5-7.0 V as invalid.
- GPIO 35 is input-only ADC1; never connect anything that drives it.

The displayed percentage is a rough linear estimate from 4.4 V (`BATTERY_EMPTY_V`, empty warning region) to 5.6 V (`BATTERY_FULL_V`, freshly charged pack), not a chemistry-aware state-of-charge measurement. NiMH voltage is relatively flat over much of its discharge curve. Battery warning starts below 4.6 V; below 4.4 V the LED brightness is clamped to 12/255. Wi-Fi remains active so diagnostics stay available. All thresholds assume a 4-cell NiMH pack.

For divider calibration, measure the connected pack with a multimeter while the mask is powered under a representative load. Enter that measured pack voltage in the phone dashboard and select **Calibrate divider**. The correction factor is stored in NVS and clamped to 0.5-1.5 to avoid extreme readings. Recalibrate if the divider resistors or wiring change. This corrects ADC/divider scale only; it does not turn the displayed percentage into a precise NiMH fuel gauge.

## KY-037 microphone wiring

- Power the module from **3.3 V** so AO can never exceed the ESP32 ADC input range. Never feed the AO into a 5 V-powered input path.
- Keep the AO wire to GPIO 34 short (a few cm) to limit noise pickup.
- Add a 10 uF + 100 nF decoupling pair near the sensor's VCC/GND and route sensor ground back to a single common-ground point (star ground) rather than daisy-chaining through the LED chain.
- Tune `MIC_NOISE_GATE` (default 28, range 0-1500) and `MIC_FULL_SCALE` (default 320, range 50-4095) for your module and environment via the web UI Tuning section.
- In the default analog mode (`USE_ANALOG_SOUND = true`) DO is not read and GPIO 27 can remain disconnected. In digital-fallback mode (`USE_ANALOG_SOUND = false`), DO to GPIO 27; most KY-037 boards pull DO **low** on trigger (`SOUND_ACTIVE_LEVEL = LOW` — flip the constant if your board is active-high).
- A rail-stuck AO (at/near 0 or 4095 for 1+ second) sets `soundFault`; the firmware then uses DO, or shows a breathing mouth if DO is also quiet.

## Level shifter (74AHCT125 / 74HCT245)

- Power the shifter from the **5 V** LED rail, not 3.3 V; share ground with the ESP32.
- 74AHCT125: tie /OE of the used channel low (output enabled). 74HCT245: tie DIR high and /OE low for A->B direction.
- Tie unused inputs to a defined level (GND or VCC via a resistor); do not leave CMOS inputs floating.
- Add a 100 nF decoupling capacitor across the shifter's VCC/GND.
- Keep the 330-470 ohm series resistor on the data line between the shifter output and the first LED's DIN.
- All grounds (ESP32, shifter, LED supply, sensors) must be common.

## LED power and grounding

The complete chain is 136 WS2812B pixels: left matrix indices 0-63, right matrix 64-127, mouth 128-135. The eye mapping assumes row-major wiring. Join ESP32, sensors, regulator, and LED supply grounds.

Do not power the LED chain from an ESP32 GPIO or 3.3 V pin. Four AA NiMH cells need a properly rated regulated 5 V boost supply for this application. Use a converter rated for at least 2 A with suitable wiring and thermal margin; 3 A or more is preferable when measured LED load calls for it. Brightness limiting does not replace current-capable power hardware.

### Power budget (estimates)

WS2812B datasheet maximum is approximately 60 mA per pixel at full white; brightness scaling is treated as linear. **These are calculated estimates, not measurements — TODO: measure the assembled mask.**

| Segment | Pixels | Full white (60 mA/px) | At 70/255 brightness cap (~27.5%) |
| --- | ---: | ---: | ---: |
| Left eye | 64 | ~3.8 A | ~1.1 A |
| Right eye | 64 | ~3.8 A | ~1.1 A |
| Mouth | 8 | ~0.5 A | ~0.13 A |
| **Total** | **136** | **~8.2 A** | **~2.3 A** |

Guidance:

- Use a regulated 5 V supply rated above the worst case you will actually hit, with margin (3 A+ for the capped firmware; plan the wiring for more).
- Include a fuse in the LED supply positive lead sized to the wiring (TODO: pick a specific fuse rating after measuring; a 3-4 A fast-blow fuse is a common starting point for a 2-3 A load — verify).
- Use wire gauge appropriate for the current; keep LED 5 V/GND runs short and thick.
- Inject power at the start of the chain (and consider injecting at the second matrix if you see color droop toward the end).
- Place a 1000-2200 uF electrolytic capacitor rated **10 V or 16 V** (not 6.3 V) across 5 V/GND close to the LED chain input.
- Keep the 330-470 ohm resistor in series with data. A 5 V WS2812B data threshold may not reliably accept 3.3 V ESP32 data, so use the 5 V AHCT/HCT level shifter described above.
- A fresh 4-cell NiMH pack can exceed 5.3 V open-circuit; WS2812B absolute maximum VDD is about 5.3 V+ per datasheet tolerance — check your cell voltages fresh off the charger and do not connect a just-charged pack directly if it measures above the LED rating. The battery thresholds in firmware assume a 4-cell NiMH.

### NiMH battery safety (strengthened)

- A fresh 4-cell NiMH pack can exceed 5.3 V. Verify against the WS2812B and ESP32 input ratings before connecting; use a regulator if in doubt.
- **Never charge batteries while the mask is worn or powered on.**
- Use only a charger designed for NiMH cells and the pack's configuration.
- Firmware battery thresholds (4.6 V warning, 4.4 V critical, 4.4-5.6 V percentage range) assume a 4-cell NiMH pack. Do not reuse them with Li-ion/LiPo without recomputing everything.
- Test the regulator and mask off-face first. Check for hot wiring, regulator heating, and direct LED exposure to the eyes.
- Include a fuse and ideally reverse-polarity protection on the supply input.
- Keep the ESP32 brownout detector enabled; fix supply sag rather than lowering its protection threshold. A task watchdog reboots the MCU if the main loop stops responding.

## Deep sleep

The web UI / Flutter app can request deep sleep. On request the firmware clears the LEDs, turns off the status LED, enables `ext0` wakeup on GPIO 14 (active-low, i.e., press the button to wake), and enters deep sleep. While asleep the Wi-Fi AP and STA are off (the radio does not run in deep sleep), so no web/MQTT/OTA access is possible. On wake the MCU reboots and re-runs `setup()` (Wi-Fi, sensors, NVS all re-initialize; saved settings load from NVS).

- TODO: the firmware does not explicitly configure an RTC pull-up on GPIO 14 for the sleep state; the button to GND plus the internal pull-up is relied on while awake. If the pin floats during sleep and causes spurious wakes, add an external pull-up resistor (e.g. 10 kOhm to 3.3 V) — verify wake behavior on your board before sealing the mask.
- Deep-sleep current depends on the board's regulator and USB chip; TODO: measure the assembled board's sleep drain.

## Assembly map

```text
4xAA NiMH -> fuse -> regulated 5 V boost -> LED +5 V
                                        +-> ESP32 5 V/VIN (only if board/regulator ratings permit)
Battery + -- 100k --+-- 100nF -- GPIO 35
                   +-- 100k -- common GND
ESP32 GPIO 13 -> 330-470R -> AHCT/HCT level shifter -> WS2812B DIN
ESP32 GPIO 14 <-> momentary button <-> GND
KY-037 VCC -> 3.3 V; AO -> GPIO 34; DO -> GPIO 27 only for digital fallback
MPU-6500 VCC -> 3.3 V; SDA -> GPIO 21; SCL -> GPIO 22
IR receiver VCC -> 3.3 V; signal -> GPIO 26; 100 nF decoupling
1000-2200 uF (>=10 V) cap across LED 5 V/GND near chain input
All grounds tied together
```

Confirm the DevKit's power input path before connecting its VIN/5V pin to the boost output. Never connect two independently regulated 5 V sources together.
