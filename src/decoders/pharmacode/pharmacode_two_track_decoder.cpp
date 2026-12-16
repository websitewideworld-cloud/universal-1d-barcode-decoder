#include "pharmacode_two_track_decoder.hpp"

#include "../../detection/postal_sampler.hpp"

#include <algorithm>
#include <cstdint>
#include <string>
#include <vector>

namespace barcode {

bool PharmacodeTwoTrackDecoder::decode_image(const GrayImageView &view,
                                             DecodedSymbol &out_symbol) const {
    if (!view.is_valid() || view.height < 4 || view.width < 6) {
        return false;
    }

    // Find vertical bounds of dark pixels
    int32_t min_y = view.height;
    int32_t max_y = -1;
    for (int32_t y = 0; y < view.height; ++y) {
        const uint8_t *row = view.row(y);
        for (int32_t x = 0; x < view.width; ++x) {
            if (row[x] < 128) {
                min_y = std::min(min_y, y);
                max_y = std::max(max_y, y);
            }
        }
    }
    if (max_y < min_y + 3) {
        return false;
    }

    const int32_t total_h = max_y - min_y + 1;
    const int32_t top_y = min_y + total_h / 4;
    const int32_t mid_y = min_y + total_h / 2;
    const int32_t bot_y = max_y - total_h / 4;

    const uint8_t *top_row = view.row(top_y);
    const uint8_t *mid_row = view.row(mid_y);
    const uint8_t *bot_row = view.row(bot_y);

    std::vector<BarState> bars;
    int32_t min_bw = view.width;
    int32_t max_bw = 0;
    int32_t min_sp = view.width;
    int32_t max_sp = 0;
    int32_t prev_end = -1;

    int32_t x = 0;
    while (x < view.width) {
        bool col_dark = (top_row[x] < 128) || (bot_row[x] < 128);
        if (!col_dark) {
            if (mid_row[x] < 128) {
                // Center tracker-only bar indicates 4-state postal (POSTNET/RM4SCC/etc.), not
                // Two-Track Pharmacode.
                return false;
            }
            ++x;
            continue;
        }
        int32_t bar_start = x;
        while (x < view.width && ((top_row[x] < 128) || (bot_row[x] < 128))) {
            ++x;
        }
        int32_t bw = x - bar_start;
        min_bw = std::min(min_bw, bw);
        max_bw = std::max(max_bw, bw);
        if (prev_end >= 0) {
            int32_t sp = bar_start - prev_end;
            min_sp = std::min(min_sp, sp);
            max_sp = std::max(max_sp, sp);
        }
        prev_end = x;

        int32_t cx = (bar_start + x - 1) / 2;
        bool has_top = top_row[cx] < 128;
        bool has_bot = bot_row[cx] < 128;
        if (has_top && has_bot) {
            bars.push_back(BarState::Full);
        } else if (has_top) {
            bars.push_back(BarState::Ascender);
        } else if (has_bot) {
            bars.push_back(BarState::Descender);
        } else {
            return false;
        }
    }

    if (bars.size() < 2 || bars.size() > 16 || min_bw <= 0 || max_bw > min_bw * 2 ||
        (bars.size() >= 2 && max_sp > min_sp * 2)) {
        return false;
    }

    uint32_t value = 0;
    uint32_t pow3 = 1;
    bool has_half_bar = false;
    for (size_t i = bars.size(); i > 0; --i) {
        BarState st = bars[i - 1];
        uint32_t digit = 0;
        if (st == BarState::Descender) {
            digit = 1;
            has_half_bar = true;
        } else if (st == BarState::Ascender) {
            digit = 2;
            has_half_bar = true;
        } else if (st == BarState::Full) {
            digit = 3;
        } else {
            return false;
        }
        value += digit * pow3;
        pow3 *= 3;
    }
    if (!has_half_bar || value < 4 || value > 64570080) {
        return false;
    }

    out_symbol.format = BARCODE_FORMAT_PHARMACODE_TWO_TRACK;
    out_symbol.text = std::to_string(value);
    out_symbol.payload.assign(out_symbol.text.begin(), out_symbol.text.end());
    out_symbol.orientation_degrees = 0;
    out_symbol.bounding_box = barcode_rect_t{0, 0, view.width, view.height};
    out_symbol.decoder_id = "native_pharmacode_2t";
    return true;
}

} // namespace barcode
