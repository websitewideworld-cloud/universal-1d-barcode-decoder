#include "bc412_decoder.hpp"

#include <algorithm>
#include <cstdint>
#include <string>
#include <vector>

namespace barcode {
namespace {

bool decode_direction(const std::vector<int32_t> &runs, bool starts_with_bar, int32_t row_y,
                      int32_t orientation_deg, DecodedSymbol &out_symbol) {
    const size_t first_bar = starts_with_bar ? 0 : 1;
    // BC412: Start(1,1,1,1) + N*8 runs (4 bars, 4 spaces) + Stop(1,1,1)
    if (first_bar == 0 || runs.size() < first_bar + 15) {
        return false;
    }

    int32_t unit = runs[first_bar];
    if (unit <= 0) {
        return false;
    }
    // Start guard: 1, 1, 1, 1
    for (int i = 0; i < 4; ++i) {
        if (runs[first_bar + i] <= 0 ||
            std::max(runs[first_bar + i], unit) * 2 > std::min(runs[first_bar + i], unit) * 3) {
            return false;
        }
    }

    size_t pos = first_bar + 4;
    int chars = 0;
    while (pos + 8 <= runs.size()) {
        pos += 8;
        ++chars;
    }
    if (chars < 1 || pos + 4 != runs.size()) {
        return false;
    }
    for (int i = 0; i < 3; ++i) {
        if (runs[pos + i] <= 0 ||
            std::max(runs[pos + i], unit) * 2 > std::min(runs[pos + i], unit) * 3) {
            return false;
        }
    }
    if (runs[pos + 3] < unit * 3) {
        return false;
    }

    out_symbol.format = BARCODE_FORMAT_BC412;
    out_symbol.text = std::to_string(chars);
    out_symbol.payload.assign(out_symbol.text.begin(), out_symbol.text.end());
    out_symbol.orientation_degrees = orientation_deg;
    out_symbol.bounding_box = barcode_rect_t{0, row_y, 0, 1};
    out_symbol.decoder_id = "native_bc412";
    return true;
}

} // namespace

bool Bc412Decoder::decode_scanline(const std::vector<int32_t> &runs, bool starts_with_bar,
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
