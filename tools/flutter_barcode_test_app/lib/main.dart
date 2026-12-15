import 'dart:convert';
import 'dart:typed_data';
import 'package:flutter/material.dart';
import 'package:flutter/services.dart' show rootBundle;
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

  bool _running = false;
  int _passed = 0;
  int _failed = 0;
  final List<String> _log = [];

  Future<void> _runAutomatedValidation() async {
    if (_engine == null || _running) return;
    setState(() {
      _running = true;
      _passed = 0;
      _failed = 0;
      _log.clear();
    });
    final count = _engine!.supportedFormatCount;
    _log.add('Discovered $count registered C API formats via public C API.');

    final raw = await rootBundle.loadString('assets/validation_fixtures.json');
    final List<dynamic> fixtures = jsonDecode(raw) as List<dynamic>;
    var passed = 0;
    var failed = 0;
    for (final item in fixtures) {
      final f = item as Map<String, dynamic>;
      final name = f['name'] as String;
      final cid = f['c_api_id'] as int;
      final expected = f['expected'] as String;
      final w = f['width'] as int;
      final h = f['height'] as int;
      final gray = base64Decode(f['gray_b64'] as String);
      final sw = Stopwatch()..start();
      final results = _engine!.decodeGray(gray, w, h, w);
      sw.stop();
      final matched = results.any((r) => r.format == cid && r.text == expected);
      if (matched) {
        passed++;
        _log.add('PASS: $name -> "$expected" (${sw.elapsedMilliseconds}ms)');
      } else {
        failed++;
        final got = results.isEmpty
            ? 'none'
            : results.map((r) => '${r.format}:"${r.text}"').join(', ');
        _log.add('FAIL: $name expected "$expected" (fmt=$cid), got $got');
      }
    }

    setState(() {
      _passed = passed;
      _failed = failed;
      _running = false;
    });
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
            const SizedBox(height: 12),
            const Text('Consumes public C API (include/barcode/barcode.h) via Dart FFI.'),
            const SizedBox(height: 16),
            ElevatedButton.icon(
              onPressed: (_engine != null && !_running) ? _runAutomatedValidation : null,
              icon: const Icon(Icons.play_arrow),
              label: const Text('Run All Decoder Tests'),
            ),
            const SizedBox(height: 12),
            Text('Passed: $_passed | Failed: $_failed'),
            const SizedBox(height: 8),
            Expanded(
              child: ListView.builder(
                itemCount: _log.length,
                itemBuilder: (_, i) => Text(_log[i]),
              ),
            ),
          ],
        ),
      ),
    );
  }
}
