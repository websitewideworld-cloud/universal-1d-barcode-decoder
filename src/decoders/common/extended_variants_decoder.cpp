#include "extended_variants_decoder.hpp"

#include "code128_decoder.hpp"
#include "code93_decoder.hpp"
#include "telepen_decoder.hpp"

#include <string>

namespace barcode {

bool ExtendedVariantDecoder::decode_scanline(const std::vector<int32_t> &runs, bool starts_with_bar,
                                             int32_t row_y, DecodedSymbol &out_symbol) const {
    if (target_format_ == BARCODE_FORMAT_HIBC_CODE128) {
        Code128Decoder c128;
        DecodedSymbol tmp;
        if (!c128.decode_scanline(runs, starts_with_bar, row_y, tmp) || tmp.text.size() < 3 ||
            tmp.text[0] != '+') {
            return false;
        }
        out_symbol = tmp;
        out_symbol.format = BARCODE_FORMAT_HIBC_CODE128;
        out_symbol.decoder_id = "native_extended_variant";
        return true;
    }
    if (target_format_ == BARCODE_FORMAT_CODE_93_EXTENDED) {
        if (runs.size() <= 38) {
            return false;
        }
        Code93Decoder c93;
        DecodedSymbol tmp;
        if (!c93.decode_scanline(runs, starts_with_bar, row_y, tmp)) {
            return false;
        }
        out_symbol = tmp;
        out_symbol.format = BARCODE_FORMAT_CODE_93_EXTENDED;
        out_symbol.decoder_id = "native_extended_variant";
        return true;
    }
    if (target_format_ == BARCODE_FORMAT_TELEPEN_NUMERIC) {
        TelepenDecoder tp;
        DecodedSymbol tmp;
        if (!tp.decode_scanline(runs, starts_with_bar, row_y, tmp)) {
            return false;
        }
        for (char c : tmp.text) {
            if (c < '0' || c > '9') {
                return false;
            }
        }
        out_symbol = tmp;
        out_symbol.format = BARCODE_FORMAT_TELEPEN_NUMERIC;
        out_symbol.decoder_id = "native_extended_variant";
        return true;
    }
    return false;
}

} // namespace barcode
