#ifndef BARCODE_INTERNAL_SCANLINE_HPP
#define BARCODE_INTERNAL_SCANLINE_HPP

#include <cstdint>
#include <vector>

namespace barcode {

enum class ScanlineMode {
    GlobalMidpoint = 0,
    LocalAdaptive = 1,
    LocalAdaptiveMedian3 = 2,
    Subpixel4xSharpen = 3,
};

struct ScanlineScratch {
    std::vector<uint8_t> work;
    std::vector<int32_t> blk_thr;
    std::vector<int32_t> blk_cx;
    std::vector<int32_t> left_thr;
    std::vector<int32_t> right_thr;
};

/**
 * @brief Binarizes a grayscale scanline using global midpoint thresholding
 *        and extracts alternating run-length widths (starting with white/quiet-zone or bar).
 */
void extract_run_lengths(const uint8_t *row, int32_t width, std::vector<int32_t> &out_runs,
                         bool &out_starts_with_bar);

/**
 * @brief Binarizes a grayscale scanline using configurable preprocessing (local adaptive
 *        thresholding, 3-tap median impulse filtering, 4x subpixel edge sharpening,
 *        and inverted reflectance).
 */
void extract_run_lengths_mode(const uint8_t *row, int32_t width, ScanlineMode mode, bool invert,
                              std::vector<int32_t> &out_runs, bool &out_starts_with_bar);

/**
 * @brief Same as extract_run_lengths_mode, reusing caller-owned scratch buffers to avoid
 *        per-scanline heap allocations.
 */
void extract_run_lengths_mode(const uint8_t *row, int32_t width, ScanlineMode mode, bool invert,
                              std::vector<int32_t> &out_runs, bool &out_starts_with_bar,
                              ScanlineScratch &scratch);

} // namespace barcode

#endif // BARCODE_INTERNAL_SCANLINE_HPP
