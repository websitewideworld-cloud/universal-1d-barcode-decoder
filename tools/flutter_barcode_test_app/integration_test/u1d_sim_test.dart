import 'dart:typed_data';

import 'package:flutter_test/flutter_test.dart';
import 'package:integration_test/integration_test.dart';
import 'package:universal_1d_barcode_test_app/ffi/barcode_ffi.dart';

/// Renders run-length widths (starting with a quiet-zone space) into an 8-bit
/// grayscale buffer with 0 = black bar and 255 = white space.
Uint8List _renderRuns(
  List<int> widths, {
  required int width,
  required int height,
  required int scale,
  bool reverse = false,
  bool invert = false,
}) {
  final bg = invert ? 0 : 255;
  final fg = invert ? 255 : 0;
  final buf = Uint8List(width * height)..fillRange(0, width * height, bg);

  var x = 0;
  for (var i = 0; i < widths.length; i++) {
    final idx = reverse ? (widths.length - 1 - i) : i;
    final isBar = idx.isOdd;
    final w = widths[idx] * scale;
    for (var dx = 0; dx < w && x < width; dx++, x++) {
      if (isBar) {
        for (var y = 0; y < height; y++) {
          buf[y * width + x] = fg;
        }
      }
    }
  }
  return buf;
}

/// Codabar "A1B" (decoded payload "1") from tests/unit/test_codabar.c.
const List<int> _codabarA1B = [
  10, 1, 1, 3, 3, 1, 3, 1, 1, 1, 1, 1, 1, //
  3, 3, 1, 1, 1, 3, 1, 3, 1, 1, 3, 10,
];

/// Code 39 "*A1*" (decoded payload "A1") from tests/unit/test_code39.c.
const List<int> _code39A1 = [
  10, 1, 3, 1, 1, 3, 1, 3, 1, 1, 1, 3, 1, 1, 1, 1, 3, 1, 1, 3, 1, //
  3, 1, 1, 3, 1, 1, 1, 1, 3, 1, 1, 3, 1, 1, 3, 1, 3, 1, 1, 10,
];

void main() {
  IntegrationTestWidgetsFlutterBinding.ensureInitialized();

  late BarcodeEngineFfi engine;

  setUpAll(() {
    engine = BarcodeEngineFfi.open();
  });

  tearDownAll(() {
    engine.dispose();
  });

  testWidgets('loads native engine and reports version and formats',
      (tester) async {
    expect(engine.version, isNotEmpty);
    expect(engine.supportedFormatCount, greaterThan(0));
  });

  testWidgets('decodes synthetic Codabar normal, inverted, and 180 deg rotated',
      (tester) async {
    const w = 128;
    const h = 24;

    final normal = _renderRuns(_codabarA1B, width: w, height: h, scale: 2);
    final normalRes = engine.decodeGray(normal, w, h, w);
    expect(normalRes, hasLength(1));
    expect(normalRes.first.format, 33);
    expect(normalRes.first.formatName, 'Codabar');
    expect(normalRes.first.text, '1');
    expect(normalRes.first.orientationDegrees, 0);

    final inverted = _renderRuns(
      _codabarA1B,
      width: w,
      height: h,
      scale: 2,
      invert: true,
    );
    final invertedRes = engine.decodeGray(inverted, w, h, w);
    expect(invertedRes, hasLength(1));
    expect(invertedRes.first.format, 33);
    expect(invertedRes.first.text, '1');

    final reversed = _renderRuns(
      _codabarA1B,
      width: w,
      height: h,
      scale: 2,
      reverse: true,
    );
    final reversedRes = engine.decodeGray(reversed, w, h, w);
    expect(reversedRes, hasLength(1));
    expect(reversedRes.first.format, 33);
    expect(reversedRes.first.text, '1');
    expect(reversedRes.first.orientationDegrees, 180);
  });

  testWidgets('decodes synthetic Code 39 normal and 180 deg rotated',
      (tester) async {
    const w = 192;
    const h = 24;

    final normal = _renderRuns(_code39A1, width: w, height: h, scale: 2);
    final normalRes = engine.decodeGray(normal, w, h, w);
    expect(normalRes, hasLength(1));
    expect(normalRes.first.format, 26);
    expect(normalRes.first.formatName, 'Code 39');
    expect(normalRes.first.text, 'A1');
    expect(normalRes.first.orientationDegrees, 0);

    final reversed = _renderRuns(
      _code39A1,
      width: w,
      height: h,
      scale: 2,
      reverse: true,
    );
    final reversedRes = engine.decodeGray(reversed, w, h, w);
    expect(reversedRes, hasLength(1));
    expect(reversedRes.first.format, 26);
    expect(reversedRes.first.text, 'A1');
    expect(reversedRes.first.orientationDegrees, 180);
  });

  testWidgets('rejects blank white and blank black frames', (tester) async {
    const w = 64;
    const h = 16;

    final white = Uint8List(w * h)..fillRange(0, w * h, 255);
    expect(engine.decodeGray(white, w, h, w), isEmpty);

    final black = Uint8List(w * h);
    expect(engine.decodeGray(black, w, h, w), isEmpty);
  });
}
