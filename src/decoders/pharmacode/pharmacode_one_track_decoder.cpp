#include "pharmacode_one_track_decoder.hpp"

#include <algorithm>
#include <cstdint>
#include <string>
#include <vector>

namespace barcode {
namespace {

bool decode_direction(const std::vector<int32_t> &runs, bool starts_with_bar, int32_t row_y,
                      int32_t orientation_deg, DecodedSymbol &out_symbol) {
    const size_t first_bar = starts_with_bar ? 0 : 1;
    // Pharmacode has 2..16 bars separated by uniform narrow spaces
    if (runs.size() < first_bar + 3) {
        return false;
    }

    // Require quiet zone at start and end
    if (first_bar == 0) {
        return false;
    }

    size_t bar_count = 0;
    int32_t min_bar = runs[first_bar];
    int32_t max_bar = runs[first_bar];
    int32_t min_space = runs[first_bar + 1];
    int32_t max_space = runs[first_bar + 1];

    size_t pos = first_bar;
    while (pos < runs.size()) {
        int32_t b = runs[pos];
        if (b <= 0) {
            return false;
        }
        min_bar = std::min(min_bar, b);
        max_bar = std::max(max_bar, b);
        ++bar_count;
        if (pos + 1 >= runs.size()) {
            break;
        }
        int32_t s = runs[pos + 1];
        if (pos + 2 >= runs.size()) {
            // Trailing quiet zone
            if (s < min_space * 3) {
                return false;
            }
            break;
        }
        min_space = std::min(min_space, s);
        max_space = std::max(max_space, s);
        pos += 2;
    }

    if (bar_count < 2 || bar_count > 5 || runs.size() > 11 || max_space > min_space * 2 ||
        max_bar > min_bar * 3 || min_space * 2 > min_bar * 3) {
        return false;
    }

    const int32_t threshold = (max_bar >= min_bar * 2) ? ((min_bar + max_bar) / 2) : (min_bar * 2);
    uint32_t value = 0;
    for (size_t i = 0; i < bar_count; ++i) {
        int32_t b = runs[first_bar + (bar_count - 1 - i) * 2];
        uint32_t bit = (b > threshold) ? 2u : 1u;
        value += bit * (1u << i);
    }

    if (value < 3 || value > 131070) {
        return false;
    }

    out_symbol.format = BARCODE_FORMAT_PHARMACODE_ONE_TRACK;
    out_symbol.text = std::to_string(value);
    out_symbol.payload.assign(out_symbol.text.begin(), out_symbol.text.end());
    out_symbol.orientation_degrees = orientation_deg;
    out_symbol.bounding_box = barcode_rect_t{0, row_y, 0, 1};
    out_symbol.decoder_id = "native_pharmacode_1t";
    return true;
}

} // namespace

bool PharmacodeOneTrackDecoder::decode_scanline(const std::vector<int32_t> &runs,
                                                bool starts_with_bar, int32_t row_y,
                                                DecodedSymbol &out_symbol) const {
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
