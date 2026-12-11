import 'package:flutter_test/flutter_test.dart';
import 'package:led_mask_controller/mask_client.dart';

void main() {
  test('parses auto-cycle, night mode, and release status', () {
    final status = MaskStatus.fromJson(<String, dynamic>{
      'mode': 4,
      'brightness': 30,
      'cap': 70,
      'autoCycle': true,
      'cycleMs': 9000,
      'night': true,
      'nightCap': 9,
      'boots': 12,
      'version': '1.3.0',
      'release': '1.4.0',
    });

    expect(status.mode, 4);
    expect(status.autoCycle, isTrue);
    expect(status.cycleMs, 9000);
    expect(status.night, isTrue);
    expect(status.nightCap, 9);
    expect(status.boots, 12);
    expect(status.version, '1.4.0');
  });

  test('falls back to legacy version when release is missing', () {
    final status = MaskStatus.fromJson(<String, dynamic>{'version': '1.3.0'});
    expect(status.version, '1.3.0');
    expect(status.autoCycle, isFalse);
    expect(status.cycleMs, 15000);
    expect(status.night, isFalse);
    expect(status.nightCap, 12);
  });
}
