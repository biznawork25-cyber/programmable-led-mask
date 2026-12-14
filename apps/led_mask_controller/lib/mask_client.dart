import 'dart:async';
import 'dart:convert';
import 'dart:io';

import 'package:flutter/foundation.dart';
import 'package:image/image.dart' as img;
import 'package:image_picker/image_picker.dart';

class MaskStatus {
  const MaskStatus({
    this.mode = 0,
    this.brightness = 45,
    this.brightnessCap = 70,
    this.sound = 0,
    this.soundFault = false,
    this.display = true,
    this.imuReady = false,
    this.roll = 0,
    this.glitch = false,
    this.batteryReady = false,
    this.battery = 0,
    this.batteryPercent = 0,
    this.wifiStation = false,
    this.mqtt = false,
    this.fps = 0,
    this.uptime = 0,
    this.version = '--',
    this.tiltEnter = 35,
    this.tiltExit = 20,
    this.micGate = 28,
    this.micScale = 320,
    this.blink = 3600,
    this.color = '#5aff96',
    this.autoCycle = false,
    this.cycleMs = 15000,
    this.night = false,
    this.nightCap = 12,
    this.boots = 0,
    this.gesture = false,
    this.scrollText = '',
  });

  final int mode;
  final int brightness;
  final int brightnessCap;
  final int sound;
  final bool soundFault;
  final bool display;
  final bool imuReady;
  final double roll;
  final bool glitch;
  final bool batteryReady;
  final double battery;
  final double batteryPercent;
  final bool wifiStation;
  final bool mqtt;
  final int fps;
  final int uptime;
  final String version;
  final double tiltEnter;
  final double tiltExit;
  final double micGate;
  final double micScale;
  final int blink;
  final String color;
  final bool autoCycle;
  final int cycleMs;
  final bool night;
  final int nightCap;
  final int boots;
  final bool gesture;
  final String scrollText;

  factory MaskStatus.fromJson(Map<String, dynamic> json) => MaskStatus(
        mode: _asInt(json['mode'], 0),
        brightness: _asInt(json['brightness'], 45),
        brightnessCap: _asInt(json['cap'], 70),
        sound: _asInt(json['sound'], 0),
        soundFault: json['soundFault'] == true,
        display: json['display'] != false,
        imuReady: json['imu'] == true,
        roll: _asDouble(json['roll'], 0),
        glitch: json['glitch'] == true,
        batteryReady: json['batteryReady'] == true,
        battery: _asDouble(json['battery'], 0),
        batteryPercent: _asDouble(json['batteryPercent'], 0),
        wifiStation: json['sta'] == true,
        mqtt: json['mqtt'] == true,
        fps: _asInt(json['fps'], 0),
        uptime: _asInt(json['uptime'], 0),
        version: json['release']?.toString() ?? json['version']?.toString() ?? '--',
        tiltEnter: _asDouble(json['tiltEnter'], 35),
        tiltExit: _asDouble(json['tiltExit'], 20),
        micGate: _asDouble(json['micGate'], 28),
        micScale: _asDouble(json['micScale'], 320),
        blink: _asInt(json['blink'], 3600),
        color: json['color']?.toString() ?? '#5aff96',
        autoCycle: json['autoCycle'] == true,
        cycleMs: _asInt(json['cycleMs'], 15000),
        night: json['night'] == true,
        nightCap: _asInt(json['nightCap'], 12),
        boots: _asInt(json['boots'], 0),
        gesture: json['gesture'] == true,
        scrollText: json['scrollText']?.toString() ?? '',
      );
}

int _asInt(dynamic value, int fallback) => value is num ? value.round() : fallback;
double _asDouble(dynamic value, double fallback) => value is num ? value.toDouble() : fallback;

class MaskClient extends ChangeNotifier {
  MaskClient() {
    _httpClient.connectionTimeout = const Duration(seconds: 4);
  }

  static const modeNames = <String>[
    'Friendly',
    'Angry',
    'Scanner',
    'Neon pulse',
    'Spooky',
    'Spectrum',
    'Happy',
    'Sad',
    'Dead',
    'Matrix rain',
    'Heartbeat',
    'Skeleton',
    'Holiday',
    'Party',
  ];

  final HttpClient _httpClient = HttpClient();
  Uri? _baseUri;
  WebSocket? _webSocket;
  StreamSubscription<dynamic>? _socketSubscription;
  Timer? _pollTimer;
  MaskStatus status = const MaskStatus();
  bool connected = false;
  bool liveSocket = false;
  String? lastError;

  Uri? get baseUri => _baseUri;

  Future<void> connect(String address) async {
    final input = address.trim();
    if (input.isEmpty) throw const FormatException('Enter the mask IP or hostname.');
    final parsed = Uri.parse(input.contains('://') ? input : 'http://$input');
    if ((parsed.scheme != 'http' && parsed.scheme != 'https') || parsed.host.isEmpty) {
      throw const FormatException('Use an address such as http://192.168.4.1.');
    }

    _baseUri = parsed.replace(path: '', query: '', fragment: '');
    await _fetchStatus();
    _startPolling();
    _connectSocket();
  }

  Future<void> disconnect() async {
    _pollTimer?.cancel();
    _pollTimer = null;
    await _socketSubscription?.cancel();
    _socketSubscription = null;
    await _webSocket?.close();
    _webSocket = null;
    connected = false;
    liveSocket = false;
    lastError = null;
    notifyListeners();
  }

  Uri _endpoint(String path, [Map<String, String>? query]) {
    final base = _baseUri;
    if (base == null) throw StateError('Connect to the mask first.');
    return base.replace(path: path, queryParameters: query);
  }

  Future<String> _request(
    String method,
    String path, {
    Map<String, String>? query,
    Map<String, String>? form,
  }) async {
    final request = await _httpClient.openUrl(method, _endpoint(path, query)).timeout(const Duration(seconds: 5));
    if (form != null) {
      request.headers.contentType = ContentType('application', 'x-www-form-urlencoded', charset: 'utf-8');
      request.write(Uri(queryParameters: form).query);
    }
    final response = await request.close().timeout(const Duration(seconds: 5));
    final body = await utf8.decoder.bind(response).join().timeout(const Duration(seconds: 5));
    if (response.statusCode < 200 || response.statusCode >= 300) {
      throw HttpException(body.isEmpty ? 'Mask returned HTTP ${response.statusCode}.' : body);
    }
    return body;
  }

  Future<void> _fetchStatus() async {
    try {
      final body = await _request('GET', '/status');
      final decoded = jsonDecode(body);
      if (decoded is! Map<String, dynamic>) throw const FormatException('Invalid status response.');
      status = MaskStatus.fromJson(decoded);
      connected = true;
      lastError = null;
      notifyListeners();
    } catch (error) {
      connected = false;
      lastError = error.toString();
      notifyListeners();
      rethrow;
    }
  }

  void _startPolling() {
    _pollTimer?.cancel();
    _pollTimer = Timer.periodic(const Duration(seconds: 3), (_) => _fetchStatus().catchError((_) {}));
  }

  Future<void> _connectSocket() async {
    final base = _baseUri;
    if (base == null) return;
    await _socketSubscription?.cancel();
    try {
      final socketUri = base.replace(scheme: 'ws', port: 81, path: '/', query: '', fragment: '');
      final socket = await WebSocket.connect(socketUri.toString()).timeout(const Duration(seconds: 4));
      _webSocket = socket;
      liveSocket = true;
      lastError = null;
      notifyListeners();
      _socketSubscription = socket.listen(
        (event) {
          try {
            final decoded = jsonDecode(event as String);
            if (decoded is Map<String, dynamic>) {
              status = MaskStatus.fromJson(decoded);
              connected = true;
              notifyListeners();
            }
          } catch (_) {
            // Ignore malformed telemetry and keep the last valid state.
          }
        },
        onError: (_) => _socketClosed(),
        onDone: _socketClosed,
        cancelOnError: true,
      );
    } catch (_) {
      liveSocket = false;
      notifyListeners();
    }
  }

  void _socketClosed() {
    liveSocket = false;
    notifyListeners();
  }

  Future<void> setMode(int mode) async => _request('GET', '/mode', query: {'value': '$mode'});

  Future<void> setBrightness(int value) async => _request('GET', '/brightness', query: {'value': '$value'});

  Future<void> setPower(bool enabled) async => _request(
        'POST',
        '/display',
        form: {'value': enabled ? 'on' : 'off'},
      );

  Future<void> toggleDisplay() async => _request('POST', '/display');

  Future<List<String>?> loadPixelFace() async {
    final decoded = jsonDecode(await _request('GET', '/face'));
    if (decoded is! Map<String, dynamic> || decoded['enabled'] != true) return null;
    final pixels = decoded['pixels'];
    if (pixels is! String || pixels.length != 128 * 6) return null;
    return List<String>.generate(128, (index) => pixels.substring(index * 6, index * 6 + 6));
  }

  Future<void> setTuning({
    required int cap,
    required double tilt,
    required double hysteresis,
    required double micGate,
    required double micScale,
    required int blink,
  }) async {
    await _request('POST', '/settings', form: {
      'cap': '$cap',
      'tilt': '$tilt',
      'hysteresis': '$hysteresis',
      'micGate': '$micGate',
      'micScale': '$micScale',
      'blink': '$blink',
    });
  }

  Future<void> calibrateTilt() async => _request('POST', '/calibrate');

  Future<void> calibrateBattery(double voltage) async => _request(
        'POST',
        '/settings',
        form: {'batteryReference': voltage.toStringAsFixed(2)},
      );

  Future<void> usePreset(int slot, {required bool save}) async => _request(
        'GET',
        '/preset',
        query: {'slot': '$slot', 'action': save ? 'save' : 'load'},
      );

  Future<void> savePixelFace(List<String> colors) async {
    if (colors.length != 128) throw ArgumentError('Pixel face must contain 128 RGB colors.');
    await _request('POST', '/face', form: {'pixels': colors.join()});
  }

  Future<void> useAnimatedEyes() async => _request('POST', '/face', query: {'reset': '1'});

  Future<void> sendScrollText({
    required String text,
    required String color,
    required int speed,
  }) async => _request(
        'POST',
        '/scroll',
        form: {'text': text, 'color': color, 'speed': '$speed'},
      );

  Future<void> stopScrollText() async => _request(
        'POST',
        '/scroll',
        form: {'clear': '1'},
      );

  Future<void> toggleGesture() async => _request('POST', '/gesture');

  /// Converts an image to 128 RGB pixels (8x8 per eye) and uploads it.
  /// The image is resized to 16x8 (2 eyes side by side) and each pixel is converted to RGB hex.
  Future<void> uploadImageAsPixelFace(XFile imageFile) async {
    final bytes = await imageFile.readAsBytes();
    final image = img.decodeImage(bytes);
    if (image == null) throw Exception('Failed to decode image');

    // Resize to 16x8 (8x8 per eye)
    final resized = img.copyResize(image, width: 16, height: 8);
    final colors = <String>[];

    for (int y = 0; y < 8; y++) {
      for (int x = 0; x < 16; x++) {
        final pixel = resized.getPixel(x, y);
        final r = (pixel.r * 255).round() & 0xFF;
        final g = (pixel.g * 255).round() & 0xFF;
        final b = (pixel.b * 255).round() & 0xFF;
        colors.add('${r.toRadixString(16).padLeft(2, '0')}${g.toRadixString(16).padLeft(2, '0')}${b.toRadixString(16).padLeft(2, '0')}');
      }
    }

    if (colors.length != 128) throw Exception('Converted image must have 128 pixels');
    await savePixelFace(colors);
  }

  Future<void> reboot() async => _request('POST', '/reboot');

  Future<void> sleep() async => _request('POST', '/sleep');

  @override
  void dispose() {
    _pollTimer?.cancel();
    _socketSubscription?.cancel();
    _webSocket?.close();
    _httpClient.close(force: true);
    super.dispose();
  }
}
