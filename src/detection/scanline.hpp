#ifndef BARCODE_INTERNAL_SCANLINE_HPP
#define BARCODE_INTERNAL_SCANLINE_HPP

#include <cstdint>
#include <vector>

namespace barcode {

/**
 * @brief Binarizes a grayscale scanline using local/global adaptive thresholding
 *        and extracts alternating run-length widths (starting with white/quiet-zone or bar).
 *
 * @param row Pointer to grayscale row pixels.
 * @param width Number of pixels in the row.
 * @param out_runs Alternating run lengths in pixels.
 * @param out_starts_with_bar True if out_runs[0] is a dark bar, false if light space.
 */
void extract_run_lengths(const uint8_t *row,
                         int32_t width,
                         std::vector<int32_t> &out_runs,
                         bool &out_starts_with_bar);

} // namespace barcode

#endif // BARCODE_INTERNAL_SCANLINE_HPP
