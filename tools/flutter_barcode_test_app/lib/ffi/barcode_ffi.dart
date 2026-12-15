import 'dart:ffi';
import 'dart:io';
import 'dart:typed_data';
import 'package:ffi/ffi.dart';

final class BarcodeRect extends Struct {
  @Int32()
  external int x;
  @Int32()
  external int y;
  @Int32()
  external int width;
  @Int32()
  external int height;
}

final class BarcodeResultNative extends Struct {
  @Int32()
  external int format;
  external Pointer<Uint8> payload;
  @Size()
  external int payloadLength;
  external Pointer<Utf8> text;
  @Int32()
  external int orientationDegrees;
  external BarcodeRect boundingBox;
  external Pointer<Utf8> decoderId;
}

class DecodedBarcode {
  DecodedBarcode({
    required this.format,
    required this.text,
    required this.orientationDegrees,
    required this.decoderId,
  });

  final int format;
  final String text;
  final int orientationDegrees;
  final String decoderId;
}

class BarcodeEngineFfi {
  BarcodeEngineFfi._(this._lib) {
    _getVersion = _lib.lookupFunction<Pointer<Utf8> Function(), Pointer<Utf8> Function()>(
        'barcode_engine_get_version');
    _create = _lib.lookupFunction<Pointer<Void> Function(), Pointer<Void> Function()>(
        'barcode_engine_create');
    _destroy = _lib.lookupFunction<Void Function(Pointer<Void>), void Function(Pointer<Void>)>(
        'barcode_engine_destroy');
    _decodeGray = _lib.lookupFunction<
        Int32 Function(Pointer<Void>, Pointer<Uint8>, Int32, Int32, Int32,
            Pointer<Pointer<Void>>),
        int Function(Pointer<Void>, Pointer<Uint8>, int, int, int,
            Pointer<Pointer<Void>>)>('barcode_engine_decode_gray');
    _getResultCount = _lib.lookupFunction<Size Function(Pointer<Void>), int Function(Pointer<Void>)>(
        'barcode_engine_get_result_count');
    _getResult = _lib.lookupFunction<
        Int32 Function(Pointer<Void>, Size, Pointer<BarcodeResultNative>),
        int Function(Pointer<Void>, int, Pointer<BarcodeResultNative>)>(
        'barcode_engine_get_result');
    _freeResults = _lib.lookupFunction<Void Function(Pointer<Void>), void Function(Pointer<Void>)>(
        'barcode_engine_free_results');
    _getSupportedFormats = _lib.lookupFunction<
        Size Function(Pointer<Int32>, Size), int Function(Pointer<Int32>, int)>(
        'barcode_engine_get_supported_formats');
    _engine = _create();
  }

  static BarcodeEngineFfi open() {
    final String libName;
    if (Platform.isAndroid || Platform.isLinux) {
      libName = 'libuniversal_1d_barcode_decoder.so';
    } else if (Platform.isWindows) {
      libName = 'universal_1d_barcode_decoder.dll';
    } else if (Platform.isMacOS || Platform.isIOS) {
      libName = 'libuniversal_1d_barcode_decoder.dylib';
    } else {
      throw UnsupportedError('Unsupported platform');
    }
    return BarcodeEngineFfi._(DynamicLibrary.open(libName));
  }

  final DynamicLibrary _lib;
  late final Pointer<Void> _engine;

  late final Pointer<Utf8> Function() _getVersion;
  late final Pointer<Void> Function() _create;
  late final void Function(Pointer<Void>) _destroy;
  late final int Function(
          Pointer<Void>, Pointer<Uint8>, int, int, int, Pointer<Pointer<Void>>)
      _decodeGray;
  late final int Function(Pointer<Void>) _getResultCount;
  late final int Function(Pointer<Void>, int, Pointer<BarcodeResultNative>) _getResult;
  late final void Function(Pointer<Void>) _freeResults;
  late final int Function(Pointer<Int32>, int) _getSupportedFormats;

  String get version => _getVersion().toDartString();

  int get supportedFormatCount => _getSupportedFormats(nullptr, 0);

  List<DecodedBarcode> decodeGray(Uint8List grayPixels, int width, int height, int stride) {
    final pxPtr = calloc<Uint8>(grayPixels.length);
    final outListPtr = calloc<Pointer<Void>>();
    final resPtr = calloc<BarcodeResultNative>();
    try {
      pxPtr.asTypedList(grayPixels.length).setAll(0, grayPixels);
      final status = _decodeGray(_engine, pxPtr, width, height, stride, outListPtr);
      final results = <DecodedBarcode>[];
      if (status == 0 && outListPtr.value != nullptr) {
        final count = _getResultCount(outListPtr.value);
        for (int i = 0; i < count; i++) {
          if (_getResult(outListPtr.value, i, resPtr) == 0) {
            results.add(DecodedBarcode(
              format: resPtr.ref.format,
              text: resPtr.ref.text.toDartString(),
              orientationDegrees: resPtr.ref.orientationDegrees,
              decoderId: resPtr.ref.decoderId.toDartString(),
            ));
          }
        }
      }
      if (outListPtr.value != nullptr) {
        _freeResults(outListPtr.value);
      }
      return results;
    } finally {
      calloc.free(pxPtr);
      calloc.free(outListPtr);
      calloc.free(resPtr);
    }
  }

  void dispose() => _destroy(_engine);
}
