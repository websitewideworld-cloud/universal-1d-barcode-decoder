#include "postal_variants_decoder.hpp"

#include "rm4scc_decoder.hpp"

#include <cctype>
#include <string>

namespace barcode {

bool PostalVariantDecoder::decode_image(const GrayImageView &view,
                                        DecodedSymbol &out_symbol) const {
    if (target_format_ == BARCODE_FORMAT_SINGAPORE_POST) {
        Rm4sccDecoder rm4;
        DecodedSymbol tmp;
        if (!rm4.decode_image(view, tmp) || tmp.text.size() != 6) {
            return false;
        }
        for (char c : tmp.text) {
            if (!std::isdigit(static_cast<unsigned char>(c))) {
                return false;
            }
        }
        out_symbol = tmp;
        out_symbol.format = BARCODE_FORMAT_SINGAPORE_POST;
        out_symbol.decoder_id = "native_postal_variant";
        return true;
    }

    // Canada Post CPC 4-State (PostBar C10/D22/G12) GF parameters and encoding tables
    // are proprietary and not publicly published; never emit placeholder strings.
    return false;
}

} // namespace barcode
