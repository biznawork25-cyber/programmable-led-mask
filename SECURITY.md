# Security Notes

The mask runs a plaintext HTTP server, a WebSocket server, optional plaintext MQTT, and OTA update paths. It is designed for a **trusted private LAN / its own WPA2 AP** — not for exposure to untrusted networks.

## Credentials

| Credential | Where set | Used for |
| --- | --- | --- |
| AP SSID + password | `secrets.h` (`MASK_AP_SSID` / `MASK_AP_PASSWORD`) | The mask's own Wi-Fi network (WPA2) |
| OTA password | `secrets.h` (`MASK_OTA_PASSWORD`) | HTTP firmware upload (Basic auth, username `admin`) and ArduinoOTA |
| STA credentials | `secrets.h` (`WIFI_STA_SSID_1..3`) | Joining home networks |
| MQTT credentials | `secrets.h` (`MQTT_USER` / `MQTT_PASSWORD`) | Broker login |

- Change the placeholder defaults (`change-this-password`, `change-this-ota-password`) before real use. Compile-time fallbacks exist only so the sketch builds without `secrets.h`.
- Use different, unique values for the AP and OTA passwords.
- `secrets.h` is listed in `.gitignore` — never commit it. If you distribute the repo, double-check history for accidentally committed copies.
- TODO: no automated secret scanning exists in CI; adding a basic check that `secrets.h` is absent and placeholder defaults are not in release builds is recommended.
- The HTTP upload username is fixed as `admin`; the password is the OTA password.

## Plaintext reality

- **HTTP** (control page, status, settings, face uploads, firmware upload) is unencrypted. Basic auth for `/update` sends base64 credentials in cleartext.
- **WebSocket** (port 81) is unencrypted (`ws://`).
- **MQTT** uses port 1883 with no TLS; broker credentials travel in cleartext.
- **ArduinoOTA** is not encrypted.

Consequence: anyone on the same network segment can observe traffic and capture credentials. Only use the mask on a network you control; never port-forward it; do not connect it to public/guest Wi-Fi.

## Unauthenticated endpoints

Everything except `POST /update` requires **no authentication**: mode/brightness/settings changes, presets, face uploads, scrolling text, reboot, and deep sleep can all be triggered by any device that can reach the mask. On the mask's own AP this is gated by the WPA2 password; on a home network any LAN device can reach it. TODO (code change required, noted for a future release): add optional token or Basic auth to state-changing routes, particularly `/facefile`, `/reboot`, and `/sleep`.

## MQTT

- The broker must be on a trusted network reachable from the mask's STA connection.
- Anyone with broker write access to `programmable-led-mask/command` controls the mask (and vice versa: status reveals battery/sound/roll telemetry). Use broker ACLs if the broker is shared.
- Discovery configs are published retained to `homeassistant/...`.

## Operational guidance

- Keep the mask off untrusted networks; prefer its own AP when in public.
- Rotate the AP and OTA passwords if a phone with the network saved leaves your possession.
- Update firmware only from `.bin` files you built or obtained from this project's official GitHub releases.
- The captive DNS redirect captures all hostnames on the AP — expected behavior, but be aware the mask AP offers no internet and should not be advertised as such.
