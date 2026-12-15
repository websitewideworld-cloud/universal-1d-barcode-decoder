#!/usr/bin/env python3
"""Automated Universal 1D Barcode Decoder validation engine.

Discovers all registered C API formats in include/barcode/barcode_types.h,
generates independent test images (via zxing-cpp / reportlab / PGM fixtures),
decodes them through the compiled public C API shared library, and writes
machine-readable JSON + Markdown validation reports.
"""
from __future__ import annotations

import argparse
import base64
import ctypes
import json
import os
import re
import shutil
import subprocess
import sys
import tempfile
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

try:
    from reportlab.graphics.barcode import createBarcodeDrawing  # type: ignore
    from reportlab.graphics.shapes import Rect, Group  # type: ignore
    from PIL import Image, ImageDraw  # type: ignore
except ImportError:
    createBarcodeDrawing = None
    Rect = None
    Group = None
    Image = None
    ImageDraw = None

ROOT = Path(__file__).resolve().parents[2]
TYPES_H = ROOT / "include" / "barcode" / "barcode_types.h"
RESULTS_JSON = ROOT / "tools" / "barcode_validation" / "results" / "latest_results.json"
REPORT_MD = ROOT / "docs" / "COMPLETE_DECODER_VALIDATION_REPORT.md"
FLUTTER_FIXTURES = ROOT / "tools" / "flutter_barcode_test_app" / "assets" / "validation_fixtures.json"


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
    "BARCODE_FORMAT_CODE_39_EXTENDED": ("Code39Ext", ["Hello123", "Test-39"]),
    "BARCODE_FORMAT_CODE_93": ("Code93", ["CODE93TEST", "123456"]),
    "BARCODE_FORMAT_CODABAR": ("Codabar", ["A123456B", "C9876D"]),
    "BARCODE_FORMAT_EAN_13": ("EAN13", ["4006381333931", "5901234123457"]),
    "BARCODE_FORMAT_EAN_8": ("EAN8", ["96385074", "12345670"]),
    "BARCODE_FORMAT_EAN_2": ("EAN2", ["12", "45"]),
    "BARCODE_FORMAT_EAN_5": ("EAN5", ["51295", "90000"]),
    "BARCODE_FORMAT_UPC_A": ("UPCA", ["036000291452", "012345678905"]),
    "BARCODE_FORMAT_UPC_E": ("UPCE", ["01234565", "04210007"]),
    "BARCODE_FORMAT_ITF": ("ITF", ["12345678", "001234567890"]),
    "BARCODE_FORMAT_ITF_14": ("ITF14", ["00012345678905", "10012345678902"]),
    "BARCODE_FORMAT_CODE_32": ("Code32", ["12345678"]),
    "BARCODE_FORMAT_PZN": ("PZN", ["1234567"]),
    "BARCODE_FORMAT_DX_FILM_EDGE": ("DXFilmEdge", ["010011"]),
    "BARCODE_FORMAT_TELEPEN": ("Telepen", ["HELLO", "TELEPEN"]),
    "BARCODE_FORMAT_TELEPEN_NUMERIC": ("TelepenNumeric", ["123456", "987654"]),
    "BARCODE_FORMAT_GS1_DATABAR_OMNIDIRECTIONAL": ("DataBar", ["0100012345678905"]),
    "BARCODE_FORMAT_GS1_DATABAR_LIMITED": ("DataBarLimited", ["0100012345678905"]),
    "BARCODE_FORMAT_GS1_DATABAR_EXPANDED": ("DataBarExpanded", ["(01)00012345678905(10)ABC"]),
    "BARCODE_FORMAT_GS1_DATABAR_STACKED": ("DataBarStk", ["0100012345678905"]),
    "BARCODE_FORMAT_GS1_DATABAR_STACKED_OMNI": ("DataBarStkOmni", ["0100012345678905"]),
    "BARCODE_FORMAT_GS1_DATABAR_EXPANDED_STACKED": ("DataBarExpStk", ["(01)00012345678905"]),
    "BARCODE_FORMAT_ISBN_13": ("ISBN", ["9780306406157"]),
    "BARCODE_FORMAT_JAN_13": ("EAN13", ["4901234567894"]),
}

# Mapping of C API format -> (zint symbology id, [payloads])
ZINT_GENERATORS: dict[str, tuple[int, list[str]]] = {
    "BARCODE_FORMAT_CODE_11": (1, ["123456", "987654"]),
    "BARCODE_FORMAT_CODE_2_OF_5_STANDARD": (2, ["123456", "987654"]),
    "BARCODE_FORMAT_ITF": (3, ["12345678", "001234567890"]),
    "BARCODE_FORMAT_CODE_2_OF_5_IATA": (4, ["123456", "987654"]),
    "BARCODE_FORMAT_CODE_2_OF_5_DATA_LOGIC": (6, ["123456", "987654"]),
    "BARCODE_FORMAT_CODE_2_OF_5_INDUSTRIAL": (7, ["123456", "987654"]),
    "BARCODE_FORMAT_CODE_39": (8, ["CODE39TEST", "ABC123"]),
    "BARCODE_FORMAT_CODE_39_EXTENDED": (9, ["Hello123", "Test-39"]),
    "BARCODE_FORMAT_GS1_128": (16, ["[01]00012345678905"]),
    "BARCODE_FORMAT_CODABAR": (18, ["A123456B", "C9876D"]),
    "BARCODE_FORMAT_CODE_128": (20, ["HELLO128", "ABC-12345"]),
    "BARCODE_FORMAT_DEUTSCHE_POST_LEITCODE": (21, ["1234567890123"]),
    "BARCODE_FORMAT_DEUTSCHE_POST_IDENTCODE": (22, ["12345678901"]),
    "BARCODE_FORMAT_CODE_16K": (23, ["CODE16KTEST"]),
    "BARCODE_FORMAT_CODE_49": (24, ["CODE49TEST"]),
    "BARCODE_FORMAT_CODE_93": (25, ["CODE93TEST"]),
    "BARCODE_FORMAT_FLATTERMARKEN": (28, ["123456"]),
    "BARCODE_FORMAT_GS1_DATABAR_OMNIDIRECTIONAL": (29, ["0100012345678905"]),
    "BARCODE_FORMAT_GS1_DATABAR_LIMITED": (30, ["0100012345678905"]),
    "BARCODE_FORMAT_GS1_DATABAR_EXPANDED": (31, ["[01]00012345678905"]),
    "BARCODE_FORMAT_TELEPEN": (32, ["HELLO"]),
    "BARCODE_FORMAT_POSTNET": (40, ["12345", "902101234"]),
    "BARCODE_FORMAT_BRAZILIAN_CEPNET": (40, ["12345678"]),
    "BARCODE_FORMAT_MSI_PLESSEY": (47, ["1234567"]),
    "BARCODE_FORMAT_FIM": (49, ["A", "C"]),
    "BARCODE_FORMAT_LOGMARS": (50, ["LOGMARS1K"]),
    "BARCODE_FORMAT_PHARMACODE_ONE_TRACK": (51, ["1234", "9999"]),
    "BARCODE_FORMAT_PZN": (52, ["1234567"]),
    "BARCODE_FORMAT_PHARMACODE_TWO_TRACK": (53, ["12345"]),
    "BARCODE_FORMAT_AUSTRALIA_POST_STANDARD": (63, ["12345678"]),
    "BARCODE_FORMAT_AUSTRALIA_POST_REPLY_PAID": (64, ["12345678"]),
    "BARCODE_FORMAT_AUSTRALIA_POST_ROUTING": (65, ["12345678"]),
    "BARCODE_FORMAT_AUSTRALIA_POST_REDIRECTION": (66, ["12345678"]),
    "BARCODE_FORMAT_ROYAL_MAIL_RM4SCC": (70, ["BX11LT1A"]),
    "BARCODE_FORMAT_VIN": (73, ["1M8GDM9AXKP042788"]),
    "BARCODE_FORMAT_CODABLOCK_F": (74, ["CODABLOCKF"]),
    "BARCODE_FORMAT_JAPAN_POST": (76, ["1000001"]),
    "BARCODE_FORMAT_KOREA_POST": (77, ["123456"]),
    "BARCODE_FORMAT_USPS_PLANET": (82, ["12345678901"]),
    "BARCODE_FORMAT_USPS_INTELLIGENT_MAIL": (85, ["01234567094987654321-01234567891"]),
    "BARCODE_FORMAT_PLESSEY": (86, ["123456"]),
    "BARCODE_FORMAT_TELEPEN_NUMERIC": (87, ["123456"]),
    "BARCODE_FORMAT_ITF_14": (89, ["00012345678905"]),
    "BARCODE_FORMAT_DUTCH_POST_KIX": (90, ["1234AB"]),
    "BARCODE_FORMAT_DAFT": (93, ["DAFTDAFT"]),
    "BARCODE_FORMAT_DPD": (96, ["%000123456789012345678901234"]),
    "BARCODE_FORMAT_HIBC_CODE39": (99, ["A123BJC5D6E71"]),
    "BARCODE_FORMAT_HIBC_CODE128": (98, ["A123BJC5D6E71"]),
    "BARCODE_FORMAT_ROYAL_MAIL_MAILMARK": (121, ["01000000000000000000000000"]),
    "BARCODE_FORMAT_CODE_32": (129, ["12345678"]),
    "BARCODE_FORMAT_CHANNEL_CODE": (140, ["123"]),
    "BARCODE_FORMAT_BC412": (146, ["BC412"]),
}


REPORTLAB_GENERATORS: dict[str, tuple[str, list[str]]] = {
    "BARCODE_FORMAT_CODE_11": ("Code11", ["123456", "987654"]),
    "BARCODE_FORMAT_CODE_39_EXTENDED": ("Extended39", ["Hello123", "Test-39"]),
    "BARCODE_FORMAT_CODE_93_EXTENDED": ("Extended93", ["Hello93", "Test-93"]),
    "BARCODE_FORMAT_MSI_PLESSEY": ("MSI", ["1234567", "9876543"]),
    "BARCODE_FORMAT_POSTNET": ("POSTNET", ["12345", "902101234"]),
    "BARCODE_FORMAT_FIM": ("FIM", ["A", "C"]),
    "BARCODE_FORMAT_EAN_5": ("EAN5", ["51295", "90000"]),
}


def _draw_rl_node(node: object, draw: object, scale: float, height: int) -> None:
    if Group is not None and isinstance(node, Group):
        for child in node.contents:
            _draw_rl_node(child, draw, scale, height)
    elif Rect is not None and isinstance(node, Rect):
        if node.fillColor is not None:
            x0 = int(round(node.x * scale))
            x1 = max(x0, int(round((node.x + node.width) * scale)) - 1)
            y0 = int(round(height - (node.y + node.height) * scale))
            y1 = max(y0, int(round(height - node.y * scale)) - 1)
            draw.rectangle([x0, y0, x1, y1], fill=0)  # type: ignore[attr-defined]
    elif hasattr(node, "draw") and callable(getattr(node, "draw")):
        _draw_rl_node(node.draw(), draw, scale, height)  # type: ignore[attr-defined]


def generate_reportlab_gray(rl_name: str, payload: str) -> Optional[tuple[bytes, int, int]]:
    if createBarcodeDrawing is None or Image is None or ImageDraw is None or np is None:
        return None
    kw = {"barHeight": 60, "quiet": True}
    if rl_name == "MSI":
        kw["checksum"] = 1
    d = createBarcodeDrawing(rl_name, value=payload, **kw)
    scale = 6.0
    w = max(1, int(round(d.width * scale)))
    h = max(1, int(round(d.height * scale)))
    img = Image.new("L", (w, h), 255)
    draw = ImageDraw.Draw(img)
    for item in d.contents:
        _draw_rl_node(item, draw, scale, h)
    arr = np.asarray(img, dtype=np.uint8)
    return arr.tobytes(), w, h


def generate_zint_gray(zint_id: int, payload: str) -> Optional[tuple[bytes, int, int]]:
    zint_bin = shutil.which("zint")
    if zint_bin is None or Image is None or np is None:
        return None
    with tempfile.TemporaryDirectory() as td:
        out_bmp = Path(td) / "out.bmp"
        proc = subprocess.run(
            [zint_bin, "-b", str(zint_id), "-d", payload, "--filetype=BMP", "-o", str(out_bmp)],
            capture_output=True,
            text=True,
        )
        if proc.returncode != 0 or not out_bmp.exists():
            return None
        pil_img = Image.open(out_bmp).convert("L")
        arr = np.asarray(pil_img, dtype=np.uint8)
        h, w = arr.shape
        return arr.tobytes(), w, h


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


class BarcodeRect(ctypes.Structure):
    _fields_ = [
        ("x", ctypes.c_int32),
        ("y", ctypes.c_int32),
        ("width", ctypes.c_int32),
        ("height", ctypes.c_int32),
    ]


class BarcodeResultNative(ctypes.Structure):
    _fields_ = [
        ("format", ctypes.c_int32),
        ("payload", ctypes.POINTER(ctypes.c_uint8)),
        ("payload_length", ctypes.c_size_t),
        ("text", ctypes.c_char_p),
        ("orientation_degrees", ctypes.c_int32),
        ("bounding_box", BarcodeRect),
        ("decoder_id", ctypes.c_char_p),
    ]


def bind_c_api(lib: ctypes.CDLL) -> None:
    lib.barcode_engine_create.restype = ctypes.c_void_p
    lib.barcode_engine_destroy.argtypes = [ctypes.c_void_p]
    lib.barcode_engine_decode_gray.argtypes = [
        ctypes.c_void_p,
        ctypes.POINTER(ctypes.c_uint8),
        ctypes.c_int32,
        ctypes.c_int32,
        ctypes.c_int32,
        ctypes.POINTER(ctypes.c_void_p),
    ]
    lib.barcode_engine_decode_gray.restype = ctypes.c_int32
    lib.barcode_engine_get_result_count.argtypes = [ctypes.c_void_p]
    lib.barcode_engine_get_result_count.restype = ctypes.c_size_t
    lib.barcode_engine_get_result.argtypes = [
        ctypes.c_void_p,
        ctypes.c_size_t,
        ctypes.POINTER(BarcodeResultNative),
    ]
    lib.barcode_engine_get_result.restype = ctypes.c_int32
    lib.barcode_engine_free_results.argtypes = [ctypes.c_void_p]


def run_validation(lib_path: Optional[Path]) -> int:
    formats = parse_c_api_formats(TYPES_H)
    lib = None
    engine = None
    if lib_path:
        lib = ctypes.CDLL(str(lib_path))
        bind_c_api(lib)
        engine = lib.barcode_engine_create()

    results: list[FormatResult] = []
    zint_available = shutil.which("zint") is not None
    for name, cid in formats:
        gen_info = ZXING_GENERATORS.get(name)
        rl_info = REPORTLAB_GENERATORS.get(name)
        zint_info = ZINT_GENERATORS.get(name) if zint_available else None
        if gen_info is None and rl_info is None and zint_info is None:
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

        if gen_info is not None:
            zfmt_name, payloads = gen_info
            gen_label = f"zxing-cpp:{zfmt_name}"
            gen_fn = lambda p, zn=zfmt_name: generate_zxing_gray(zn, p)
        elif rl_info is not None:
            rl_name, payloads = rl_info
            gen_label = f"reportlab:{rl_name}"
            gen_fn = lambda p, rn=rl_name: generate_reportlab_gray(rn, p)
        else:
            zid, payloads = zint_info  # type: ignore[misc]
            gen_label = f"zint:{zid}"
            gen_fn = lambda p, zi=zid: generate_zint_gray(zi, p)

        if lib is None:
            results.append(
                FormatResult(
                    name=name,
                    c_api_id=cid,
                    decoder_exists=True,
                    generator_available=True,
                    generator_name=gen_label,
                    image_tests=0,
                    passed=0,
                    failed=0,
                    avg_decode_ms=0.0,
                    final_status="IMPLEMENTED_NOT_VERIFIED",
                    notes="Native shared library not found in build/",
                )
            )
            continue

        # Native library loaded: run image tests through public C API
        passed = 0
        failed = 0
        t0 = time.perf_counter()
        for p in payloads:
            gen = gen_fn(p)
            if gen is None:
                failed += 1
                continue
            gray_bytes, w, h = gen
            buf = (ctypes.c_uint8 * len(gray_bytes)).from_buffer_copy(gray_bytes)
            results_ptr = ctypes.c_void_p()
            rc = lib.barcode_engine_decode_gray(engine, buf, w, h, w, ctypes.byref(results_ptr))
            if rc != 0 or not results_ptr:
                failed += 1
                continue
            count = lib.barcode_engine_get_result_count(results_ptr)
            matched = False
            got_desc = []
            for idx in range(count):
                res = BarcodeResultNative()
                if lib.barcode_engine_get_result(results_ptr, idx, ctypes.byref(res)) == 0:
                    decoded = res.text.decode("utf-8", errors="replace") if res.text else ""
                    got_desc.append(f"{res.format}:'{decoded}'")
                    expected_match = (
                        decoded == p
                        or (name == "BARCODE_FORMAT_CODABAR" and len(p) >= 2 and decoded == p[1:-1])
                        or (name == "BARCODE_FORMAT_GS1_128" and decoded == p.replace("[", "").replace("]", ""))
                        or (name == "BARCODE_FORMAT_CODE_32" and decoded.startswith("A" + p) and len(decoded) == 10)
                        or (name == "BARCODE_FORMAT_PZN" and decoded.startswith("PZN -" + p) and len(decoded) == 13)
                        or (name == "BARCODE_FORMAT_LOGMARS" and decoded == p[:-1])
                        or (name in ("BARCODE_FORMAT_HIBC_CODE39", "BARCODE_FORMAT_HIBC_CODE128") and decoded == "+" + p)
                        or (
                            name in ("BARCODE_FORMAT_DEUTSCHE_POST_IDENTCODE", "BARCODE_FORMAT_DEUTSCHE_POST_LEITCODE")
                            and decoded.startswith(p)
                            and len(decoded) == len(p) + 1
                        )
                    )
                    if res.format == cid and expected_match:
                        matched = True
                        break
            lib.barcode_engine_free_results(results_ptr)
            if matched:
                passed += 1
            else:
                failed += 1
                print(f"  FAIL {name} payload='{p}' (w={w},h={h}) -> got=[{', '.join(got_desc)}]")
        elapsed_ms = (time.perf_counter() - t0) * 1000.0 / max(1, len(payloads))
        status = "VERIFIED_MULTIPLE" if passed > 1 and failed == 0 else ("VERIFIED" if passed == 1 and failed == 0 else "FAILED")
        results.append(
            FormatResult(
                name=name,
                c_api_id=cid,
                decoder_exists=True,
                generator_available=True,
                generator_name=gen_label,
                image_tests=len(payloads),
                passed=passed,
                failed=failed,
                avg_decode_ms=round(elapsed_ms, 3),
                final_status=status,
            )
        )

    if lib is not None and engine:
        lib.barcode_engine_destroy(engine)

    # Export compact grayscale fixtures for Flutter FFI validation
    if zxingcpp is not None and np is not None:
        fixtures = []
        for name, cid in formats:
            gen_info = ZXING_GENERATORS.get(name)
            if gen_info is None:
                continue
            zfmt_name, payloads = gen_info
            for p in payloads[:1]:
                gen = generate_zxing_gray(zfmt_name, p)
                if gen is not None:
                    gbytes, w, h = gen
                    fixtures.append({
                        "name": name,
                        "c_api_id": cid,
                        "expected": p,
                        "width": w,
                        "height": h,
                        "gray_b64": base64.b64encode(gbytes).decode("ascii"),
                    })
        FLUTTER_FIXTURES.parent.mkdir(parents=True, exist_ok=True)
        FLUTTER_FIXTURES.write_text(json.dumps(fixtures), encoding="utf-8")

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
    for r in results:
        if r.failed > 0 or r.passed > 0:
            print(f"[{r.final_status}] {r.name}: passed={r.passed} failed={r.failed} {r.notes}")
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
