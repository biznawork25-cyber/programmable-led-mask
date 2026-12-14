# API Reference

The firmware serves a control page and JSON API over **plaintext HTTP** on port 80 and a WebSocket on port 81, plus optional MQTT. Trust boundary: the mask AP (WPA2 with your `secrets.h` password) and/or your home LAN. See [SECURITY.md](SECURITY.md).

## HTTP routes

All responses are `text/plain` unless noted. Only `/update` requires authentication. Captive-portal requests to unknown paths redirect to the AP root.

| Method | Route | Auth | Parameters / payload | Description |
| --- | --- | --- | --- | --- |
| GET | `/` | none | — | Control page (HTML) |
| GET | `/status` | none | — | Full status JSON (see below) |
| GET | `/mode?value=N` | none | `N` = 0-13 | Select mode; also turns display on |
| GET | `/brightness?value=N` | none | `N` = 1..cap | Set brightness; also turns display on |
| POST | `/display` | none | optional `value=on|1` (else toggle) | Display power |
| POST | `/settings` | none | any of `cap`, `tilt`, `hysteresis`, `micGate`, `micScale`, `blink`, `color`, `batteryReference`, `autoCycle` (0/1), `cycleMs`, `night` (0/1), `nightCap` (form-encoded) | Tuning. `color` = 6-digit hex, saved for the current mode. `batteryReference` = multimeter volts (3.8-6.2, requires valid battery reading). `cycleMs` clamped 5000-120000 |
| POST | `/calibrate` | none | — | Store current roll as neutral; 503 if IMU unavailable |
| GET | `/preset?slot=1..5&action=save\|load` | none | — | Save/load preset; 404 for empty slot on load |
| POST | `/face` | none | `pixels` = exactly 768 hex digits, or `reset=1` | Save static pixel face / restore animated eyes |
| GET | `/face` | none | — | Current face as JSON `{"enabled":bool,"pixels":"<768 hex>"}` |
| POST | `/facefile` | none | multipart file `face`, max **1024 bytes** | Upload `.txt`/`.hex`: 128 six-digit RGB values; commas and whitespace allowed |
| POST | `/scroll` | none | `text` (max 120 chars, empty = stop), optional `color` (hex), optional `speed` (accepted, **currently unused**); or `clear=1` | Scrolling text |
| POST | `/gesture` | none | — | Toggle gesture control |
| POST | `/sleep` | none | — | Enter deep sleep (wake on GPIO 14 button) |
| POST | `/reboot` | none | — | Restart the ESP32 |
| POST | `/update` | Basic `admin` / OTA password | multipart file `firmware` (`.bin`) | Firmware upload; reboots on success |

`/face`, `/facefile`, `/scroll`, and all GET control routes are unauthenticated by design today; the control page is reachable by anyone on the network. See [SECURITY.md](SECURITY.md).

## Status JSON

Sent in response to `GET /status`, on each new WebSocket connection, broadcast on the WebSocket about every 200 ms (~5 Hz), and published to MQTT once per second.

Example:

```json
{
  "mode": 0,
  "brightness": 45,
  "cap": 70,
  "sound": 42,
  "display": true,
  "color": "#5aff96",
  "soundFault": false,
  "imu": true,
  "roll": 1.5,
  "glitch": false,
  "batteryReady": true,
  "battery": 4.92,
  "batteryPercent": 43,
  "batteryScale": 1.0,
  "tiltEnter": 35.0,
  "tiltExit": 20.0,
  "micGate": 28,
  "micScale": 320,
  "blink": 3600,
  "sta": true,
  "mqtt": false,
  "fps": 33,
  "uptime": 3725,
  "version": "1.5.1",
  "autoCycle": false,
  "cycleMs": 15000,
  "night": false,
  "nightCap": 12,
  "boots": 12,
  "gesture": false,
  "scrollText": "",
  "release": "1.5.1"
}
```

Field notes: `version` and `release` both carry the firmware version (`1.5.1`); `version` is kept for compatibility. `sound` is 0-255. `soundFault` means the analog microphone path detected a rail-stuck AO and fell back. `glitch` is the tilt overlay state. `boots` is a lifetime NVS boot counter.

TODO (requires firmware changes, not currently reported): reset reason, free heap, Wi-Fi RSSI, IP address, explicit AP/STA state, OTA state.

## WebSocket

`ws://<host>:81/` — server-push only; the firmware ignores client messages. On connect the server sends one status JSON, then broadcasts the same schema about every 200 ms. Clients should also poll `GET /status` every ~2 s as a fallback (the control page does).

## MQTT

Enabled when `MQTT_HOST` is non-empty in `secrets.h`; requires an STA connection. Defaults: port `1883`, **no TLS** — credentials and traffic are plaintext, so the broker must be on a trusted network reachable from the configured STA network(s).

- Client ID: `led-mask-<ESP32 efuse MAC as hex>` (unique per device).
- Reconnect attempts every 15 s; status published every 1 s.
- PubSubClient buffer is 1024 bytes; status fits comfortably.

### Topics

| Topic | Direction | Retain | Contents |
| --- | --- | --- | --- |
| `programmable-led-mask/status` | mask -> broker | no | The status JSON above, once per second |
| `programmable-led-mask/command` | broker -> mask | — | Commands below; payload max 32 bytes |
| `homeassistant/<component>/programmable_led_mask/<id>/config` | mask -> broker | **yes** | HA discovery configs, republished on every MQTT connect |

### Commands

| Payload | Effect |
| --- | --- |
| `mode:<0-13>` | Select mode, display on |
| `brightness:<1-70>` | Set brightness (clamped to current cap) |
| `power:on` / `power:off` | Display power |

Example publish:

```sh
mosquitto_pub -h broker.local -t programmable-led-mask/command -m "mode:10"
mosquitto_pub -h broker.local -t programmable-led-mask/command -m "brightness:55"
mosquitto_pub -h broker.local -t programmable-led-mask/command -m "power:off"
```

TODO (not implemented in firmware): there is no availability/LWT topic and no last-will message — consumers cannot distinguish "mask offline" from "value unchanged" except by status staleness.

### Home Assistant discovery

Published (retained) on every MQTT connect:

- Sensors: `battery_voltage` (V), `battery_percent` (%), `sound_level` (%), `head_roll` (°), `render_fps` (fps), `firmware` (version string).
- `select` **Expression** — options list only the nine names `Friendly`...`Dead` (modes 0-8) even though numeric commands accept 0-13.
- `number` **Brightness** — 1-70 slider.
- `switch` **Display power** — payloads `power:on`/`power:off`.

All entities use unique IDs prefixed `programmable_led_mask_` and one device identifier `programmable_led_mask`.

### Home Assistant example

```yaml
# configuration.yaml — discovery is automatic once MQTT_HOST is set in secrets.h
mqtt:
  sensor:
    - name: "Mask battery"
      state_topic: "programmable-led-mask/status"
      value_template: "{{ value_json.battery }}"
      unit_of_measurement: "V"
      device_class: voltage

automation:
  - alias: "Mask low battery alert"
    trigger:
      - platform: numeric_state
        entity_id: sensor.mask_battery
        below: 4.5
    action:
      - service: notify.notify
        data:
          message: "Mask battery low: {{ states('sensor.mask_battery') }} V"
```

Sample status consumption:

```yaml
template:
  - sensor:
      - name: "Mask expression"
        state: "{{ state_attr('mask_status', 'mode') }}"
# or from the raw topic:
# {{ value_json.mode }} on topic programmable-led-mask/status
```

TODO: the built-in discovery `select` only exposes modes 0-8; to control modes 9-13 from HA, publish numeric `mode:<N>` to the command topic from a script/automation.
