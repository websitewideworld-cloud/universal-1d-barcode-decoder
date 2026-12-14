#ifndef BARCODE_INTERNAL_GRAY_IMAGE_HPP
#define BARCODE_INTERNAL_GRAY_IMAGE_HPP

#include "barcode/barcode_types.h"

#include <cstdint>
#include <vector>

namespace barcode {

struct GrayImageView {
    const uint8_t *data = nullptr;
    int32_t width = 0;
    int32_t height = 0;
    int32_t stride = 0;

    bool is_valid() const {
        return data != nullptr && width > 0 && height > 0 && stride >= width;
    }

    const uint8_t *row(int32_t y) const {
        return data + static_cast<size_t>(y) * static_cast<size_t>(stride);
    }
};

bool convert_to_gray(const uint8_t *pixels,
                     int32_t width,
                     int32_t height,
                     int32_t row_stride,
                     barcode_pixel_format_t format,
                     std::vector<uint8_t> &out_storage,
                     GrayImageView &out_view);

} // namespace barcode

#endif // BARCODE_INTERNAL_GRAY_IMAGE_HPP
