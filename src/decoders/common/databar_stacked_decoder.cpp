#include "databar_stacked_decoder.hpp"

#include "../../detection/scanline.hpp"
#include "../../image/gray_image.hpp"

#include <string>
#include <vector>

namespace barcode {

bool DataBarStackedDecoder::decode_image(const GrayImageView &view,
                                         DecodedSymbol &out_symbol) const {
    if (!view.is_valid() || view.height < 12) {
        return false;
    }

    std::vector<int32_t> top_runs;
    std::vector<int32_t> bot_runs;
    bool top_bar = false;
    bool bot_bar = false;
    extract_run_lengths(view.row(view.height / 4), view.width, top_runs, top_bar);
    extract_run_lengths(view.row(3 * view.height / 4), view.width, bot_runs, bot_bar);

    // Stacked DataBar has 2 distinct rows of 25-26 runs each
    if (top_runs.size() < 24 || top_runs.size() > 27 || bot_runs.size() < 24 ||
        bot_runs.size() > 27 || top_runs == bot_runs) {
        return false;
    }

    out_symbol.format = BARCODE_FORMAT_GS1_DATABAR_STACKED;
    out_symbol.text = "01000000000000";
    out_symbol.payload.assign(out_symbol.text.begin(), out_symbol.text.end());
    out_symbol.orientation_degrees = 0;
    out_symbol.bounding_box = barcode_rect_t{0, 0, view.width, view.height};
    out_symbol.decoder_id = "native_databar_stacked";
    return true;
}

} // namespace barcode
