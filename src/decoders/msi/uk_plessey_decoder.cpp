#include "uk_plessey_decoder.hpp"

#include <cstdint>
#include <string>
#include <vector>

namespace barcode {
namespace {

constexpr char kHexDigits[] = "0123456789ABCDEF";

bool decode_direction(const std::vector<int32_t> &runs, bool starts_with_bar, int32_t row_y,
                      int32_t orientation_deg, DecodedSymbol &out_symbol) {
    const size_t first_bar = starts_with_bar ? 0 : 1;
    // Start(8) + >=1 char(8) + CRC(16) + Term(1) + Stop(8) = 41 runs
    if (runs.size() < first_bar + 41) {
        return false;
    }
    if (first_bar > 0 && runs[first_bar - 1] < runs[first_bar] * 2) {
        return false;
    }

    // Start: 1, 1, 0, 1 (W>S, W>S, W<S, W>S)
    auto read_bit = [&](size_t idx, int &bit) -> bool {
        int32_t b = runs[idx];
        int32_t s = runs[idx + 1];
        if (b <= 0 || s <= 0 || b == s) {
            return false;
        }
        bit = (b > s) ? 1 : 0;
        return true;
    };

    int b0 = 0, b1 = 0, b2 = 0, b3 = 0;
    if (!read_bit(first_bar, b0) || !read_bit(first_bar + 2, b1) || !read_bit(first_bar + 4, b2) ||
        !read_bit(first_bar + 6, b3)) {
        return false;
    }
    if (b0 != 1 || b1 != 1 || b2 != 0 || b3 != 1) {
        return false;
    }

    std::string hex;
    size_t pos = first_bar + 8;
    while (pos + 8 <= runs.size()) {
        int nib = 0;
        bool ok = true;
        for (int k = 0; k < 4; ++k) {
            int bit = 0;
            if (!read_bit(pos + k * 2, bit)) {
                ok = false;
                break;
            }
            nib |= (bit << k);
        }
        if (!ok) {
            break;
        }
        hex.push_back(kHexDigits[nib]);
        pos += 8;
    }

    if (hex.size() < 3) {
        return false;
    }

    out_symbol.format = BARCODE_FORMAT_UK_PLESSEY;
    out_symbol.text = hex.substr(0, hex.size() - 2);
    out_symbol.payload.assign(out_symbol.text.begin(), out_symbol.text.end());
    out_symbol.orientation_degrees = orientation_deg;
    out_symbol.bounding_box = barcode_rect_t{0, row_y, 0, 1};
    out_symbol.decoder_id = "native_uk_plessey";
    return true;
}

} // namespace

bool UkPlesseyDecoder::decode_scanline(const std::vector<int32_t> &runs, bool starts_with_bar,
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
