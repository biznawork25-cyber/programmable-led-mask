# LED Mask Controller

Flutter companion app for the ESP32 programmable mask. The same Dart app targets Android, iOS, and Windows and uses the firmware's local HTTP/WebSocket API.

## Connect

1. Flash the matching firmware from the repository root and power the mask.
2. Join the mask's `HalloweenMask` Wi-Fi network in the device's system Wi-Fi settings. Use the password configured in `firmware/programmable_led_mask/secrets.h`.
3. Open this app and connect to `http://192.168.4.1`. If the mask is also connected to a home network, you can enter its IP or `http://halloweenmask.local` instead.

The mask AP has no internet access. Stay connected to it while controlling the mask. iOS and Android do not allow ordinary apps to silently switch Wi-Fi networks, so network selection happens in system settings.

## Controls

- Select any of the nine expressions, adjust LED brightness, and toggle display power.
- View battery, audio, tilt, FPS, firmware, and connection status over WebSocket with HTTP polling fallback.
- Tune brightness cap, tilt thresholds, microphone envelope, and blink interval; calibrate upright and calibrate battery divider from a multimeter reading.
- Enable automatic expression rotation with a configurable interval and night mode with a brightness cap.
- View firmware release and boot count diagnostics; values fall back safely when connected to older firmware.
- Edit and save the two 8x8 RGB eye maps, restore animated eyes, save/load presets, reboot, and request deep sleep.

The firmware serves HTTP inside the WPA2-protected local AP. Use a unique AP password; OTA uploads use the firmware's separate admin credential.

## Build

Flutter 3.35.6 or newer with Dart 3.9.2 or newer:

```sh
flutter pub get
flutter analyze
flutter test
flutter run -d windows
```

Android APK:

```sh
flutter build apk --release
```

iOS build/archive requires macOS and Xcode:

```sh
flutter build ios --release
```

## Network permissions

Android allows cleartext HTTP for the ESP32 local API in its application manifest. iOS includes local-network usage text and an App Transport Security exception because the firmware's built-in server is HTTP. Keep the app on trusted private networks.
