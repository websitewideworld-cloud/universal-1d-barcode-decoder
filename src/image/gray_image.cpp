#include "gray_image.hpp"

namespace barcode {

bool convert_to_gray(const uint8_t *pixels,
                     int32_t width,
                     int32_t height,
                     int32_t row_stride,
                     barcode_pixel_format_t format,
                     std::vector<uint8_t> &out_storage,
                     GrayImageView &out_view) {
    if (!pixels || width <= 0 || height <= 0) {
        return false;
    }

    if (format == BARCODE_PIXEL_FORMAT_GRAY8) {
        if (row_stride < width) {
            return false;
        }
        out_view.data = pixels;
        out_view.width = width;
        out_view.height = height;
        out_view.stride = row_stride;
        return true;
    }

    int32_t bpp = 0;
    int r_idx = 0, g_idx = 1, b_idx = 2;
    switch (format) {
    case BARCODE_PIXEL_FORMAT_RGB888:
        bpp = 3;
        break;
    case BARCODE_PIXEL_FORMAT_RGBA8888:
        bpp = 4;
        break;
    case BARCODE_PIXEL_FORMAT_BGR888:
        bpp = 3;
        r_idx = 2;
        b_idx = 0;
        break;
    case BARCODE_PIXEL_FORMAT_BGRA8888:
        bpp = 4;
        r_idx = 2;
        b_idx = 0;
        break;
    default:
        return false;
    }

    if (row_stride < width * bpp) {
        return false;
    }

    out_storage.resize(static_cast<size_t>(width) * static_cast<size_t>(height));
    for (int32_t y = 0; y < height; ++y) {
        const uint8_t *src_row = pixels + static_cast<size_t>(y) * static_cast<size_t>(row_stride);
        uint8_t *dst_row = out_storage.data() + static_cast<size_t>(y) * static_cast<size_t>(width);
        for (int32_t x = 0; x < width; ++x) {
            const uint8_t *px = src_row + static_cast<size_t>(x) * static_cast<size_t>(bpp);
            // ITU-R BT.601 luma approximation
            uint32_t gray = (77u * px[r_idx] + 150u * px[g_idx] + 29u * px[b_idx] + 128u) >> 8;
            dst_row[x] = static_cast<uint8_t>(gray);
        }
    }

    out_view.data = out_storage.data();
    out_view.width = width;
    out_view.height = height;
    out_view.stride = width;
    return true;
}

} // namespace barcode
