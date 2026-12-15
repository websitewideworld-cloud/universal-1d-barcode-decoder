#ifndef BARCODE_INTERNAL_POSTAL_SAMPLER_HPP
#define BARCODE_INTERNAL_POSTAL_SAMPLER_HPP

#include "../image/gray_image.hpp"

#include <cstdint>
#include <vector>

namespace barcode {

enum class BarState : uint8_t {
    Tracker = 0,   // middle only
    Ascender = 1,  // top + middle
    Descender = 2, // middle + bottom
    Full = 3       // top + middle + bottom
};

/**
 * @brief Extracts vertical bar states from a height-modulated postal barcode image.
 */
std::vector<BarState> sample_postal_bars(const GrayImageView &view);

} // namespace barcode

#endif // BARCODE_INTERNAL_POSTAL_SAMPLER_HPP
