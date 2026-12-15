import 'dart:io';
import 'dart:typed_data';
import 'package:barcode/barcode.dart';

void writePgm(String path, Barcode bc, String data, {int width = 320, int height = 80}) {
  final elements = bc.make(data, width: width.toDouble(), height: height.toDouble());
  final img = Uint8List(width * height)..fillRange(0, width * height, 255);
  for (final e in elements) {
    if (e is! BarcodeBar || !e.black) continue;
    final x0 = e.left.floor().clamp(0, width);
    final x1 = (e.left + e.width).ceil().clamp(0, width);
    final y0 = e.top.floor().clamp(0, height);
    final y1 = (e.top + e.height).ceil().clamp(0, height);
    for (var y = y0; y < y1; y++) {
      final row = y * width;
      for (var x = x0; x < x1; x++) {
        img[row + x] = 0;
      }
    }
  }
  final outFile = File(path);
  outFile.parent.createSync(recursive: true);
  final header = 'P5\n$width $height\n255\n'.codeUnits;
  final bytes = BytesBuilder()
    ..add(header)
    ..add(img);
  outFile.writeAsBytesSync(bytes.toBytes());
}

void main(List<String> args) {
  final outDir = args.isNotEmpty ? args[0] : 'tests/test_vectors/generated/dart_barcode';
  final specs = <String, (Barcode, String)>{
    'BARCODE_FORMAT_CODE_128': (Barcode.code128(), 'HELLO128'),
    'BARCODE_FORMAT_GS1_128': (Barcode.gs128(), '(01)00012345678905'),
    'BARCODE_FORMAT_CODE_39': (Barcode.code39(), 'CODE39TEST'),
    'BARCODE_FORMAT_CODE_93': (Barcode.code93(), 'CODE93TEST'),
    'BARCODE_FORMAT_CODABAR': (Barcode.codabar(), 'A123456B'),
    'BARCODE_FORMAT_ITF': (Barcode.itf(), '12345678'),
    'BARCODE_FORMAT_ITF_14': (Barcode.itf14(), '00012345678905'),
    'BARCODE_FORMAT_EAN_13': (Barcode.ean13(), '4006381333931'),
    'BARCODE_FORMAT_EAN_8': (Barcode.ean8(), '96385074'),
    'BARCODE_FORMAT_EAN_5': (Barcode.ean5(), '51295'),
    'BARCODE_FORMAT_EAN_2': (Barcode.ean2(), '12'),
    'BARCODE_FORMAT_UPC_A': (Barcode.upcA(), '036000291452'),
    'BARCODE_FORMAT_UPC_E': (Barcode.upcE(), '01234565'),
    'BARCODE_FORMAT_ISBN_13': (Barcode.isbn(), '9780306406157'),
    'BARCODE_FORMAT_TELEPEN': (Barcode.telepen(), 'HELLO'),
    'BARCODE_FORMAT_ROYAL_MAIL_RM4SCC': (Barcode.rm4scc(), 'BX11LT1A'),
    'BARCODE_FORMAT_POSTNET': (Barcode.postnet(), '12345'),
  };
  var ok = 0;
  for (final entry in specs.entries) {
    try {
      writePgm('$outDir/${entry.key}.pgm', entry.value.$1, entry.value.$2);
      ok++;
    } catch (e) {
      stderr.writeln('SKIP ${entry.key}: $e');
    }
  }
  print('Generated $ok Dart barcode 2.2.9 PGM fixtures in $outDir');
}
