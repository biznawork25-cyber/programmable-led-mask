import 'dart:async';
import 'dart:io';

import 'package:flutter/material.dart';
import 'package:image_picker/image_picker.dart';

import 'mask_client.dart';

void main() => runApp(const MaskControllerApp());

const _background = Color(0xFF111719);
const _surface = Color(0xFF1B2426);
const _raised = Color(0xFF253133);
const _accent = Color(0xFFC9F36A);
const _muted = Color(0xFFA8B7B5);
const _names = MaskClient.modeNames;
const _brushPalette = <Color>[
  Colors.white,
  Color(0xFF65D7C2),
  _accent,
  Color(0xFFFF5148),
  Color(0xFF2878FF),
  Color(0xFFD52DFF),
  Color(0xFFFF7D12),
  Colors.black,
];

const _emojiOptions = <String>[
  '❤️', '😀', '😢', '⭐', '👻', '💀', '🎃', '🎄',
  '🎉', '🔥', '⚡', '💎', '🌈', '☀️', '🌙', '☕',
];

class MaskControllerApp extends StatelessWidget {
  const MaskControllerApp({super.key});

  @override
  Widget build(BuildContext context) => MaterialApp(
        title: 'LED Mask Control',
        debugShowCheckedModeBanner: false,
        theme: ThemeData(
          useMaterial3: true,
          brightness: Brightness.dark,
          scaffoldBackgroundColor: _background,
          colorScheme: const ColorScheme.dark(
            primary: _accent,
            secondary: Color(0xFF65D7C2),
            surface: _surface,
            error: Color(0xFFFF766F),
          ),
          appBarTheme: const AppBarTheme(backgroundColor: _background, foregroundColor: Colors.white),
          inputDecorationTheme: InputDecorationTheme(
            filled: true,
            fillColor: _surface,
            border: OutlineInputBorder(borderRadius: BorderRadius.all(Radius.circular(8)), borderSide: BorderSide.none),
            focusedBorder: OutlineInputBorder(borderRadius: BorderRadius.all(Radius.circular(8)), borderSide: BorderSide(color: _accent)),
          ),
        ),
        home: const MaskHome(),
      );
}

class MaskHome extends StatefulWidget {
  const MaskHome({super.key});

  @override
  State<MaskHome> createState() => _MaskHomeState();
}

class _MaskHomeState extends State<MaskHome> {
  final MaskClient _client = MaskClient();
  final TextEditingController _host = TextEditingController(text: 'http://192.168.4.1');
  final TextEditingController _batteryReading = TextEditingController();
  final List<String> _facePixels = List<String>.filled(128, '000000');

  int _section = 0;
  int _brightness = 45;
  int _brightnessCap = 70;
  int _blinkMs = 3600;
  double _tilt = 35;
  double _hysteresis = 15;
  double _micGate = 28;
  double _micScale = 320;
  Color _brush = Colors.white;

  @override
  void initState() {
    super.initState();
    _client.addListener(_clientChanged);
  }

  void _clientChanged() {
    if (!mounted) return;
    final s = _client.status;
    setState(() {
      _brightness = s.brightness;
      _brightnessCap = s.brightnessCap.clamp(1, 70);
      _tilt = s.tiltEnter.clamp(10, 80);
      _hysteresis = (s.tiltEnter - s.tiltExit).clamp(5, 40);
      _micGate = s.micGate.clamp(0, 1500);
      _micScale = s.micScale.clamp(50, 4095);
      _blinkMs = s.blink.clamp(1000, 15000);
    });
  }

  @override
  void dispose() {
    _client.removeListener(_clientChanged);
    _client.dispose();
    _host.dispose();
    _batteryReading.dispose();
    super.dispose();
  }

  Future<void> _act(Future<void> Function() action, {String? success}) async {
    try {
      await action();
      if (success != null && mounted) _notice(success);
    } catch (error) {
      if (mounted) _notice(error.toString(), isError: true);
    }
  }

  void _notice(String message, {bool isError = false}) {
    ScaffoldMessenger.of(context)
      ..hideCurrentSnackBar()
      ..showSnackBar(SnackBar(
        content: Text(message),
        backgroundColor: isError ? const Color(0xFF7D2929) : _raised,
      ));
  }

  Future<void> _connect() async {
    FocusScope.of(context).unfocus();
    await _act(() => _client.connect(_host.text), success: 'Mask connected');
    if (_client.connected) await _loadFace();
  }

  Future<void> _loadFace() async {
    try {
      final pixels = await _client.loadPixelFace();
      if (pixels != null && mounted) setState(() => _facePixels.setAll(0, pixels));
    } catch (_) {
      // A face-read failure does not block normal control.
    }
  }

  Future<void> _saveTuning() => _act(
        () => _client.setTuning(
          cap: _brightnessCap,
          tilt: _tilt,
          hysteresis: _hysteresis,
          micGate: _micGate,
          micScale: _micScale,
          blink: _blinkMs,
        ),
        success: 'Settings saved',
      );

  Future<void> _calibrateBattery() async {
    final reading = double.tryParse(_batteryReading.text);
    if (reading == null || reading < 3.8 || reading > 6.2) {
      _notice('Enter a measured pack voltage from 3.80 to 6.20 V.', isError: true);
      return;
    }
    await _act(() => _client.calibrateBattery(reading), success: 'Divider calibration saved');
  }

  @override
  Widget build(BuildContext context) => LayoutBuilder(builder: (context, constraints) {
        final wide = constraints.maxWidth >= 900;
        final page = switch (_section) {
          1 => _facePage(),
          2 => _settingsPage(),
          _ => _controlPage(),
        };
        return Scaffold(
          appBar: AppBar(
            title: Text(_section == 1 ? 'Pixel faces' : _section == 2 ? 'Settings' : 'Mask control',
                style: const TextStyle(fontWeight: FontWeight.w700)),
            actions: [
              _ConnectionStatus(connected: _client.connected, live: _client.liveSocket),
              const SizedBox(width: 14),
              IconButton(
                tooltip: _client.status.display ? 'Turn LEDs off' : 'Turn LEDs on',
                onPressed: _client.connected ? () => _act(_client.toggleDisplay) : null,
                icon: Icon(_client.status.display ? Icons.lightbulb : Icons.lightbulb_outline),
              ),
              const SizedBox(width: 8),
            ],
          ),
          body: wide
              ? Row(children: [
                  NavigationRail(
                    selectedIndex: _section,
                    onDestinationSelected: (index) => setState(() => _section = index),
                    labelType: NavigationRailLabelType.all,
                    destinations: const [
                      NavigationRailDestination(icon: Icon(Icons.tune), label: Text('Control')),
                      NavigationRailDestination(icon: Icon(Icons.grid_view), label: Text('Faces')),
                      NavigationRailDestination(icon: Icon(Icons.settings), label: Text('Settings')),
                    ],
                  ),
                  const VerticalDivider(width: 1),
                  Expanded(child: page),
                ])
              : page,
          bottomNavigationBar: wide
              ? null
              : NavigationBar(
                  selectedIndex: _section,
                  onDestinationSelected: (index) => setState(() => _section = index),
                  destinations: const [
                    NavigationDestination(icon: Icon(Icons.tune), label: 'Control'),
                    NavigationDestination(icon: Icon(Icons.grid_view), label: 'Faces'),
                    NavigationDestination(icon: Icon(Icons.settings), label: 'Settings'),
                  ],
                ),
        );
      });

  Widget _controlPage() => ListView(
        padding: const EdgeInsets.fromLTRB(18, 12, 18, 24),
        children: [
          _connectionPanel(),
          const SizedBox(height: 18),
          _sectionHeader('Expression', '14 faces · tap to apply'),
          const SizedBox(height: 10),
          LayoutBuilder(builder: (context, constraints) {
            final columns = constraints.maxWidth > 680 ? 3 : 2;
            return GridView.builder(
              shrinkWrap: true,
              physics: const NeverScrollableScrollPhysics(),
              itemCount: _names.length,
              gridDelegate: SliverGridDelegateWithFixedCrossAxisCount(
                crossAxisCount: columns,
                mainAxisSpacing: 8,
                crossAxisSpacing: 8,
                mainAxisExtent: 56,
              ),
              itemBuilder: (context, index) {
                final selected = _client.status.mode == index;
                return OutlinedButton.icon(
                  onPressed: _client.connected ? () => _act(() => _client.setMode(index)) : null,
                  icon: Icon(_modeIcon(index), size: 18),
                  label: Text(_names[index], maxLines: 1, overflow: TextOverflow.ellipsis),
                  style: OutlinedButton.styleFrom(
                    foregroundColor: selected ? _accent : Colors.white,
                    side: BorderSide(color: selected ? _accent : const Color(0xFF465457)),
                    backgroundColor: selected ? _accent.withValues(alpha: .08) : _surface,
                    alignment: Alignment.centerLeft,
                    padding: const EdgeInsets.symmetric(horizontal: 12),
                  ),
                );
              },
            );
          }),
          const SizedBox(height: 22),
          _sectionHeader('Brightness', '$_brightness / $_brightnessCap'),
          Slider(
            min: 1,
            max: _client.status.brightnessCap.clamp(1, 70).toDouble(),
            value: _brightness.clamp(1, _brightnessCap).toDouble(),
            onChanged: _client.connected ? (value) => setState(() => _brightness = value.round()) : null,
            onChangeEnd: _client.connected ? (value) => _act(() => _client.setBrightness(value.round())) : null,
          ),
          const SizedBox(height: 22),
          _sectionHeader('Scrolling text', 'Type a message to scroll across the mask'),
          const SizedBox(height: 10),
          _scrollTextPanel(),
          const SizedBox(height: 22),
          _sectionHeader('Gesture control', _client.status.gesture ? 'Enabled · tilt head to switch modes' : 'Disabled'),
          const SizedBox(height: 10),
          Wrap(spacing: 8, children: [
            FilledButton.icon(
              onPressed: _client.connected ? () => _act(() => _client.toggleGesture(), success: _client.status.gesture ? 'Gesture disabled' : 'Gesture enabled') : null,
              icon: Icon(_client.status.gesture ? Icons.gesture : Icons.gesture_outlined),
              label: Text(_client.status.gesture ? 'Disable gesture' : 'Enable gesture'),
            ),
          ]),
          const SizedBox(height: 14),
          _sectionHeader('Live sensors', _client.liveSocket ? 'Live update' : 'Polling'),
          const SizedBox(height: 10),
          LayoutBuilder(builder: (context, constraints) {
            final columns = constraints.maxWidth > 680 ? 4 : 2;
            final s = _client.status;
            return GridView.count(
              shrinkWrap: true,
              physics: const NeverScrollableScrollPhysics(),
              crossAxisCount: columns,
              mainAxisSpacing: 8,
              crossAxisSpacing: 8,
              childAspectRatio: 1.8,
              children: [
                _Metric(label: 'Battery', value: s.batteryReady ? '${s.battery.toStringAsFixed(2)} V' : '--', detail: s.batteryReady ? '${s.batteryPercent.round()}% estimate' : 'Check divider'),
                _Metric(label: 'Sound', value: '${(s.sound * 100 / 255).round()}%', detail: s.soundFault ? 'Mic fault' : 'KY-037'),
                _Metric(label: 'Head roll', value: s.imuReady ? '${s.roll.toStringAsFixed(1)}°' : '--', detail: s.glitch ? 'Glitch active' : 'MPU-6500'),
                _Metric(label: 'Render rate', value: '${s.fps} FPS', detail: 'Firmware ${s.version}'),
              ],
            );
          }),
          if (_client.lastError != null) ...[
            const SizedBox(height: 12),
            Text(_client.lastError!, style: const TextStyle(color: Color(0xFFFF837B))),
          ],
        ],
      );

  Widget _scrollTextPanel() {
    final s = _client.status;
    final TextEditingController textController = TextEditingController(text: s.scrollText);
    Color scrollColor = _parseColor(s.color);
    int scrollSpeed = 120;

    return StatefulBuilder(builder: (context, setState) {
      return Column(crossAxisAlignment: CrossAxisAlignment.start, children: [
        Row(children: [
          Expanded(
            child: TextField(
              controller: textController,
              maxLength: 120,
              decoration: const InputDecoration(
                labelText: 'Message',
                hintText: 'Type text + emoji...',
                counterText: '',
              ),
            ),
          ),
          const SizedBox(width: 12),
          IconButton(
            tooltip: 'Pick color',
            onPressed: () async {
              final picked = await showDialog<Color>(
                context: context,
                builder: (context) => AlertDialog(
                  backgroundColor: _surface,
                  title: const Text('Scroll text color'),
                  content: SingleChildScrollView(
                    child: Wrap(
                      spacing: 8,
                      runSpacing: 8,
                      children: _brushPalette.map((c) => InkWell(
                        borderRadius: BorderRadius.circular(20),
                        onTap: () => Navigator.pop(context, c),
                        child: Container(
                          width: 38,
                          height: 38,
                          decoration: BoxDecoration(
                            color: c,
                            shape: BoxShape.circle,
                            border: Border.all(
                              color: c == scrollColor ? _accent : Colors.white24,
                              width: c == scrollColor ? 3 : 1,
                            ),
                          ),
                        ),
                      )).toList(),
                    ),
                  ),
                ),
              );
              if (picked != null) setState(() => scrollColor = picked);
            },
            icon: Icon(Icons.palette_outlined, color: scrollColor),
          ),
        ]),
        const SizedBox(height: 8),
        Row(children: [
          Text('Speed: ${scrollSpeed}ms', style: const TextStyle(color: _muted)),
          const SizedBox(width: 12),
          Expanded(
            child: Slider(
              min: 40,
              max: 500,
              value: scrollSpeed.toDouble(),
              onChanged: (v) => setState(() => scrollSpeed = v.round()),
            ),
          ),
        ]),
        const SizedBox(height: 8),
        Wrap(spacing: 8, runSpacing: 8, children: [
          FilledButton.icon(
            onPressed: _client.connected && textController.text.isNotEmpty
                ? () => _act(
                      () => _client.sendScrollText(
                        text: textController.text,
                        color: _rgbHex(scrollColor),
                        speed: scrollSpeed,
                      ),
                      success: 'Text sent to mask',
                    )
                : null,
            icon: const Icon(Icons.send_outlined),
            label: const Text('Send text'),
          ),
          OutlinedButton.icon(
            onPressed: _client.connected && s.scrollText.isNotEmpty
                ? () => _act(() => _client.stopScrollText(), success: 'Scrolling stopped')
                : null,
            icon: const Icon(Icons.stop_outlined),
            label: const Text('Stop'),
          ),
        ]),
        const SizedBox(height: 8),
        Wrap(spacing: 8, runSpacing: 4, children: _emojiOptions.map((emoji) => InkWell(
          borderRadius: BorderRadius.circular(16),
          onTap: () {
            textController.text += emoji;
            setState(() {});
          },
          child: Padding(
            padding: const EdgeInsets.all(8),
            child: Text(emoji, style: const TextStyle(fontSize: 20)),
          ),
        )).toList()),
      ]);
    });
  }

  Widget _connectionPanel() => Card(
        child: Padding(
          padding: const EdgeInsets.all(14),
          child: Column(crossAxisAlignment: CrossAxisAlignment.start, children: [
            Row(children: [
              Icon(_client.connected ? Icons.link : Icons.link_off, color: _client.connected ? _accent : _muted),
              const SizedBox(width: 10),
              Expanded(child: Text(_client.connected ? 'Connected to mask' : 'Connect to mask', style: const TextStyle(fontWeight: FontWeight.w700))),
              if (_client.connected) TextButton(onPressed: () => _act(_client.disconnect), child: const Text('Disconnect')),
            ]),
            const SizedBox(height: 10),
            Row(children: [
              Expanded(
                child: TextField(
                  controller: _host,
                  enabled: !_client.connected,
                  keyboardType: TextInputType.url,
                  decoration: const InputDecoration(labelText: 'Mask address', hintText: 'http://192.168.4.1'),
                  onSubmitted: (_) => _connect(),
                ),
              ),
              const SizedBox(width: 10),
              FilledButton(onPressed: _client.connected ? null : _connect, child: const Text('Connect')),
            ]),
            const SizedBox(height: 8),
            const Text('Join the HalloweenMask Wi-Fi network in device settings first.', style: TextStyle(color: _muted, fontSize: 12)),
          ]),
        ),
      );

  Widget _facePage() => ListView(
        padding: const EdgeInsets.all(18),
        children: [
          _sectionHeader('Pixel editor', '128 RGB pixels · 8 × 8 per eye'),
          const SizedBox(height: 14),
          Wrap(spacing: 8, runSpacing: 8, children: _brushPalette.map((color) {
            final selected = color == _brush;
            return InkWell(
              borderRadius: BorderRadius.circular(20),
              onTap: () => setState(() => _brush = color),
              child: Container(
                width: 38,
                height: 38,
                decoration: BoxDecoration(
                  color: color,
                  shape: BoxShape.circle,
                  border: Border.all(color: selected ? _accent : Colors.white24, width: selected ? 3 : 1),
                ),
              ),
            );
          }).toList()),
          const SizedBox(height: 14),
          LayoutBuilder(builder: (context, constraints) {
            final cellSize = ((constraints.maxWidth - 24) / 16).clamp(18.0, 38.0);
            return Row(mainAxisAlignment: MainAxisAlignment.spaceEvenly, children: [
              _eyeGrid(0, 'Left eye', cellSize),
              _eyeGrid(64, 'Right eye', cellSize),
            ]);
          }),
          const SizedBox(height: 16),
          Wrap(spacing: 8, runSpacing: 8, children: [
            FilledButton.icon(
              onPressed: _client.connected ? () => _act(() => _client.savePixelFace(_facePixels), success: 'Face saved') : null,
              icon: const Icon(Icons.save_outlined),
              label: const Text('Save face'),
            ),
            OutlinedButton(onPressed: _client.connected ? () => _act(_client.useAnimatedEyes, success: 'Animated eyes enabled') : null, child: const Text('Use animated eyes')),
            TextButton(onPressed: () => setState(() => _facePixels.fillRange(0, _facePixels.length, '000000')), child: const Text('Clear editor')),
          ]),
          const SizedBox(height: 24),
          _sectionHeader('Photo to pixels', 'Upload a photo/logo · auto-resized to 16×8'),
          const SizedBox(height: 10),
          _photoUploadPanel(),
        ],
      );

  Future<void> _pickAndUploadImage() async {
    final picker = ImagePicker();
    final XFile? image = await picker.pickImage(
      source: ImageSource.gallery,
      maxWidth: 512,
      maxHeight: 512,
      imageQuality: 80,
    );
    if (image == null) return;

    try {
      await _act(
        () => _client.uploadImageAsPixelFace(image),
        success: 'Photo converted & uploaded',
      );
      // Reload the face to show in editor
      final pixels = await _client.loadPixelFace();
      if (pixels != null && mounted) setState(() => _facePixels.setAll(0, pixels));
    } catch (e) {
      if (mounted) _notice('Failed to convert image: $e', isError: true);
    }
  }

  Widget _photoUploadPanel() => Card(
        child: Padding(
          padding: const EdgeInsets.all(16),
          child: Column(crossAxisAlignment: CrossAxisAlignment.start, children: [
            const Text('Select an image from your gallery. It will be resized to 16×8 (8×8 per eye) and converted to pixel art.', style: TextStyle(color: _muted, fontSize: 13)),
            const SizedBox(height: 12),
            FilledButton.icon(
              onPressed: _client.connected ? _pickAndUploadImage : null,
              icon: const Icon(Icons.photo_library_outlined),
              label: const Text('Choose from gallery'),
            ),
            const SizedBox(height: 8),
            const Text('Tip: High-contrast images work best. Simple logos/icons give cleaner results.', style: TextStyle(color: _muted, fontSize: 11)),
          ]),
        ),
      );

  Widget _eyeGrid(int start, String label, double cellSize) => Column(
        children: [
          Text(label, style: const TextStyle(color: _muted)),
          const SizedBox(height: 8),
          SizedBox(
            width: cellSize * 8,
            height: cellSize * 8,
            child: GridView.builder(
              physics: const NeverScrollableScrollPhysics(),
              itemCount: 64,
              gridDelegate: const SliverGridDelegateWithFixedCrossAxisCount(
                crossAxisCount: 8,
                crossAxisSpacing: 2,
                mainAxisSpacing: 2,
              ),
              itemBuilder: (context, cell) {
                final pixelIndex = start + cell;
                return InkWell(
                  onTap: () => setState(() => _facePixels[pixelIndex] = _rgbHex(_brush)),
                  child: DecoratedBox(
                    decoration: BoxDecoration(color: _colorFromHex(_facePixels[pixelIndex]), borderRadius: BorderRadius.circular(2)),
                  ),
                );
              },
            ),
          ),
        ],
      );

  Widget _settingsPage() {
    final s = _client.status;
    return ListView(
      padding: const EdgeInsets.all(18),
      children: [
        _sectionHeader('Expression settings', 'Saved in the mask controller'),
        const SizedBox(height: 8),
        _sliderSetting('Brightness ceiling', _brightnessCap.toDouble(), 1, 70, (value) => setState(() => _brightnessCap = value.round())),
        _sliderSetting('Tilt trigger', _tilt, 10, 80, (value) => setState(() => _tilt = value)),
        _sliderSetting('Tilt hysteresis', _hysteresis, 5, 40, (value) => setState(() => _hysteresis = value)),
        _sliderSetting('Microphone noise gate', _micGate, 0, 1500, (value) => setState(() => _micGate = value)),
        _sliderSetting('Microphone full scale', _micScale, 50, 4095, (value) => setState(() => _micScale = value)),
        _sliderSetting('Friendly blink interval', _blinkMs.toDouble(), 1000, 15000, (value) => setState(() => _blinkMs = value.round()), suffix: ' ms'),
        FilledButton.icon(onPressed: _client.connected ? _saveTuning : null, icon: const Icon(Icons.save), label: const Text('Save settings')),
        const SizedBox(height: 22),
        _sectionHeader('Tilt calibration', 'Wear the mask upright, then calibrate.'),
        const SizedBox(height: 8),
        OutlinedButton.icon(onPressed: _client.connected ? () => _act(_client.calibrateTilt, success: 'Upright position saved') : null, icon: const Icon(Icons.center_focus_strong), label: const Text('Calibrate upright')),
        const SizedBox(height: 22),
        _sectionHeader('Battery divider', 'Current: ${s.batteryReady ? '${s.battery.toStringAsFixed(2)} V' : 'not detected'}'),
        const SizedBox(height: 8),
        TextField(controller: _batteryReading, keyboardType: const TextInputType.numberWithOptions(decimal: true), decoration: const InputDecoration(labelText: 'Multimeter pack reading (V)', hintText: '4.92')),
        const SizedBox(height: 8),
        OutlinedButton.icon(onPressed: _client.connected ? _calibrateBattery : null, icon: const Icon(Icons.battery_charging_full), label: const Text('Calibrate divider')),
        const SizedBox(height: 22),
        _sectionHeader('Presets', 'Five saved slots'),
        const SizedBox(height: 8),
        Wrap(spacing: 8, runSpacing: 8, children: List.generate(5, (index) => _presetControl(index + 1))),
        const SizedBox(height: 22),
        OutlinedButton.icon(onPressed: _client.connected ? () => _act(_client.reboot) : null, icon: const Icon(Icons.restart_alt), label: const Text('Reboot controller')),
        TextButton(onPressed: _client.connected ? () => _act(_client.sleep) : null, child: const Text('Deep sleep')),
      ],
    );
  }

  Widget _presetControl(int slot) => Card(
        child: Padding(
          padding: const EdgeInsets.symmetric(horizontal: 12, vertical: 8),
          child: Column(mainAxisSize: MainAxisSize.min, children: [
            Text('Slot $slot', style: const TextStyle(fontWeight: FontWeight.w600)),
            Row(mainAxisSize: MainAxisSize.min, children: [
              IconButton(tooltip: 'Save preset $slot', onPressed: _client.connected ? () => _act(() => _client.usePreset(slot, save: true)) : null, icon: const Icon(Icons.save_outlined)),
              IconButton(tooltip: 'Load preset $slot', onPressed: _client.connected ? () => _act(() => _client.usePreset(slot, save: false)) : null, icon: const Icon(Icons.download_outlined)),
            ]),
          ]),
        ),
      );

  Widget _sliderSetting(String title, double value, double min, double max, ValueChanged<double> onChanged, {String suffix = ''}) => Padding(
        padding: const EdgeInsets.only(bottom: 8),
        child: Column(crossAxisAlignment: CrossAxisAlignment.start, children: [
          Row(children: [Expanded(child: Text(title)), Text('${value.round()}$suffix', style: const TextStyle(color: _accent))]),
          Slider(min: min, max: max, value: value.clamp(min, max), onChanged: _client.connected ? onChanged : null),
        ]),
      );

  Widget _sectionHeader(String title, String detail) => Row(
        crossAxisAlignment: CrossAxisAlignment.end,
        children: [
          Expanded(child: Text(title, style: const TextStyle(fontSize: 18, fontWeight: FontWeight.w700))),
          Flexible(child: Text(detail, textAlign: TextAlign.right, style: const TextStyle(color: _muted, fontSize: 12))),
        ],
      );

  IconData _modeIcon(int mode) => switch (mode) {
        1 => Icons.whatshot,
        2 => Icons.radar,
        3 => Icons.bolt,
        4 => Icons.nights_stay,
        5 => Icons.palette,
        6 => Icons.sentiment_satisfied,
        7 => Icons.sentiment_dissatisfied,
        8 => Icons.close,
        9 => Icons.code,          // Matrix rain
        10 => Icons.favorite,     // Heartbeat
        11 => Icons.science,      // Skeleton
        12 => Icons.celebration,  // Holiday
        13 => Icons.music_note,   // Party
        _ => Icons.visibility,
      };

  String _rgbHex(Color color) {
    final red = (color.r * 255).round() & 0xFF;
    final green = (color.g * 255).round() & 0xFF;
    final blue = (color.b * 255).round() & 0xFF;
    return '${red.toRadixString(16).padLeft(2, '0')}${green.toRadixString(16).padLeft(2, '0')}${blue.toRadixString(16).padLeft(2, '0')}'.toUpperCase();
  }

  Color _colorFromHex(String value) {
    final parsed = int.tryParse(value, radix: 16) ?? 0;
    return Color(0xFF000000 | parsed);
  }

  Color _parseColor(String hex) {
    final cleaned = hex.replaceAll('#', '');
    final parsed = int.tryParse(cleaned, radix: 16) ?? 0x5AFF96;
    return Color(0xFF000000 | parsed);
  }
}

class _ConnectionStatus extends StatelessWidget {
  const _ConnectionStatus({required this.connected, required this.live});
  final bool connected;
  final bool live;

  @override
  Widget build(BuildContext context) => Row(mainAxisSize: MainAxisSize.min, children: [
        Icon(Icons.circle, size: 9, color: connected ? _accent : const Color(0xFFFF766F)),
        const SizedBox(width: 6),
        Text(connected ? (live ? 'LIVE' : 'ONLINE') : 'OFFLINE', style: const TextStyle(fontSize: 11, letterSpacing: 0.6)),
      ]);
}

class _Metric extends StatelessWidget {
  const _Metric({required this.label, required this.value, required this.detail});
  final String label;
  final String value;
  final String detail;

  @override
  Widget build(BuildContext context) => Card(
        child: Padding(
          padding: const EdgeInsets.all(12),
          child: Column(crossAxisAlignment: CrossAxisAlignment.start, mainAxisAlignment: MainAxisAlignment.center, children: [
            Text(label, style: const TextStyle(color: _muted, fontSize: 12)),
            const SizedBox(height: 4),
            Text(value, maxLines: 1, overflow: TextOverflow.ellipsis, style: const TextStyle(fontSize: 19, fontWeight: FontWeight.w700)),
            Text(detail, maxLines: 1, overflow: TextOverflow.ellipsis, style: const TextStyle(color: _muted, fontSize: 11)),
          ]),
        ),
      );
}
