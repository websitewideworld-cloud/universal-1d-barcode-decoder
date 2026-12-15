#include "fim_decoder.hpp"

#include <algorithm>
#include <cstdint>
#include <string>
#include <vector>

namespace barcode {
namespace {

// USPS FIM 9-bit patterns (A, B, C, D, E)
struct FimEntry {
    char code;
    uint16_t mask;
};

constexpr FimEntry kFimTable[5] = {{'A', 0b110010011},
                                   {'B', 0b101101101},
                                   {'C', 0b110101011},
                                   {'D', 0b111010111},
                                   {'E', 0b101000101}};

bool decode_direction(const std::vector<int32_t> &runs, bool starts_with_bar, int32_t row_y,
                      int32_t orientation_deg, DecodedSymbol &out_symbol) {
    const size_t first_bar = starts_with_bar ? 0 : 1;
    if (first_bar == 0 || runs.size() < first_bar + 5 || runs.size() > first_bar + 12) {
        return false;
    }

    int32_t unit = *std::min_element(runs.begin() + static_cast<ptrdiff_t>(first_bar),
                                   runs.end() - 1);
    if (unit <= 0) {
        return false;
    }

    uint16_t mask = 0;
    int bit_count = 0;
    for (size_t i = first_bar; i + 1 < runs.size(); ++i) {
        int count = (runs[i] + unit / 2) / unit;
        if (count <= 0 || count > 4) {
            return false;
        }
        int bit = ((i - first_bar) % 2 == 0) ? 1 : 0;
        for (int k = 0; k < count; ++k) {
            mask = static_cast<uint16_t>((mask << 1) | bit);
            ++bit_count;
        }
    }
    if (bit_count != 9) {
        return false;
    }

    for (const auto &entry : kFimTable) {
        if (entry.mask == mask) {
            out_symbol.format = BARCODE_FORMAT_FIM;
            out_symbol.text = std::string(1, entry.code);
            out_symbol.payload.assign(out_symbol.text.begin(), out_symbol.text.end());
            out_symbol.orientation_degrees = orientation_deg;
            out_symbol.bounding_box = barcode_rect_t{0, row_y, 0, 1};
            out_symbol.decoder_id = "native_fim";
            return true;
        }
    }
    return false;
}

} // namespace

bool FimDecoder::decode_scanline(const std::vector<int32_t> &runs, bool starts_with_bar,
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
