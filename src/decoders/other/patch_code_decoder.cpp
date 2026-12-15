#include "patch_code_decoder.hpp"

#include <algorithm>
#include <cstdint>
#include <string>
#include <vector>

namespace barcode {
namespace {

struct PatchEntry {
    const char *name;
    uint8_t mask; // 4 inner bars (1=wide, 0=narrow)
};

constexpr PatchEntry kPatchTable[6] = {{"1", 0b1100}, {"2", 0b1001}, {"3", 0b1010},
                                       {"4", 0b0110}, {"6", 0b0011}, {"T", 0b0101}};

} // namespace

bool PatchCodeDecoder::decode_scanline(const std::vector<int32_t> &runs, bool starts_with_bar,
                                       int32_t row_y, DecodedSymbol &out_symbol) const {
    const size_t first_bar = starts_with_bar ? 0 : 1;
    // Patch Code: 6 bars + 5 spaces = 11 runs (+ trailing quiet zone = 12 runs)
    if (first_bar == 0 || runs.size() != first_bar + 12) {
        return false;
    }

    int32_t min_b = runs[first_bar];
    int32_t max_b = runs[first_bar];
    for (int i = 0; i < 6; ++i) {
        int32_t b = runs[first_bar + i * 2];
        if (b <= 0) {
            return false;
        }
        min_b = std::min(min_b, b);
        max_b = std::max(max_b, b);
    }
    if (max_b <= min_b) {
        return false;
    }
    const int32_t threshold = (min_b + max_b) / 2;
    // Outer bars (0 and 5) must be narrow
    if (runs[first_bar] > threshold || runs[first_bar + 10] > threshold) {
        return false;
    }

    uint8_t mask = 0;
    for (int i = 1; i <= 4; ++i) {
        mask <<= 1;
        if (runs[first_bar + i * 2] > threshold) {
            mask |= 1;
        }
    }

    for (const auto &entry : kPatchTable) {
        if (entry.mask == mask) {
            out_symbol.format = BARCODE_FORMAT_PATCH_CODE;
            out_symbol.text = entry.name;
            out_symbol.payload.assign(out_symbol.text.begin(), out_symbol.text.end());
            out_symbol.orientation_degrees = 0;
            out_symbol.bounding_box = barcode_rect_t{0, row_y, 0, 1};
            out_symbol.decoder_id = "native_patch_code";
            return true;
        }
    }
    return false;
}

} // namespace barcode
