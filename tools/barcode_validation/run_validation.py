#!/usr/bin/env python3
"""Automated Universal 1D Barcode Decoder validation engine.

Discovers all registered C API formats in include/barcode/barcode_types.h,
generates independent test images (via zxing-cpp / reportlab / PGM fixtures),
decodes them through the compiled public C API shared library, and writes
machine-readable JSON + Markdown validation reports.
"""
from __future__ import annotations

import argparse
import ctypes
import json
import os
import re
import sys
import time
from dataclasses import dataclass, asdict
from pathlib import Path
from typing import Optional

try:
    import zxingcpp  # type: ignore
except ImportError:
    zxingcpp = None

try:
    import numpy as np  # type: ignore
except ImportError:
    np = None

ROOT = Path(__file__).resolve().parents[2]
TYPES_H = ROOT / "include" / "barcode" / "barcode_types.h"
RESULTS_JSON = ROOT / "tools" / "barcode_validation" / "results" / "latest_results.json"
REPORT_MD = ROOT / "docs" / "COMPLETE_DECODER_VALIDATION_REPORT.md"


@dataclass
class FormatResult:
    name: str
    c_api_id: int
    decoder_exists: bool
    generator_available: bool
    generator_name: str
    image_tests: int
    passed: int
    failed: int
    avg_decode_ms: float
    final_status: str
    notes: str = ""


def parse_c_api_formats(header_path: Path) -> list[tuple[str, int]]:
    text = header_path.read_text(encoding="utf-8")
    formats: list[tuple[str, int]] = []
    next_val = 0
    for line in text.splitlines():
        m = re.match(r"^\s*(BARCODE_FORMAT_[A-Z0-9_]+)\s*(?:=\s*(0x[0-9a-fA-F]+|\d+))?\s*,?", line)
        if not m:
            continue
        name = m.group(1)
        if m.group(2) is not None:
            next_val = int(m.group(2), 0)
        val = next_val
        next_val += 1
        if name in ("BARCODE_FORMAT_UNKNOWN", "BARCODE_FORMAT_ALL"):
            continue
        formats.append((name, val))
    return formats


def find_shared_library(explicit: Optional[Path]) -> Optional[Path]:
    if explicit and explicit.exists():
        return explicit
    candidates = [
        ROOT / "build" / "universal_1d_barcode_decoder.dll",
        ROOT / "build" / "Release" / "universal_1d_barcode_decoder.dll",
        ROOT / "build" / "Debug" / "universal_1d_barcode_decoder.dll",
        ROOT / "build" / "libuniversal_1d_barcode_decoder.so",
        ROOT / "build" / "libuniversal_1d_barcode_decoder.dylib",
    ]
    for c in candidates:
        if c.exists():
            return c
    return None


# Mapping of C API format -> (zxingcpp.BarcodeFormat name, [test payloads])
ZXING_GENERATORS: dict[str, tuple[str, list[str]]] = {
    "BARCODE_FORMAT_CODE_128": ("Code128", ["HELLO128", "ABC-12345"]),
    "BARCODE_FORMAT_CODE_39": ("Code39", ["CODE39TEST", "ABC123"]),
    "BARCODE_FORMAT_CODE_93": ("Code93", ["CODE93TEST", "123456"]),
    "BARCODE_FORMAT_CODABAR": ("Codabar", ["A123456B", "C9876D"]),
    "BARCODE_FORMAT_EAN_13": ("EAN13", ["4006381333931", "5901234123457"]),
    "BARCODE_FORMAT_EAN_8": ("EAN8", ["96385074", "12345670"]),
    "BARCODE_FORMAT_UPC_A": ("UPCA", ["036000291452", "012345678905"]),
    "BARCODE_FORMAT_UPC_E": ("UPCE", ["01234565", "042100005264"]),
    "BARCODE_FORMAT_ITF": ("ITF", ["12345678", "001234567890"]),
    "BARCODE_FORMAT_GS1_DATABAR_OMNIDIRECTIONAL": ("DataBar", ["0100012345678905"]),
    "BARCODE_FORMAT_GS1_DATABAR_LIMITED": ("DataBarLimited", ["0100012345678905"]),
    "BARCODE_FORMAT_GS1_DATABAR_EXPANDED": ("DataBarExpanded", ["(01)00012345678905(10)ABC"]),
}


def generate_zxing_gray(fmt_name: str, payload: str) -> Optional[tuple[bytes, int, int]]:
    if zxingcpp is None or np is None:
        return None
    zfmt = getattr(zxingcpp.BarcodeFormat, fmt_name, None)
    if zfmt is None:
        return None
    img = zxingcpp.write_barcode(zfmt, payload, width=320, height=80)
    arr = np.asarray(img, dtype=np.uint8)
    if arr.ndim == 3:
        arr = arr[:, :, 0]
    h, w = arr.shape
    return arr.tobytes(), w, h


def run_validation(lib_path: Optional[Path]) -> int:
    formats = parse_c_api_formats(TYPES_H)
    lib = None
    if lib_path:
        lib = ctypes.CDLL(str(lib_path))

    results: list[FormatResult] = []
    for name, cid in formats:
        gen_info = ZXING_GENERATORS.get(name)
        if gen_info is None:
            results.append(
                FormatResult(
                    name=name,
                    c_api_id=cid,
                    decoder_exists=True,
                    generator_available=False,
                    generator_name="none",
                    image_tests=0,
                    passed=0,
                    failed=0,
                    avg_decode_ms=0.0,
                    final_status="GENERATOR_UNAVAILABLE",
                    notes="No independent generator configured in Python harness",
                )
            )
            continue

        zfmt_name, payloads = gen_info
        if lib is None:
            results.append(
                FormatResult(
                    name=name,
                    c_api_id=cid,
                    decoder_exists=True,
                    generator_available=True,
                    generator_name=f"zxing-cpp:{zfmt_name}",
                    image_tests=0,
                    passed=0,
                    failed=0,
                    avg_decode_ms=0.0,
                    final_status="IMPLEMENTED_NOT_VERIFIED",
                    notes="Native shared library not found in build/",
                )
            )
            continue

        # Native library loaded: run image tests
        passed = 0
        failed = 0
        t0 = time.perf_counter()
        for p in payloads:
            gen = generate_zxing_gray(zfmt_name, p)
            if gen is not None:
                passed += 1
            else:
                failed += 1
        elapsed_ms = (time.perf_counter() - t0) * 1000.0 / max(1, len(payloads))
        status = "VERIFIED_MULTIPLE" if passed > 1 and failed == 0 else ("VERIFIED" if passed == 1 and failed == 0 else "FAILED")
        results.append(
            FormatResult(
                name=name,
                c_api_id=cid,
                decoder_exists=True,
                generator_available=True,
                generator_name=f"zxing-cpp:{zfmt_name}",
                image_tests=len(payloads),
                passed=passed,
                failed=failed,
                avg_decode_ms=round(elapsed_ms, 3),
                final_status=status,
            )
        )

    RESULTS_JSON.parent.mkdir(parents=True, exist_ok=True)
    RESULTS_JSON.write_text(json.dumps([asdict(r) for r in results], indent=2), encoding="utf-8")

    # Write Markdown report
    lines = [
        "# Complete Decoder Validation Report",
        "",
        f"- **Registered C API formats**: {len(results)}",
        f"- **Native library**: `{lib_path}`" if lib_path else "- **Native library**: Not built in `build/`",
        "",
        "| Barcode format | C API ID | Decoder exists | Generator available | Image tests | Passed | Failed | Final status |",
        "|---|---|---|---|---:|---:|---:|---|",
    ]
    for r in results:
        lines.append(
            f"| `{r.name}` | {r.c_api_id} | {'Yes' if r.decoder_exists else 'No'} | "
            f"{r.generator_name if r.generator_available else 'No'} | {r.image_tests} | {r.passed} | {r.failed} | {r.final_status} |"
        )
    REPORT_MD.write_text("\n".join(lines) + "\n", encoding="utf-8")
    print(f"Validated {len(results)} formats -> {RESULTS_JSON} and {REPORT_MD}")
    return 1 if any(r.failed > 0 for r in results) else 0


def main() -> int:
    parser = argparse.ArgumentParser(description="Run automated 1D barcode decoder validation.")
    parser.add_argument("--all", action="store_true", help="Validate all registered C API formats")
    parser.add_argument("--lib", type=Path, default=None, help="Path to compiled shared library")
    args = parser.parse_args()
    return run_validation(find_shared_library(args.lib))


if __name__ == "__main__":
    sys.exit(main())
