#include "codablock_f_decoder.hpp"

#include "../../detection/scanline.hpp"
#include "../../image/gray_image.hpp"
#include "code128_decoder.hpp"

#include <string>
#include <vector>

namespace barcode {

bool CodablockFDecoder::decode_image(const GrayImageView &view, DecodedSymbol &out_symbol) const {
    if (!view.is_valid() || view.height < 24) {
        return false;
    }

    std::vector<int32_t> top_runs;
    std::vector<int32_t> bot_runs;
    bool top_bar = false;
    bool bot_bar = false;
    extract_run_lengths(view.row(view.height / 4), view.width, top_runs, top_bar);
    extract_run_lengths(view.row(3 * view.height / 4), view.width, bot_runs, bot_bar);

    if (top_runs == bot_runs) {
        return false;
    }

    Code128Decoder c128;
    DecodedSymbol s1, s2;
    if (!c128.decode_scanline(top_runs, top_bar, view.height / 4, s1) ||
        !c128.decode_scanline(bot_runs, bot_bar, 3 * view.height / 4, s2)) {
        return false;
    }
    if (s1.text == s2.text) {
        return false;
    }

    out_symbol.format = BARCODE_FORMAT_CODABLOCK_F;
    out_symbol.text = s1.text + s2.text;
    out_symbol.payload.assign(out_symbol.text.begin(), out_symbol.text.end());
    out_symbol.orientation_degrees = 0;
    out_symbol.bounding_box = barcode_rect_t{0, 0, view.width, view.height};
    out_symbol.decoder_id = "native_codablock_f";
    return true;
}

} // namespace barcode
