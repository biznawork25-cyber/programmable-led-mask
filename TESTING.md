# Testing

## CI

`.github/workflows/ci.yml` runs on every push and pull request:

- PlatformIO build of the ESP32 firmware (`pio run`, `esp32dev` target).
- Flutter `pub get`, `analyze`, and `test` for `apps/led_mask_controller` (Flutter 3.35.4 pinned in CI).

TODO: the firmware has no unit tests (bare-metal sketch; would require refactoring logic out of the `.ino` or adding a host-side test target). TODO: recommended additional CI checks — firmware version constant vs release tag, `secrets.h` secret scan, and SHA256 checksum generation for release artifacts.

## Bench tests — run before wearing

**No hardware test results are recorded here yet; these are procedures, not claims.** Perform each on the assembled mask and note the results.

### 1. Power bring-up (no LEDs)

- [ ] Flash firmware, open serial monitor at 115200.
- [ ] Confirm AP appears and control page loads at `http://192.168.4.1`.
- [ ] Record regulator temperature and input current with LEDs off.

### 2. LED chain

- [ ] All 136 pixels respond: cycle modes and verify left eye, right eye, mouth ranges map correctly (left 0-63, right 64-127, mouth 128-135).
- [ ] Check eye orientation — if rows are reversed, apply the serpentine mapping in [CONFIG.md](CONFIG.md).
- [ ] Measure worst-case current at brightness cap 70 with a full-white frame (TODO: record measured value; estimate is ~2.3 A).
- [ ] Verify the fuse blows only on genuine fault current (design check; do not deliberately short).

### 3. Thermal (off-face)

- [ ] Run the brightest mode at cap 70 for 15+ minutes; check regulator, wiring, and LED board temperatures by touch/IR.
- [ ] Only after this passes, wear with a diffuser in place and re-check.

### 4. Battery

- [ ] Measure pack voltage with a multimeter, enter it, tap **Calibrate divider**, confirm displayed voltage matches within tolerance.
- [ ] Verify the 4.6 V orange mouth flash and the 4.4 V brightness clamp by using a bench supply (or observing naturally).
- [ ] Confirm charging is never done while worn; charger matches NiMH chemistry.

### 5. Sensors

- [ ] `/status` shows `imu:true`; tilt the mask past 35 degrees and confirm the glitch overlay, and release under 20 degrees.
- [ ] **Calibrate upright** stores neutral; confirm saved after reboot.
- [ ] Make noise: `sound` moves in status and the mouth tracks; clap and watch the bar.
- [ ] Test mic fault fallback by disconnecting AO: `soundFault` becomes true within ~1 s of rail-stuck reading.
- [ ] IR remote: power toggle and key mapping per [WIRING.md](WIRING.md).

### 6. Controls and persistence

- [ ] Mode/brightness survive a power cycle (NVS restore).
- [ ] 8-second hold clears settings and reboots to defaults.
- [ ] Presets save/load; pixel face editor + 128-value text upload; scrolling text renders; auto-cycle and night mode behave per [USER_GUIDE.md](USER_GUIDE.md).
- [ ] Deep sleep entered from the UI; button wake works; Wi-Fi re-initializes after wake.
- [ ] OTA: browser upload with `admin` auth and PlatformIO OTA both succeed once, with the watchdog not firing during upload.
- [ ] MQTT (if configured): status arrives at 1 Hz; commands apply; HA discovery entities appear.

## Flutter app tests

- [ ] `flutter test` passes (CI runs it).
- [ ] Manual: connect to mask AP, verify all controls reflect `/status`, and values degrade gracefully on older firmware (per `apps/led_mask_controller/README.md`).
