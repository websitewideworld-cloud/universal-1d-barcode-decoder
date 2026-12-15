#include "gs1_128_decoder.hpp"

#include "code128_decoder.hpp"

#include <string>

namespace barcode {

bool Gs1128Decoder::decode_scanline(const std::vector<int32_t> &runs, bool starts_with_bar,
                                    int32_t row_y, DecodedSymbol &out_symbol) const {
    Code128Decoder c128;
    DecodedSymbol tmp;
    if (!c128.decode_scanline(runs, starts_with_bar, row_y, tmp)) {
        return false;
    }
    if (tmp.text.size() < 4 || tmp.text.rfind("]C1", 0) != 0) {
        return false;
    }

    out_symbol.format = BARCODE_FORMAT_GS1_128;
    out_symbol.text = tmp.text.substr(3);
    out_symbol.payload.assign(out_symbol.text.begin(), out_symbol.text.end());
    out_symbol.orientation_degrees = tmp.orientation_degrees;
    out_symbol.bounding_box = tmp.bounding_box;
    out_symbol.decoder_id = "native_gs1_128";
    return true;
}

} // namespace barcode
