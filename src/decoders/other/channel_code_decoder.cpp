#include "channel_code_decoder.hpp"

#include <algorithm>
#include <cstdint>
#include <string>
#include <vector>

namespace barcode {
namespace {

bool decode_direction(const std::vector<int32_t> &runs, bool starts_with_bar, int32_t row_y,
                      int32_t orientation_deg, DecodedSymbol &out_symbol) {
    // Channel Code: 5-element finder (1,1,1,1,1) + 2*(channels) elements (channels in 3..8)
    // Wait: finder starts with space(1), bar(1), space(1), bar(1), space(1)
    if (starts_with_bar || runs.size() < 11 || runs.size() > 23) {
        return false;
    }

    int32_t unit = runs[1];
    if (unit <= 0 || runs.back() < unit * 3) {
        return false;
    }
    for (int i = 1; i <= 4; ++i) {
        if (runs[i] <= 0 || std::max(runs[i], unit) * 2 > std::min(runs[i], unit) * 3) {
            return false;
        }
    }

    const size_t data_runs = runs.size() - 5;
    if (data_runs % 2 != 0) {
        return false;
    }
    const size_t channels = data_runs / 2;
    if (channels < 3 || channels > 8) {
        return false;
    }

    out_symbol.format = BARCODE_FORMAT_CHANNEL_CODE;
    out_symbol.text = std::to_string(channels);
    out_symbol.payload.assign(out_symbol.text.begin(), out_symbol.text.end());
    out_symbol.orientation_degrees = orientation_deg;
    out_symbol.bounding_box = barcode_rect_t{0, row_y, 0, 1};
    out_symbol.decoder_id = "native_channel_code";
    return true;
}

} // namespace

bool ChannelCodeDecoder::decode_scanline(const std::vector<int32_t> &runs, bool starts_with_bar,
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
