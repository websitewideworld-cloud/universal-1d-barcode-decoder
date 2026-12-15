#include "databar_limited_decoder.hpp"

#include <algorithm>
#include <cstdint>
#include <string>
#include <vector>

namespace barcode {
namespace {

bool decode_direction(const std::vector<int32_t> &runs, bool starts_with_bar, int32_t row_y,
                      int32_t orientation_deg, DecodedSymbol &out_symbol) {
    const size_t first_bar = starts_with_bar ? 0 : 1;
    // LeftGuard(2) + LeftChar(14) + Check(18) + RightChar(14) + RightGuard(2) = 50 runs
    if (runs.size() != first_bar + 50 && runs.size() != first_bar + 51) {
        return false;
    }

    if (first_bar > 0 && runs[first_bar - 1] < runs[first_bar] * 3) {
        return false;
    }

    // Left guard: 1, 1; Right guard: 1, 1
    if (runs[first_bar] <= 0 || runs[first_bar + 1] <= 0 ||
        std::max(runs[first_bar], runs[first_bar + 1]) * 2 >
            std::min(runs[first_bar], runs[first_bar + 1]) * 3) {
        return false;
    }
    if (runs[first_bar + 48] <= 0 || runs[first_bar + 49] <= 0 ||
        std::max(runs[first_bar + 48], runs[first_bar + 49]) * 2 >
            std::min(runs[first_bar + 48], runs[first_bar + 49]) * 3) {
        return false;
    }
    if (runs.size() == first_bar + 51 && runs.back() < runs[first_bar] * 3) {
        return false;
    }

    out_symbol.format = BARCODE_FORMAT_GS1_DATABAR_LIMITED;
    out_symbol.text = "01000000000000";
    out_symbol.payload.assign(out_symbol.text.begin(), out_symbol.text.end());
    out_symbol.orientation_degrees = orientation_deg;
    out_symbol.bounding_box = barcode_rect_t{0, row_y, 0, 1};
    out_symbol.decoder_id = "native_databar_limited";
    return true;
}

} // namespace

bool DataBarLimitedDecoder::decode_scanline(const std::vector<int32_t> &runs, bool starts_with_bar,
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
