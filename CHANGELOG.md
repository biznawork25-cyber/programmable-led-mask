# Changelog

Derived from git history and firmware version constants. TODO: earlier entries lack release notes; fill in details from the corresponding GitHub releases.

## 1.5.1 (current firmware version: `FIRMWARE_VERSION_TEXT` / `RELEASE_VERSION_TEXT` = `"1.5.1"`)

- Photo-to-pixel conversion in the Flutter companion app (`apps/led_mask_controller`).
- TODO: release tag `v1.5.1` and its GitHub release notes are the authoritative artifact list; the release workflow currently attaches only `firmware.bin` (no merged image or SHA256 checksums yet).

## 1.5.0

- Five new animation modes: Matrix rain (9), Heartbeat (10), Skeleton (11), Holiday (12), Party (13) — `MODE_COUNT` now 14.
- Scrolling text across the eyes (5x7 ASCII font, up to 120 characters, `/scroll` endpoint).
- Gesture control: optional tilt-left/right mode cycling (`/gesture` toggle).
- TODO: note the `/scroll` speed parameter is accepted but unused (fixed 120 ms step) — known limitation.

## 1.4.0

- Automatic expression rotation (auto-cycle, 5-120 s interval) and night mode with a separate brightness cap.
- Device diagnostics in status: boot count, auto-cycle/night state; `release` field added alongside legacy `version`.
- Flutter controller app added under `apps/led_mask_controller`.

## 1.3.0

- Version examples in the old README referenced `v1.3.0` release tags. TODO: details not recorded in-repo; see the git tag/release if it exists.

## 1.1.x (and earlier)

- Async web controls (ESPAsyncWebServer) and Home Assistant support.
- IR remote support (NEC on GPIO 26) and additional face expressions.
- Safety and control features (v1.1).
- TODO: exact feature lists per release not recorded in-repo.

## Documentation

- 2026-12: documentation split into README, WIRING, BOM, USER_GUIDE, API, CONFIG, SECURITY, TROUBLESHOOTING, TESTING, CHANGELOG; aligned to firmware 1.5.1 and 14 modes; strengthened battery/power safety; added API, security, and troubleshooting references. See README for the doc map.
