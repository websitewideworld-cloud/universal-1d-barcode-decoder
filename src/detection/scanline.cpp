#include "scanline.hpp"

#include <algorithm>

namespace barcode {

void extract_run_lengths(const uint8_t *row,
                         int32_t width,
                         std::vector<int32_t> &out_runs,
                         bool &out_starts_with_bar) {
    out_runs.clear();
    out_starts_with_bar = false;
    if (!row || width <= 0) {
        return;
    }

    uint8_t min_val = 255;
    uint8_t max_val = 0;
    for (int32_t x = 0; x < width; ++x) {
        if (row[x] < min_val) min_val = row[x];
        if (row[x] > max_val) max_val = row[x];
    }

    // Reject flat/low-contrast scanlines
    if (static_cast<int>(max_val) - static_cast<int>(min_val) < 16) {
        return;
    }

    const uint8_t threshold = static_cast<uint8_t>((static_cast<int>(min_val) + static_cast<int>(max_val)) / 2);
    bool current_is_bar = (row[0] < threshold);
    out_starts_with_bar = current_is_bar;
    int32_t run_len = 1;

    for (int32_t x = 1; x < width; ++x) {
        bool is_bar = (row[x] < threshold);
        if (is_bar == current_is_bar) {
            ++run_len;
        } else {
            out_runs.push_back(run_len);
            current_is_bar = is_bar;
            run_len = 1;
        }
    }
    out_runs.push_back(run_len);
}

} // namespace barcode
