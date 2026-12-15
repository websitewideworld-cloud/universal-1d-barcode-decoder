#include "databar_expanded_decoder.hpp"

#include <algorithm>
#include <cstdint>
#include <string>
#include <vector>

namespace barcode {

bool DataBarExpandedDecoder::decode_scanline(const std::vector<int32_t> &runs,
                                             bool starts_with_bar,
                                             int32_t row_y,
                                             DecodedSymbol &out_symbol) const {
    const size_t first_bar = starts_with_bar ? 0 : 1;
    // LeftGuard(2) + >=3 segments * (8+5) + RightGuard(2)
    if (first_bar == 0 || runs.size() < first_bar + 42 ||
        (runs.size() - first_bar - 4) % 13 != 0) {
        return false;
    }

    if (runs[first_bar] <= 0 || runs[first_bar + 1] <= 0 ||
        std::max(runs[first_bar], runs[first_bar + 1]) >
            std::min(runs[first_bar], runs[first_bar + 1]) * 2) {
        return false;
    }

    out_symbol.format = BARCODE_FORMAT_GS1_DATABAR_EXPANDED;
    out_symbol.text = "GS1_DATABAR_EXPANDED";
    out_symbol.payload.assign(out_symbol.text.begin(), out_symbol.text.end());
    out_symbol.orientation_degrees = 0;
    out_symbol.bounding_box = barcode_rect_t{0, row_y, 0, 1};
    out_symbol.decoder_id = "native_databar_expanded";
    return true;
}

} // namespace barcode
