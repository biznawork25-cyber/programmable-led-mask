# User Guide

Everyday operation of the mask. For electrical assembly see [WIRING.md](WIRING.md); for the raw HTTP/MQTT interfaces see [API.md](API.md).

## Powering on and connecting

1. Power the mask. The ESP32 starts its own Wi-Fi AP (name and password from `secrets.h`, default SSID `HalloweenMask`).
2. Join that network from your phone. iOS/Android will warn there is no internet — stay on the network anyway.
3. Open `http://192.168.4.1` (usually auto-opens via captive DNS redirect) or `http://halloweenmask.local` when the mask is also joined to your home network.
4. The Flutter companion app (`apps/led_mask_controller`) uses the same API and can connect to the AP IP or a STA-network address.

The status LED on GPIO 2: solid = connected to a home network (STA); slow blink = mask AP only; fast blink = IMU or microphone fault.

## Expressions and modes

The mask has 14 modes (index 0-13): Friendly, Angry, Scanner, Neon pulse, Spooky, Spectrum, Happy, Sad, Dead, Matrix rain, Heartbeat, Skeleton, Holiday, Party. See the mode table in [README.md](README.md).

- **Short press** of the mode button: next mode (wraps around 13 -> 0).
- **Web UI**: tap a mode button.
- **IR remote** (optional): number keys map to specific modes (mapping differs from the numeric index — see [WIRING.md](WIRING.md)); EQ = next, VOL- = previous, Power = display on/off.
- **MQTT**: publish `mode:<0-13>` to `programmable-led-mask/command`.
- **Gesture control** (optional toggle in web UI): tilt head right >25 degrees for next mode, left for previous, with 800 ms debounce.

The selected mode, brightness, and most tuning values are saved to NVS and restored after reboot or deep sleep.

## Brightness, night mode, auto-cycle

- **Brightness**: slider, 1 up to the brightness ceiling (hard limit 70/255, default 45).
- **Brightness ceiling** (`cap`): output limit for the whole mask; lowering it never raises anything.
- **Night mode**: adds a second, lower cap (default 12/255) on top of the ceiling — for dark rooms. Toggle under Settings > Automation in the Flutter app, or the web settings endpoint.
- **Auto-cycle**: rotates to the next mode at the configured interval (5-120 seconds; default 15 s, default off). Pauses while the display is off or while a tilt glitch overlay is active.

## Button gestures

| Gesture | Action |
| --- | --- |
| Short press (< 8 s) | Next mode |
| Hold 8 seconds | **Factory reset**: clears all NVS preferences and reboots with sketch/`secrets.h` defaults |

Debounce is 35 ms. The 8-second hold clears *stored* settings (mode, brightness, caps, tuning, presets, saved face, calibration). It does not change compiled-in settings — `secrets.h` credentials, pin assignments, and mode definitions are unaffected. **No gesture triggers deep sleep**; deep sleep is only requested from the web UI or app.

## Tilt behavior

- If the head rolls beyond the trigger angle (default 35 degrees), a glitch overlay (red/white random pixels) replaces the normal rendering until roll returns under the release angle (default 20 degrees).
- The overlay is temporary: it does not change the selected mode or any setting.
- Tap **Calibrate upright** while wearing the mask, head level, to store the current roll as neutral.

## Sound response

The mouth bar tracks the KY-037 amplitude envelope. If nothing reacts: raise mic sensitivity (lower the noise gate), check the gate/full-scale sliders in Tuning, and see [TROUBLESHOOTING.md](TROUBLESHOOTING.md) for the mic-fault fallback behavior.

## Pixel face editor

- Tap pixels on the two 8x8 grids, pick a brush color, then **Save face**. The static face overlays both eyes; the mouth stays sound-reactive.
- **Use animated eyes** returns to the expression renderer.
- **Upload RGB text**: a `.txt`/`.hex` file containing exactly 128 six-digit RGB values (768 hex digits); commas, spaces, tabs, and newlines are allowed. Max upload size is 1024 bytes. This endpoint is not authenticated — see [SECURITY.md](SECURITY.md).
- The face is stored in NVS and survives reboots.

## Scrolling text

- Type a message (up to 120 characters), pick a color, and **Send text**. Text scrolls across both eyes using the built-in 5x7 ASCII font; the `speed` value is accepted but the firmware currently scrolls at a fixed 120 ms step.
- **Stop scrolling** disables it. Scrolling renders on top of the current mode.

## Presets

Five slots. **Save** records the current mode, brightness, brightness ceiling, and current mode's custom color. **Load** restores them. Empty slots return "Preset is empty". Presets live in NVS (keys `p<1-5>*`, see [CONFIG.md](CONFIG.md)) and survive reboots.

## Display power, reboot, deep sleep

- **Turn LEDs off/on**: display power toggle (state is saved).
- **Reboot**: restarts the ESP32; settings reload from NVS.
- **Deep sleep**: powers everything down; press the mode button (GPIO 14) to wake. Wi-Fi is off while asleep. See [WIRING.md](WIRING.md) for wake-pull-up caveats.

## Battery

- The dashboard shows pack voltage and a linear percentage estimate (4.4 V = 0%, 5.6 V = 100%) for a 4-cell NiMH pack.
- Below 4.6 V the mouth flashes orange. Below 4.4 V brightness is clamped to 12/255; Wi-Fi stays available.
- **Calibrate divider**: measure the pack with a multimeter under load, enter the reading, tap the button. Scale correction is clamped to 0.5-1.5 and stored in NVS.

## Firmware update

- **Browser**: upload a `.bin` on the Firmware update card. Login is `admin`, password is the OTA password from `secrets.h`. Plaintext HTTP — trusted LAN only.
- **PlatformIO OTA**: `pio run -t upload --upload-port halloweenmask.local` (or the device IP) with the OTA password configured.

## Pre-wear checklist

See the full checklist in [TESTING.md](TESTING.md). Minimum: thermal test off-face, eye-diffusion check, fuse present, battery thresholds verified, tilt and sound calibrated.
