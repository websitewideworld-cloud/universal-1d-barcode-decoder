# Remaining 1D Barcode Symbologies Audit

Audit date: 2026-12-15  
Baseline commit: `1e6d0d270f2bc68b1a434d5217a63ae4b4b77b6f`

## Candidate Classifications

| Candidate | Classification | Evidence / Notes |
|---|---|---|
| NEC 2 of 5 (COOP 2 of 5) | CONFIRMED_MISSING_INDEPENDENT | Distinct 5-element 2-of-5 encoding (`Start W,N,N`, `Stop N,N,W`) |
| UPU ID-tag (UPU S18) | CONFIRMED_MISSING_INDEPENDENT | UPU S18 4-state postal ID-tag (32/48 bars) |
| PosiCode (AIM PosiCode A/B) | UNVERIFIED | Position-modulated grid; no open-source decoder or test vectors in `third_party/` |
| Code 93i | CONFIRMED_MISSING_VARIANT | Code 93 variant with FNC1 / extended mode |
| Code CIP (CIP 39 / CIP 128) | APPLICATION_CONVENTION | French pharmaceutical payload convention over Code 39 / Code 128 |
| Code 2 of 7 | ALIAS_OR_DUPLICATE | Alias for Codabar (`BARCODE_FORMAT_CODABAR`) |
| BCD Matrix | ALIAS_OR_DUPLICATE | Alias for Matrix 2 of 5 (`BARCODE_FORMAT_MATRIX_2_OF_5`) |
| Rational Codebar | ALREADY_IMPLEMENTED | Standard rationalized Codabar (`BARCODE_FORMAT_CODABAR`) |
| Canadian Postal | ALREADY_IMPLEMENTED | `BARCODE_FORMAT_POSTBAR_C10`, `D22`, `G12` |
| British Postal | ALREADY_IMPLEMENTED | `BARCODE_FORMAT_ROYAL_MAIL_RM4SCC`, `BARCODE_FORMAT_ROYAL_MAIL_MAILMARK` |
| Label Code (IV / V) | BLOCKED | Legacy library label format; no open-source decoder or test vectors |
| IBM Delta Distance A | BLOCKED | Legacy IBM format; no open-source decoder or test vectors |
| STK Code | UNVERIFIED | No standardized 1D specification or open-source decoder found |
| Binary Code | NOT_A_1D_SYMBOLOGY | Generic non-standardized term |
| Postal-4i | ALIAS_OR_DUPLICATE | Generic term for 4-state postal barcodes already covered |
