# Troubleshooting

## Built-in diagnostics

- **Serial monitor** (115200 baud): boot messages, MPU-6500 detection result, factory-reset notices, watchdog/update errors.
- **WebSocket status** (~5 Hz) and `GET /status`: mode, brightness, cap, sound level, `soundFault`, `imu`, roll, `glitch`, battery voltage/percent/scale, tilt thresholds, mic tuning, blink interval, `sta` (STA connected), `mqtt` (broker connected), FPS, uptime, `version`/`release`, auto-cycle, night mode, boot count, gesture, scroll text. Schema in [API.md](API.md).
- **Status LED (GPIO 2)**: solid = STA connected; slow blink (~700 ms toggle) = AP only; fast blink (~120 ms toggle) = IMU or microphone fault. Polarity/availability varies by board.

TODO (not currently reported by firmware; requires code changes): reset reason, free heap, Wi-Fi RSSI, IP address, explicit AP/STA mode, OTA state. Use the serial monitor and serial logs for these today.

## Power and boot problems

| Symptom | Likely cause / fix |
| --- | --- |
| Reboots when LEDs turn on (serial shows brownout) | Supply sag. Fix the cause: thicker/shorter power wires, stronger regulator, power injection at the chain. **Do not disable the brownout detector.** |
| ESP32 reboots ~5 s after the loop hangs | Task watchdog (5000 ms) triggered. Check serial output for the offending task; if you modified the sketch, look for blocking calls in `loop()`. |
| Random pixel corruption | Missing level shifter, missing series resistor, poor common ground, or data wire too long. See [WIRING.md](WIRING.md). |
| Colors wrong toward end of chain | Power injection needed at the second matrix; also verify the 1000-2200 uF capacitor is fitted. |
| Board won't power from boost converter | Check the DevKit's 5 V/VIN path and the converter's current rating; never parallel two regulators. |

## Connectivity

| Symptom | Fix |
| --- | --- |
| Can't find `halloweenmask.local` | mDNS only works when the mask and your device share a network (mask joined to your LAN via STA). On the mask AP, use `http://192.168.4.1`. |
| iOS says "no internet" on mask AP | Expected. Stay connected; the captive DNS redirect opens the control page. |
| AP not visible | Check SSID/password in `secrets.h`; the AP always starts even if STA fails. |
| STA won't connect | Verify SSID/passwords 1-3 in `secrets.h`; check the 5 s reconnect logic in serial logs; 2.4 GHz only. |
| OTA upload fails | Password must match `MASK_OTA_PASSWORD`; use `halloweenmask.local` or the device IP on a shared network; ensure the binary was built for `esp32dev` with the dual-OTA partition table. |
| MQTT shows `mqtt:false` | Requires `MQTT_HOST` set and an STA connection; broker must be reachable on that network, port 1883, no TLS. Reconnect attempts every 15 s. |

## Sensors

| Symptom | Fix |
| --- | --- |
| `imu:false`, status LED fast-blinks | MPU-6500 not detected (`0x68`/`0x69`, `WHO_AM_I` `0x70` expected) or I2C read failing. Check SDA 21 / SCL 22 wiring, pull-ups, and 3.3 V power. Tilt override is disabled; everything else keeps working. |
| Tilt triggers while upright / never triggers | Recalibrate with **Calibrate upright**; adjust trigger/hysteresis sliders; mounting orientation may require changing the roll calculation in the sketch. |
| `soundFault:true`, mouth "breathes" | Analog mic path stuck at/near rail (>1 s at ~0 or ~4095 ADC). Check AO wiring and that KY-037 is powered from 3.3 V. Firmware falls back to DO, then breathing mouth. |
| Mouth never moves | Raise mic sensitivity: lower the noise gate (default 28), or raise the module's onboard potentiometer so AO sits near mid-rail. `sound` in status should move with noise. |
| Mouth stuck at max | Lower `MIC_FULL_SCALE` (default 320) or reduce the module's gain. |

## Battery display

| Symptom | Fix |
| --- | --- |
| Battery shows "not detected" | Reading outside the accepted 2.5-7.0 V range. Check the divider (two 100 kOhm) and the 100 nF cap on GPIO 35. |
| Voltage reads ~2x off | `batteryScale` compensation: enter a multimeter reading and tap **Calibrate divider** (clamped 0.5-1.5). Recalibrate after wiring changes. |
| Percentage jumpy | NiMH is voltage-flat mid-discharge; the estimate is linear 4.4-5.6 V. Expected behavior, not a fault. |

## Resetting

- **8-second button hold** = factory reset: clears all NVS preferences and reboots to sketch/`secrets.h` defaults. (Distinguishing note: this is a full NVS clear; there is no softer "restore defaults" gesture. Compiled-in settings are never affected.)
- Presets, face, calibration, and tuning must be re-saved after a factory reset.
