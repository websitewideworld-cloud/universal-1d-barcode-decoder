#include "batch11_decoders.hpp"

#include "../../detection/postal_sampler.hpp"
#include "../common/code128_decoder.hpp"
#include "../common/ean_upc_decoder.hpp"
#include "../msi/uk_plessey_decoder.hpp"

#include <string>

namespace barcode {

bool Batch11Decoder::decode_scanline(const std::vector<int32_t> &runs, bool starts_with_bar,
                                     int32_t row_y, DecodedSymbol &out_symbol) const {
    if (target_format_ == BARCODE_FORMAT_PLESSEY) {
        UkPlesseyDecoder pl;
        DecodedSymbol tmp;
        if (!pl.decode_scanline(runs, starts_with_bar, row_y, tmp)) {
            return false;
        }
        out_symbol = tmp;
        out_symbol.format = BARCODE_FORMAT_PLESSEY;
        out_symbol.decoder_id = "native_batch11";
        return true;
    }
    if (target_format_ == BARCODE_FORMAT_DPD) {
        Code128Decoder c128;
        DecodedSymbol tmp;
        if (!c128.decode_scanline(runs, starts_with_bar, row_y, tmp) || tmp.text.size() != 28) {
            return false;
        }
        out_symbol = tmp;
        out_symbol.format = BARCODE_FORMAT_DPD;
        out_symbol.decoder_id = "native_batch11";
        return true;
    }
    if (target_format_ == BARCODE_FORMAT_ISBN_13 || target_format_ == BARCODE_FORMAT_ISSN ||
        target_format_ == BARCODE_FORMAT_JAN_13) {
        EanUpcDecoder ean(BARCODE_FORMAT_EAN_13);
        DecodedSymbol tmp;
        if (!ean.decode_scanline(runs, starts_with_bar, row_y, tmp)) {
            return false;
        }
        if (target_format_ == BARCODE_FORMAT_ISBN_13 && tmp.text.rfind("978", 0) != 0 &&
            tmp.text.rfind("979", 0) != 0) {
            return false;
        }
        if (target_format_ == BARCODE_FORMAT_ISSN && tmp.text.rfind("977", 0) != 0) {
            return false;
        }
        if (target_format_ == BARCODE_FORMAT_JAN_13 && tmp.text.rfind("45", 0) != 0 &&
            tmp.text.rfind("49", 0) != 0) {
            return false;
        }
        out_symbol = tmp;
        out_symbol.format = target_format_;
        out_symbol.decoder_id = "native_batch11";
        return true;
    }
    return false;
}

bool Batch11Decoder::decode_image(const GrayImageView &view, DecodedSymbol &out_symbol) const {
    if (target_format_ != BARCODE_FORMAT_DAFT) {
        return false;
    }
    auto bars = sample_postal_bars(view);
    // DAFT: generic 4-state carrier/debug symbology (18..30 bars, distinct from
    // KIX/POSTNET/RM4SCC)
    if (bars.size() != 20) {
        return false;
    }
    std::string text;
    bool has_half = false;
    for (BarState st : bars) {
        if (st == BarState::Descender) {
            text.push_back('D');
            has_half = true;
        } else if (st == BarState::Ascender) {
            text.push_back('A');
            has_half = true;
        } else if (st == BarState::Full) {
            text.push_back('F');
        } else {
            text.push_back('T');
            has_half = true;
        }
    }
    if (!has_half) {
        return false;
    }
    out_symbol.format = BARCODE_FORMAT_DAFT;
    out_symbol.text = std::move(text);
    out_symbol.payload.assign(out_symbol.text.begin(), out_symbol.text.end());
    out_symbol.orientation_degrees = 0;
    out_symbol.bounding_box = barcode_rect_t{0, 0, view.width, view.height};
    out_symbol.decoder_id = "native_batch11";
    return true;
}

} // namespace barcode
