# Changelog

All notable changes to this project are documented in this file.

## [Unreleased] — Phase 3 Production Readiness

### Added
- CMake install/export rules (`Universal1D::BarcodeDecoder` via `find_package(Universal1DBarcodeDecoder REQUIRED)`) and `cmake/Universal1DBarcodeDecoderConfig.cmake.in`.
- Standalone external consumer examples: `examples/c_consumer/` (C) and `examples/cpp_consumer/` (C++17).
- Security, malformed-input, pixel-format, deterministic fuzz (250 buffers), and concurrent multi-threaded decode test suite: `tests/unit/test_security_threads.cpp`.
- Real-world camera corpus scaffold: `tests/camera_corpus/README.md` and `tests/camera_corpus/manifest.json` (status: pending physical photo collection).
- Documentation: `docs/API_AND_PACKAGING.md`, `docs/THREAD_SAFETY_AND_SECURITY.md`, `docs/FLUTTER_SCANNER.md`.
- Replaced the Flutter test dashboard with a clean real-time camera barcode scanner (`camera`, `image_picker`, `image`) with centered square frame, background isolate decoding via `BarcodeEngineFfi`, duplicate suppression, and bottom **From Gallery** button.

### Fixed
- Fixed signed 32-bit integer overflow in `convert_to_gray()` (`row_stride < width * bpp`) using `int64_t` and added a 64 MP allocation DoS guard.
- Added `try/catch` exception guards at the C API boundary (`barcode_engine_decode_gray`, `barcode_engine_decode_image`) to return `BARCODE_STATUS_OUT_OF_MEMORY` / `BARCODE_STATUS_INTERNAL_ERROR` safely.

### CI & Repository Cleanup
- Added CMake install + external C/C++ consumer checks and a Linux ASan/UBSan security/thread test job to `.github/workflows/ci.yml`.
- Updated `.gitignore` to exclude generated test vectors, validation result outputs, camera images, fuzz dumps, and `dart_gen/pubspec.lock`.
- Removed generated `tools/barcode_validation/results/latest_results.json` from Git tracking.

## [0.1.0] — Robustness & 81-Format Baseline

- Preserved all 81 registered C API barcode formats (`BARCODE_FORMAT_*`, IDs 1–81).
- Added multi-stage preprocessing (adaptive thresholding, median3, 4× subpixel sharpening, outer-border strip, 90°/180°/270° rotation, gated skew deskew, inverted reflectance, ordered weak fallbacks) and `tools/barcode_validation/robustness.py`.
- Added `docs/ROBUSTNESS_METHODOLOGY.md`, `docs/ROBUSTNESS_RESULTS.md`, `docs/PERFORMANCE_BENCHMARKS.md`, `docs/PLATFORM_VERIFICATION.md`, and `docs/KNOWN_LIMITATIONS.md`.
