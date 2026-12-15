import 'package:flutter/material.dart';
import 'ffi/barcode_ffi.dart';

void main() {
  runApp(const UniversalBarcodeTestApp());
}

class UniversalBarcodeTestApp extends StatelessWidget {
  const UniversalBarcodeTestApp({super.key});

  @override
  Widget build(BuildContext context) {
    return MaterialApp(
      title: 'Universal 1D Barcode Test',
      theme: ThemeData(colorSchemeSeed: Colors.indigo, useMaterial3: true),
      home: const DashboardPage(),
    );
  }
}

class DashboardPage extends StatefulWidget {
  const DashboardPage({super.key});

  @override
  State<DashboardPage> createState() => _DashboardPageState();
}

class _DashboardPageState extends State<DashboardPage> {
  BarcodeEngineFfi? _engine;
  String _status = 'Initializing native library...';

  @override
  void initState() {
    super.initState();
    try {
      _engine = BarcodeEngineFfi.open();
      _status =
          'Loaded v${_engine!.version} (${_engine!.supportedFormatCount} formats)';
    } catch (e) {
      _status = 'Native library not loaded: $e';
    }
  }

  @override
  void dispose() {
    _engine?.dispose();
    super.dispose();
  }

  @override
  Widget build(BuildContext context) {
    return Scaffold(
      appBar: AppBar(title: const Text('Universal 1D Barcode Decoder')),
      body: Padding(
        padding: const EdgeInsets.all(16),
        child: Column(
          crossAxisAlignment: CrossAxisAlignment.start,
          children: [
            Text(_status, style: Theme.of(context).textTheme.titleMedium),
            const SizedBox(height: 16),
            const Text('Consumes public C API (include/barcode/barcode.h) via Dart FFI.'),
          ],
        ),
      ),
    );
  }
}
