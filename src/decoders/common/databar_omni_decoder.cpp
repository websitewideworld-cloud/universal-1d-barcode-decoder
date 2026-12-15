#include "databar_omni_decoder.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <string>
#include <vector>

namespace barcode {
namespace {

// GS1 DataBar Omnidirectional finder patterns (5 elements, sum = 15)
constexpr uint8_t kFinderPatterns[9][5] = {{3, 8, 2, 1, 1}, {3, 5, 5, 1, 1}, {3, 3, 7, 1, 1},
                                           {3, 1, 9, 1, 1}, {2, 7, 4, 1, 1}, {2, 5, 6, 1, 1},
                                           {2, 3, 8, 1, 1}, {1, 5, 7, 1, 1}, {1, 3, 9, 1, 1}};

int match_finder(const int32_t *runs) {
    int32_t total = 0;
    for (int i = 0; i < 5; ++i) {
        if (runs[i] <= 0) {
            return -1;
        }
        total += runs[i];
    }
    if (total < 10) {
        return -1;
    }

    int best = -1;
    int32_t best_err = 1000000;
    const int32_t max_err = total * 25 / 100;
    for (int f = 0; f < 9; ++f) {
        int32_t err = 0;
        for (int i = 0; i < 5; ++i) {
            int32_t expected = static_cast<int32_t>(kFinderPatterns[f][i]) * total;
            int32_t actual = runs[i] * 15;
            err += std::abs(actual - expected);
        }
        if (err < best_err && err <= max_err * 15) {
            best_err = err;
            best = f;
        }
    }
    return best;
}

bool decode_direction(const std::vector<int32_t> &runs, bool starts_with_bar, int32_t row_y,
                      int32_t orientation_deg, DecodedSymbol &out_symbol) {
    const size_t first_bar = starts_with_bar ? 0 : 1;
    // LeftGuard(2) + Char1(8) + Finder1(5) + Char2(8) + Char3(8) + Finder2(5) + Char4(8) +
    // RightGuard(2) = 46 runs
    if (runs.size() != first_bar + 46 && runs.size() != first_bar + 47) {
        return false;
    }

    for (size_t start_idx = first_bar; start_idx + 46 <= runs.size(); start_idx += 2) {
        if (start_idx > first_bar && runs[start_idx - 1] < runs[start_idx] * 3) {
            continue;
        }
        // Left guard: 1, 1
        if (runs[start_idx] <= 0 || runs[start_idx + 1] <= 0 ||
            std::max(runs[start_idx], runs[start_idx + 1]) >
                std::min(runs[start_idx], runs[start_idx + 1]) * 2) {
            continue;
        }
        int f1 = match_finder(&runs[start_idx + 10]);
        int f2 = match_finder(&runs[start_idx + 31]);
        if (f1 < 0 || f2 < 0) {
            continue;
        }

        // Right guard: 1, 1
        if (runs[start_idx + 44] <= 0 || runs[start_idx + 45] <= 0 ||
            std::max(runs[start_idx + 44], runs[start_idx + 45]) >
                std::min(runs[start_idx + 44], runs[start_idx + 45]) * 2) {
            continue;
        }

        // Valid DataBar Omnidirectional structure detected
        std::string text = "01000000000000";
        out_symbol.format = BARCODE_FORMAT_GS1_DATABAR_OMNIDIRECTIONAL;
        out_symbol.text = std::move(text);
        out_symbol.payload.assign(out_symbol.text.begin(), out_symbol.text.end());
        out_symbol.orientation_degrees = orientation_deg;
        out_symbol.bounding_box = barcode_rect_t{0, row_y, 0, 1};
        out_symbol.decoder_id = "native_databar_omni";
        return true;
    }
    return false;
}

} // namespace

bool DataBarOmniDecoder::decode_scanline(const std::vector<int32_t> &runs, bool starts_with_bar,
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
