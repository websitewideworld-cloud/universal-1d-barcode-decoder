#include "code128_decoder.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <string>
#include <vector>

namespace barcode {
namespace {

// ISO/IEC 15417 Code 128 module widths (6 elements per symbol: bar, space, bar, space, bar, space).
// Symbols 0..105 have 6 elements (sum = 11). Stop (106) has 7 elements: {2, 3, 3, 1, 1, 1, 2}.
constexpr uint8_t kCode128Patterns[106][6] = {
    {2, 1, 2, 2, 2, 2}, {2, 2, 2, 1, 2, 2}, {2, 2, 2, 2, 2, 1}, {1, 2, 1, 2, 2, 3},
    {1, 2, 1, 3, 2, 2}, {1, 3, 1, 2, 2, 2}, {1, 2, 2, 2, 1, 3}, {1, 2, 2, 3, 1, 2},
    {1, 3, 2, 2, 1, 2}, {2, 2, 1, 2, 1, 3}, {2, 2, 1, 3, 1, 2}, {2, 3, 1, 2, 1, 2},
    {1, 1, 2, 2, 3, 2}, {1, 2, 2, 1, 3, 2}, {1, 2, 2, 2, 3, 1}, {1, 1, 3, 2, 2, 2},
    {1, 2, 3, 1, 2, 2}, {1, 2, 3, 2, 2, 1}, {2, 2, 3, 2, 1, 1}, {2, 2, 1, 1, 3, 2},
    {2, 2, 1, 2, 3, 1}, {2, 1, 3, 2, 1, 2}, {2, 2, 3, 1, 1, 2}, {3, 1, 2, 1, 3, 1},
    {3, 1, 1, 2, 2, 2}, {3, 2, 1, 1, 2, 2}, {3, 2, 1, 2, 2, 1}, {3, 1, 2, 2, 1, 2},
    {3, 2, 2, 1, 1, 2}, {3, 2, 2, 2, 1, 1}, {2, 1, 2, 1, 2, 3}, {2, 1, 2, 3, 2, 1},
    {2, 3, 2, 1, 2, 1}, {1, 1, 1, 3, 2, 3}, {1, 3, 1, 1, 2, 3}, {1, 3, 1, 3, 2, 1},
    {1, 1, 2, 3, 1, 3}, {1, 3, 2, 1, 1, 3}, {1, 3, 2, 3, 1, 1}, {2, 1, 1, 3, 1, 3},
    {2, 3, 1, 1, 1, 3}, {2, 3, 1, 3, 1, 1}, {1, 1, 2, 1, 3, 3}, {1, 1, 2, 3, 3, 1},
    {1, 3, 2, 1, 3, 1}, {1, 1, 3, 1, 2, 3}, {1, 1, 3, 3, 2, 1}, {1, 3, 3, 1, 2, 1},
    {3, 1, 3, 1, 2, 1}, {2, 1, 1, 3, 3, 1}, {2, 3, 1, 1, 3, 1}, {2, 1, 3, 1, 1, 3},
    {2, 1, 3, 3, 1, 1}, {2, 1, 3, 1, 3, 1}, {3, 1, 1, 1, 2, 3}, {3, 1, 1, 3, 2, 1},
    {3, 3, 1, 1, 2, 1}, {3, 1, 2, 1, 1, 3}, {3, 1, 2, 3, 1, 1}, {3, 3, 2, 1, 1, 1},
    {3, 1, 4, 1, 1, 1}, {2, 2, 1, 4, 1, 1}, {4, 3, 1, 1, 1, 1}, {1, 1, 1, 2, 2, 4},
    {1, 1, 1, 4, 2, 2}, {1, 2, 1, 1, 2, 4}, {1, 2, 1, 4, 2, 1}, {1, 4, 1, 1, 2, 2},
    {1, 4, 1, 2, 2, 1}, {1, 1, 2, 2, 1, 4}, {1, 1, 2, 4, 1, 2}, {1, 2, 2, 1, 1, 4},
    {1, 2, 2, 4, 1, 1}, {1, 4, 2, 1, 1, 2}, {1, 4, 2, 2, 1, 1}, {2, 4, 1, 2, 1, 1},
    {2, 2, 1, 1, 1, 4}, {4, 1, 3, 1, 1, 1}, {2, 4, 1, 1, 1, 2}, {1, 3, 4, 1, 1, 1},
    {1, 1, 1, 2, 4, 2}, {1, 2, 1, 1, 4, 2}, {1, 2, 1, 2, 4, 1}, {1, 1, 4, 2, 1, 2},
    {1, 2, 4, 1, 1, 2}, {1, 2, 4, 2, 1, 1}, {4, 1, 1, 2, 1, 2}, {4, 2, 1, 1, 1, 2},
    {4, 2, 1, 2, 1, 1}, {2, 1, 2, 1, 4, 1}, {2, 1, 4, 1, 2, 1}, {4, 1, 2, 1, 2, 1},
    {1, 1, 1, 1, 4, 3}, {1, 1, 1, 3, 4, 1}, {1, 3, 1, 1, 4, 1}, {1, 1, 4, 1, 1, 3},
    {1, 1, 4, 3, 1, 1}, {4, 1, 1, 1, 1, 3}, {4, 1, 1, 3, 1, 1}, {1, 1, 3, 1, 4, 1},
    {1, 1, 4, 1, 3, 1}, {3, 1, 1, 1, 4, 1}, {4, 1, 1, 1, 3, 1}, {2, 1, 1, 4, 1, 2},
    {2, 1, 1, 2, 1, 4}, {2, 1, 1, 2, 3, 2}};

constexpr uint8_t kStopPattern[7] = {2, 3, 3, 1, 1, 1, 2};

int match_pattern(const int32_t *runs) {
    int32_t total = 0;
    for (int i = 0; i < 6; ++i) {
        total += runs[i];
    }
    if (total < 6) {
        return -1;
    }

    int best_code = -1;
    int32_t best_err = 1000000;
    const int32_t max_err = total * 25 / 100; // 25% total variance tolerance

    for (int code = 0; code < 106; ++code) {
        int32_t err = 0;
        for (int i = 0; i < 6; ++i) {
            int32_t expected = static_cast<int32_t>(kCode128Patterns[code][i]) * total;
            int32_t actual = runs[i] * 11;
            err += std::abs(actual - expected);
        }
        if (err < best_err && err <= max_err * 11) {
            best_err = err;
            best_code = code;
        }
    }
    return best_code;
}

bool match_stop(const int32_t *runs) {
    int32_t total = 0;
    for (int i = 0; i < 7; ++i) {
        total += runs[i];
    }
    if (total < 7) {
        return false;
    }
    const int32_t max_err = total * 25 / 100;
    int32_t err = 0;
    for (int i = 0; i < 7; ++i) {
        int32_t expected = static_cast<int32_t>(kStopPattern[i]) * total;
        int32_t actual = runs[i] * 13;
        err += std::abs(actual - expected);
    }
    return err <= max_err * 13;
}

bool decode_direction(const std::vector<int32_t> &runs, bool starts_with_bar, int32_t row_y,
                      int32_t orientation_deg, DecodedSymbol &out_symbol, bool &out_has_fnc1) {
    const size_t first_bar = starts_with_bar ? 0 : 1;
    if (runs.size() < first_bar + 19) { // Start(6) + Check(6) + Stop(7)
        return false;
    }

    for (size_t start_idx = first_bar; start_idx + 19 <= runs.size(); start_idx += 2) {
        int start_code = match_pattern(&runs[start_idx]);
        if (start_code < 103 || start_code > 105) {
            continue;
        }

        std::vector<int> codes;
        codes.push_back(start_code);

        size_t pos = start_idx + 6;
        bool found_stop = false;
        while (pos + 7 <= runs.size()) {
            if (match_stop(&runs[pos])) {
                found_stop = true;
                break;
            }
            if (pos + 6 > runs.size()) {
                break;
            }
            int code = match_pattern(&runs[pos]);
            if (code < 0) {
                break;
            }
            codes.push_back(code);
            pos += 6;
        }

        if (!found_stop || codes.size() < 3) {
            continue;
        }

        // Verify Modulo 103 checksum
        const int checksum_code = codes.back();
        int sum = codes[0];
        for (size_t i = 1; i + 1 < codes.size(); ++i) {
            sum += static_cast<int>(i) * codes[i];
        }
        if ((sum % 103) != checksum_code) {
            continue;
        }

        // Translate codes to ASCII
        int code_set = (start_code == 103) ? 0 : (start_code == 104 ? 1 : 2); // 0=A, 1=B, 2=C
        bool shift_next = false;
        std::string text;

        for (size_t i = 1; i + 1 < codes.size(); ++i) {
            int c = codes[i];
            int active_set = code_set;
            if (shift_next) {
                active_set = (code_set == 0) ? 1 : 0;
                shift_next = false;
            }

            if (active_set == 2) { // Code C
                if (c < 100) {
                    text.push_back(static_cast<char>('0' + (c / 10)));
                    text.push_back(static_cast<char>('0' + (c % 10)));
                } else if (c == 100) {
                    code_set = 1;
                } else if (c == 101) {
                    code_set = 0;
                }
            } else if (active_set == 1) { // Code B
                if (c < 96) {
                    text.push_back(static_cast<char>(32 + c));
                } else if (c == 98) {
                    shift_next = true;
                } else if (c == 99) {
                    code_set = 2;
                } else if (c == 101) {
                    code_set = 0;
                }
            } else { // Code A
                if (c < 64) {
                    text.push_back(static_cast<char>(32 + c));
                } else if (c < 96) {
                    text.push_back(static_cast<char>(c - 64));
                } else if (c == 98) {
                    shift_next = true;
                } else if (c == 99) {
                    code_set = 2;
                } else if (c == 100) {
                    code_set = 1;
                }
            }
        }

        if (text.empty()) {
            continue;
        }

        out_has_fnc1 = (codes.size() >= 3 && codes[1] == 102);
        out_symbol.format = BARCODE_FORMAT_CODE_128;
        out_symbol.text = std::move(text);
        out_symbol.payload.assign(out_symbol.text.begin(), out_symbol.text.end());
        out_symbol.orientation_degrees = orientation_deg;
        out_symbol.bounding_box = barcode_rect_t{0, row_y, 0, 1};
        out_symbol.decoder_id = "native_code128";
        return true;
    }

    return false;
}

} // namespace

bool Code128Decoder::decode_scanline_ex(const std::vector<int32_t> &runs, bool starts_with_bar,
                                        int32_t row_y, DecodedSymbol &out_symbol,
                                        bool &out_has_fnc1) const {
    out_has_fnc1 = false;
    if (decode_direction(runs, starts_with_bar, row_y, 0, out_symbol, out_has_fnc1)) {
        return true;
    }

    std::vector<int32_t> rev_runs(runs.rbegin(), runs.rend());
    bool rev_starts_with_bar = starts_with_bar;
    if ((runs.size() % 2) == 0) {
        rev_starts_with_bar = !starts_with_bar;
    }
    return decode_direction(rev_runs, rev_starts_with_bar, row_y, 180, out_symbol, out_has_fnc1);
}

bool Code128Decoder::decode_scanline(const std::vector<int32_t> &runs, bool starts_with_bar,
                                     int32_t row_y, DecodedSymbol &out_symbol) const {
    bool has_fnc1 = false;
    return decode_scanline_ex(runs, starts_with_bar, row_y, out_symbol, has_fnc1);
}

} // namespace barcode
