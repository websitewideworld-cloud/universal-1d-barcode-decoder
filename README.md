# Universal 1D Barcode Decoder Library Research

This repository is an evidence-first foundation for a standalone, cross-platform 1D barcode decoding engine.

## Current status

The workspace is in repository and license review. No upstream decoder source has been integrated into the planned engine, and no format is marked implemented or tested without evidence.

## Planned layout

- `third_party/`: independent upstream source directories
- `research/`: licenses, capability evidence, dependencies, builds, and architecture
- `tests/`: independent test images and decoded results
- `adapters/`: future decoder adapters
- `include/` and `src/`: future engine API and implementation

## Core requirements

Native C/C++ implementation, CMake builds, a versioned C API, offline decoding, caller-supplied pixels, clear memory ownership, thread-safe operation where supported, and Android/iOS/desktop cross-platform compatibility.

## Production rule

No decoder claim is based solely on an enum, README list, encoder, or encoder/decoder round trip.

## Symbology status

Only formats implemented and tested independently by this project are listed as verified. Upstream ZXing-C++ or AnyDCode support is not project support. The current status is maintained in [docs/symbology_status.md](docs/symbology_status.md).
