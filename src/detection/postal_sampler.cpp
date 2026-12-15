#include "postal_sampler.hpp"

#include <algorithm>

namespace barcode {

std::vector<BarState> sample_postal_bars(const GrayImageView &view) {
    std::vector<BarState> states;
    if (!view.is_valid() || view.height < 6 || view.width < 10) {
        return states;
    }

    // Find global vertical bounds of dark pixels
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
    if (max_y <= min_y + 2) {
        return states;
    }

    const int32_t total_h = max_y - min_y + 1;
    const int32_t top_y = min_y + total_h / 6;
    const int32_t mid_y = min_y + total_h / 2;
    const int32_t bot_y = max_y - total_h / 6;

    const uint8_t *mid_row = view.row(mid_y);
    int32_t x = 0;
    while (x < view.width) {
        if (mid_row[x] >= 128) {
            ++x;
            continue;
        }
        int32_t bar_start = x;
        while (x < view.width && mid_row[x] < 128) {
            ++x;
        }
        int32_t cx = (bar_start + x - 1) / 2;
        bool has_top = view.row(top_y)[cx] < 128;
        bool has_bot = view.row(bot_y)[cx] < 128;
        if (has_top && has_bot) {
            states.push_back(BarState::Full);
        } else if (has_top) {
            states.push_back(BarState::Ascender);
        } else if (has_bot) {
            states.push_back(BarState::Descender);
        } else {
            states.push_back(BarState::Tracker);
        }
    }
    return states;
}

} // namespace barcode
