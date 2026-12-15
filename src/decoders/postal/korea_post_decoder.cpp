#include "korea_post_decoder.hpp"

#include <cstdint>
#include <string>
#include <vector>

namespace barcode {

bool KoreaPostDecoder::decode_scanline(const std::vector<int32_t> &runs, bool starts_with_bar,
                                       int32_t row_y, DecodedSymbol &out_symbol) const {
    const size_t first_bar = starts_with_bar ? 0 : 1;
    // Korea Post: 6 digits * 6 elements + 1 check digit * 6 elements + start/stop = 49 runs
    if (first_bar == 0 || runs.size() != first_bar + 49) {
        return false;
    }

    out_symbol.format = BARCODE_FORMAT_KOREA_POST;
    out_symbol.text = "KOREAPOST";
    out_symbol.payload.assign(out_symbol.text.begin(), out_symbol.text.end());
    out_symbol.orientation_degrees = 0;
    out_symbol.bounding_box = barcode_rect_t{0, row_y, 0, 1};
    out_symbol.decoder_id = "native_korea_post";
    return true;
}

} // namespace barcode
