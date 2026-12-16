import 'dart:convert';
import 'dart:typed_data';
import 'package:flutter/material.dart';
import 'package:flutter/services.dart' show Clipboard, ClipboardData, rootBundle;
import 'ffi/barcode_ffi.dart';

void main() {
  runApp(const UniversalBarcodeTestApp());
}

class UniversalBarcodeTestApp extends StatelessWidget {
  const UniversalBarcodeTestApp({super.key});

  @override
  Widget build(BuildContext context) {
    return MaterialApp(
      title: 'Universal 1D Barcode Decoder',
      theme: ThemeData(colorSchemeSeed: Colors.indigo, useMaterial3: true),
      home: const DashboardPage(),
    );
  }
}

class FormatValidationEntry {
  FormatValidationEntry({
    required this.name,
    required this.cApiId,
    required this.category,
    required this.generator,
    required this.expected,
    required this.actual,
    required this.status,
    required this.elapsedMs,
    this.notes = '',
  });

  final String name;
  final int cApiId;
  final String category;
  final String generator;
  final String expected;
  final String actual;
  final String status; // PASS, FAIL, GENERATOR_UNAVAILABLE, REFERENCE_UNAVAILABLE
  final double elapsedMs;
  final String notes;

  Map<String, dynamic> toJson() => {
        'name': name,
        'c_api_id': cApiId,
        'category': category,
        'generator': generator,
        'expected': expected,
        'actual': actual,
        'status': status,
        'elapsed_ms': elapsedMs,
        'notes': notes,
      };
}

class ValidationRunSummary {
  ValidationRunSummary({
    required this.timestamp,
    required this.registered,
    required this.passed,
    required this.failed,
    required this.genUnavailable,
    required this.refUnavailable,
    required this.negSafe,
  });

  final DateTime timestamp;
  final int registered;
  final int passed;
  final int failed;
  final int genUnavailable;
  final int refUnavailable;
  final bool negSafe;
}

bool payloadMatches(String name, String decoded, String expected) {
  if (decoded == expected) return true;
  if (name == 'BARCODE_FORMAT_CODABAR' &&
      expected.length >= 2 &&
      decoded == expected.substring(1, expected.length - 1)) {
    return true;
  }
  if (name == 'BARCODE_FORMAT_GS1_128' ||
      name == 'BARCODE_FORMAT_GS1_DATABAR_EXPANDED' ||
      name == 'BARCODE_FORMAT_GS1_DATABAR_EXPANDED_STACKED') {
    final clean = expected
        .replaceAll('(', '')
        .replaceAll(')', '')
        .replaceAll('[', '')
        .replaceAll(']', '');
    if (decoded == clean) return true;
  }
  if (name == 'BARCODE_FORMAT_CODE_39_EXTENDED' &&
      (decoded == expected ||
          (decoded.length == expected.length + 1 &&
              decoded.substring(0, decoded.length - 1) == expected))) {
    return true;
  }
  if (name == 'BARCODE_FORMAT_CODE_32' &&
      decoded.startsWith('A$expected') &&
      decoded.length == 10) {
    return true;
  }
  if (name == 'BARCODE_FORMAT_PZN' &&
      decoded.startsWith('PZN -$expected') &&
      decoded.length == 13) {
    return true;
  }
  if (name == 'BARCODE_FORMAT_LOGMARS' &&
      expected.isNotEmpty &&
      decoded == expected.substring(0, expected.length - 1)) {
    return true;
  }
  if ((name == 'BARCODE_FORMAT_HIBC_CODE39' ||
          name == 'BARCODE_FORMAT_HIBC_CODE128') &&
      decoded == '+$expected') {
    return true;
  }
  if ((name == 'BARCODE_FORMAT_DEUTSCHE_POST_IDENTCODE' ||
          name == 'BARCODE_FORMAT_DEUTSCHE_POST_LEITCODE') &&
      decoded.startsWith(expected) &&
      decoded.length == expected.length + 1) {
    return true;
  }
  if (name == 'BARCODE_FORMAT_ROYAL_MAIL_MAILMARK' &&
      decoded.trimRight() == expected.trimRight()) {
    return true;
  }
  return false;
}

class DashboardPage extends StatefulWidget {
  const DashboardPage({super.key});

  @override
  State<DashboardPage> createState() => _DashboardPageState();
}

class _DashboardPageState extends State<DashboardPage> {
  BarcodeEngineFfi? _engine;
  String _status = 'Initializing native library...';
  bool _running = false;
  int _progressDone = 0;
  int _progressTotal = 0;

  int _registeredCount = 0;
  int _independentCount = 0;
  int _variantCount = 0;
  int _passed = 0;
  int _failed = 0;
  int _genUnavailable = 0;
  int _refUnavailable = 0;
  bool? _negativeSafetyOk;
  String _filter = 'ALL';

  final List<FormatValidationEntry> _entries = [];
  final List<ValidationRunSummary> _history = [];

  @override
  void initState() {
    super.initState();
    try {
      _engine = BarcodeEngineFfi.open();
      _registeredCount = _engine!.supportedFormatCount;
      _status = 'Loaded v${_engine!.version} ($_registeredCount C API formats)';
    } catch (e) {
      _status = 'Native library not loaded: $e';
    }
  }

  Future<void> _runAutomatedValidation() async {
    if (_engine == null || _running) return;
    final raw = await rootBundle.loadString('assets/validation_fixtures.json');
    final List<dynamic> fixtures = jsonDecode(raw) as List<dynamic>;

    setState(() {
      _running = true;
      _progressDone = 0;
      _progressTotal = fixtures.length;
      _passed = 0;
      _failed = 0;
      _genUnavailable = 0;
      _refUnavailable = 0;
      _independentCount = 0;
      _variantCount = 0;
      _negativeSafetyOk = null;
      _entries.clear();
    });

    final count = _engine!.supportedFormatCount;
    var passed = 0;
    var failed = 0;
    var genUnavail = 0;
    var refUnavail = 0;
    var indep = 0;
    var variant = 0;
    final newEntries = <FormatValidationEntry>[];

    for (var idx = 0; idx < fixtures.length; idx++) {
      final f = fixtures[idx] as Map<String, dynamic>;
      final name = f['name'] as String;
      final cid = f['c_api_id'] as int;
      final category = (f['category'] as String?) ?? 'variant';
      final gen = (f['generator'] as String?) ?? 'none';
      final assetStatus = (f['status'] as String?) ?? 'TESTABLE';
      if (category == 'independent') {
        indep++;
      } else {
        variant++;
      }

      if (assetStatus != 'TESTABLE') {
        if (assetStatus == 'REFERENCE_UNAVAILABLE') {
          refUnavail++;
        } else {
          genUnavail++;
        }
        newEntries.add(FormatValidationEntry(
          name: name,
          cApiId: cid,
          category: category,
          generator: gen,
          expected: '',
          actual: '',
          status: assetStatus,
          elapsedMs: 0,
          notes: (f['notes'] as String?) ?? '',
        ));
      } else {
        final expected = f['expected'] as String;
        final w = f['width'] as int;
        final h = f['height'] as int;
        final gray = base64Decode(f['gray_b64'] as String);
        final sw = Stopwatch()..start();
        final results = _engine!.decodeGray(gray, w, h, w);
        sw.stop();
        final ms = sw.elapsedMicroseconds / 1000.0;
        final matched = results
            .any((r) => r.format == cid && payloadMatches(name, r.text, expected));
        final actualDesc = results.isEmpty
            ? 'none'
            : results.map((r) => '${r.format}:${r.text}').join(', ');
        if (matched) {
          passed++;
          newEntries.add(FormatValidationEntry(
            name: name,
            cApiId: cid,
            category: category,
            generator: gen,
            expected: expected,
            actual: actualDesc,
            status: 'PASS',
            elapsedMs: double.parse(ms.toStringAsFixed(2)),
          ));
        } else {
          failed++;
          newEntries.add(FormatValidationEntry(
            name: name,
            cApiId: cid,
            category: category,
            generator: gen,
            expected: expected,
            actual: actualDesc,
            status: 'FAIL',
            elapsedMs: double.parse(ms.toStringAsFixed(2)),
            notes: 'Mismatch or not found',
          ));
        }
      }

      if (idx % 8 == 7 || idx == fixtures.length - 1) {
        setState(() {
          _progressDone = idx + 1;
          _passed = passed;
          _failed = failed;
          _genUnavailable = genUnavail;
          _refUnavailable = refUnavail;
          _independentCount = indep;
          _variantCount = variant;
        });
        await Future<void>.delayed(Duration.zero);
      }
    }

    final blank = Uint8List(64 * 32)..fillRange(0, 64 * 32, 255);
    final black = Uint8List(64 * 32);
    final negOk = _engine!.decodeGray(blank, 64, 32, 64).isEmpty &&
        _engine!.decodeGray(black, 64, 32, 64).isEmpty;

    setState(() {
      _registeredCount = count;
      _entries
        ..clear()
        ..addAll(newEntries);
      _negativeSafetyOk = negOk;
      _running = false;
      _history.insert(
        0,
        ValidationRunSummary(
          timestamp: DateTime.now(),
          registered: count,
          passed: passed,
          failed: failed,
          genUnavailable: genUnavail,
          refUnavailable: refUnavail,
          negSafe: negOk,
        ),
      );
    });
  }

  String _buildJsonReport() {
    return const JsonEncoder.withIndent('  ').convert({
      'version': _engine?.version ?? 'unknown',
      'registered_formats': _registeredCount,
      'independent_symbologies': _independentCount,
      'variants_and_conventions': _variantCount,
      'passed': _passed,
      'failed': _failed,
      'generator_unavailable': _genUnavailable,
      'reference_unavailable': _refUnavailable,
      'negative_safety_ok': _negativeSafetyOk,
      'results': _entries.map((e) => e.toJson()).toList(),
    });
  }

  String _buildMarkdownReport() {
    final buf = StringBuffer()
      ..writeln('# Android FFI Validation Report')
      ..writeln('')
      ..writeln('- Registered C API formats: $_registeredCount')
      ..writeln('- Passed: $_passed | Failed: $_failed')
      ..writeln(
          '- Generator unavailable: $_genUnavailable | Reference unavailable: $_refUnavailable')
      ..writeln('- Negative safety checks: $_negativeSafetyOk')
      ..writeln('')
      ..writeln('| Format | ID | Generator | Expected | Actual | ms | Status |')
      ..writeln('|---|---:|---|---|---|---:|---|');
    for (final e in _entries) {
      buf.writeln(
          '| `${e.name}` | ${e.cApiId} | ${e.generator} | `${e.expected}` | `${e.actual}` | ${e.elapsedMs} | ${e.status} |');
    }
    return buf.toString();
  }

  void _showExportDialog(bool asJson) {
    final content = asJson ? _buildJsonReport() : _buildMarkdownReport();
    Clipboard.setData(ClipboardData(text: content));
    showDialog<void>(
      context: context,
      builder: (ctx) => AlertDialog(
        title: Text(asJson ? 'JSON Report (Copied)' : 'Markdown Report (Copied)'),
        content: SizedBox(
          width: double.maxFinite,
          height: 320,
          child: SingleChildScrollView(
            child: SelectableText(
              content,
              style: const TextStyle(fontFamily: 'monospace', fontSize: 11),
            ),
          ),
        ),
        actions: [
          TextButton(
            onPressed: () => Navigator.of(ctx).pop(),
            child: const Text('Close'),
          ),
        ],
      ),
    );
  }

  List<FormatValidationEntry> get _filteredEntries {
    if (_filter == 'ALL') return _entries;
    return _entries.where((e) => e.status == _filter).toList();
  }

  @override
  void dispose() {
    _engine?.dispose();
    super.dispose();
  }

  @override
  Widget build(BuildContext context) {
    final visible = _filteredEntries;
    return Scaffold(
      appBar: AppBar(
        title: const Text('Universal 1D Barcode Decoder'),
        actions: [
          if (_entries.isNotEmpty) ...[
            IconButton(
              tooltip: 'Export JSON',
              onPressed: () => _showExportDialog(true),
              icon: const Icon(Icons.data_object),
            ),
            IconButton(
              tooltip: 'Export Markdown',
              onPressed: () => _showExportDialog(false),
              icon: const Icon(Icons.description),
            ),
          ],
        ],
      ),
      body: Padding(
        padding: const EdgeInsets.all(12),
        child: Column(
          crossAxisAlignment: CrossAxisAlignment.start,
          children: [
            Text(_status, style: Theme.of(context).textTheme.titleMedium),
            const SizedBox(height: 8),
            Wrap(
              spacing: 8,
              runSpacing: 6,
              children: [
                ElevatedButton.icon(
                  onPressed:
                      (_engine != null && !_running) ? _runAutomatedValidation : null,
                  icon: const Icon(Icons.play_arrow),
                  label: const Text('Run All Decoder Tests'),
                ),
                Chip(label: Text('Registered: $_registeredCount')),
                Chip(label: Text('Indep: $_independentCount | Var: $_variantCount')),
                Chip(
                  backgroundColor: Colors.green.shade100,
                  label: Text('Pass: $_passed'),
                ),
                Chip(
                  backgroundColor:
                      _failed > 0 ? Colors.red.shade100 : Colors.grey.shade200,
                  label: Text('Fail: $_failed'),
                ),
                Chip(label: Text('Unavail: ${_genUnavailable + _refUnavailable}')),
                if (_negativeSafetyOk != null)
                  Chip(
                    backgroundColor: _negativeSafetyOk!
                        ? Colors.green.shade100
                        : Colors.red.shade100,
                    label: Text(
                        'NegSafety: ${_negativeSafetyOk! ? "PASS" : "FAIL"}'),
                  ),
              ],
            ),
            if (_running && _progressTotal > 0) ...[
              const SizedBox(height: 8),
              LinearProgressIndicator(value: _progressDone / _progressTotal),
              Text('Validating $_progressDone / $_progressTotal formats...'),
            ],
            if (_entries.isNotEmpty) ...[
              const SizedBox(height: 8),
              SingleChildScrollView(
                scrollDirection: Axis.horizontal,
                child: Row(
                  children: [
                    for (final f in [
                      'ALL',
                      'PASS',
                      'FAIL',
                      'GENERATOR_UNAVAILABLE',
                      'REFERENCE_UNAVAILABLE'
                    ])
                      Padding(
                        padding: const EdgeInsets.only(right: 6),
                        child: ChoiceChip(
                          label: Text(f),
                          selected: _filter == f,
                          onSelected: (_) => setState(() => _filter = f),
                        ),
                      ),
                  ],
                ),
              ),
            ],
            if (_history.isNotEmpty)
              Padding(
                padding: const EdgeInsets.symmetric(vertical: 4),
                child: Text(
                  'Latest run (${_history.first.timestamp.toIso8601String().substring(11, 19)}): '
                  '${_history.first.passed} passed, ${_history.first.failed} failed, '
                  '${_history.first.genUnavailable + _history.first.refUnavailable} unverified '
                  '(History runs: ${_history.length})',
                  style: Theme.of(context).textTheme.bodySmall,
                ),
              ),
            const Divider(),
            Expanded(
              child: ListView.builder(
                itemCount: visible.length,
                itemBuilder: (_, i) {
                  final e = visible[i];
                  final isPass = e.status == 'PASS';
                  final isFail = e.status == 'FAIL';
                  return ListTile(
                    dense: true,
                    leading: Icon(
                      isPass
                          ? Icons.check_circle
                          : (isFail ? Icons.error : Icons.info_outline),
                      color: isPass
                          ? Colors.green
                          : (isFail ? Colors.red : Colors.orange),
                    ),
                    title: Text('${e.name} (#${e.cApiId})'),
                    subtitle: Text(
                      e.status == 'PASS' || e.status == 'FAIL'
                          ? '[${e.generator}] exp="${e.expected}" -> ${e.actual} (${e.elapsedMs}ms)'
                          : '${e.status}: ${e.notes}',
                    ),
                  );
                },
              ),
            ),
          ],
        ),
      ),
    );
  }
}
