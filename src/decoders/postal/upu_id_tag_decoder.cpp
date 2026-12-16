#include "upu_id_tag_decoder.hpp"

namespace barcode {

bool UpuIdTagDecoder::decode_image(const GrayImageView & /*view*/,
                                   DecodedSymbol & /*out_symbol*/) const {
    // UPU S18 / S48 4-State Reed-Solomon and codeword tables are proprietary to UPU;
    // do not emit placeholder results without genuine symbol decoding.
    return false;
}

} // namespace barcode
