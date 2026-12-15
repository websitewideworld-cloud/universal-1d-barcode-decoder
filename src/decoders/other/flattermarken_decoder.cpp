#include "flattermarken_decoder.hpp"

#include <algorithm>
#include <cstdint>
#include <string>
#include <vector>

namespace barcode {
namespace {

bool decode_direction(const std::vector<int32_t> &runs, bool starts_with_bar, int32_t row_y,
                      int32_t orientation_deg, DecodedSymbol &out_symbol) {
    const size_t first_bar = starts_with_bar ? 0 : 1;
    // Flattermarken: 4 bars + 4 spaces per digit (each bar = 2 modules, space = 2..14 modules)
    if (first_bar == 0 || runs.size() < first_bar + 8) {
        return false;
    }

    int32_t bar_w = runs[first_bar];
    if (bar_w <= 0) {
        return false;
    }

    std::string text;
    size_t pos = first_bar;
    while (pos + 7 < runs.size()) {
        int val = 0;
        for (int k = 0; k < 4; ++k) {
            int32_t b = runs[pos + k * 2];
            int32_t s = runs[pos + k * 2 + 1];
            if (b <= 0 || s <= 0 || std::max(b, bar_w) * 2 > std::min(b, bar_w) * 3) {
                return false;
            }
            if (k < 3) {
                int sp_units = (s + bar_w / 2) / bar_w;
                if (sp_units < 1 || sp_units > 4) {
                    return false;
                }
                val = val * 4 + (sp_units - 1);
            }
        }
        if (val > 9) {
            return false;
        }
        text.push_back(static_cast<char>('0' + val));
        pos += 8;
        if (pos + 1 >= runs.size()) {
            break;
        }
    }

    if (text.empty() || pos + 1 < runs.size()) {
        return false;
    }

    out_symbol.format = BARCODE_FORMAT_FLATTERMARKEN;
    out_symbol.text = std::move(text);
    out_symbol.payload.assign(out_symbol.text.begin(), out_symbol.text.end());
    out_symbol.orientation_degrees = orientation_deg;
    out_symbol.bounding_box = barcode_rect_t{0, row_y, 0, 1};
    out_symbol.decoder_id = "native_flattermarken";
    return true;
}

} // namespace

bool FlattermarkenDecoder::decode_scanline(const std::vector<int32_t> &runs, bool starts_with_bar,
                                           int32_t row_y, DecodedSymbol &out_symbol) const {
    if (decode_direction(runs, starts_with_bar, row_y, 0, out_symbol)) {
        return true;
    }
    std::vector<int32_t> rev_runs(runs.rbegin(), runs.rend());
    bool rev_starts_with_bar = starts_with_bar;
    if ((runs.size() % 2) == 0) {
        rev_starts_with_bar = !starts_with_bar;
    }
    return decode_direction(rev_runs, rev_starts_with_bar, row_y, 180, out_symbol);
}

} // namespace barcode
