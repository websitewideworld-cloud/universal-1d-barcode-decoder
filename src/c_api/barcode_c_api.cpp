#include "barcode/barcode.h"

#include <new>
#include <vector>

struct barcode_engine {
    int reserved = 0;
};

struct barcode_result_list {
    std::vector<barcode_result_t> items;
};

extern "C" {

const char *barcode_engine_get_version(void) {
    return BARCODE_VERSION_STRING;
}

barcode_engine_t *barcode_engine_create(void) {
    return new (std::nothrow) barcode_engine_t();
}

void barcode_engine_destroy(barcode_engine_t *engine) {
    delete engine;
}

barcode_status_t barcode_engine_decode_gray(barcode_engine_t *engine,
                                            const uint8_t *gray_pixels,
                                            int32_t width,
                                            int32_t height,
                                            int32_t row_stride,
                                            barcode_result_list_t **out_results) {
    if (!engine || !gray_pixels || !out_results || width <= 0 || height <= 0 || row_stride < width) {
        return BARCODE_STATUS_INVALID_ARGUMENT;
    }

    auto *list = new (std::nothrow) barcode_result_list_t();
    if (!list) {
        return BARCODE_STATUS_OUT_OF_MEMORY;
    }

    *out_results = list;
    return BARCODE_STATUS_NOT_FOUND;
}

barcode_status_t barcode_engine_decode_image(barcode_engine_t *engine,
                                             const uint8_t *pixels,
                                             int32_t width,
                                             int32_t height,
                                             int32_t row_stride,
                                             barcode_pixel_format_t pixel_format,
                                             barcode_result_list_t **out_results) {
    if (!engine || !pixels || !out_results || width <= 0 || height <= 0 || row_stride <= 0) {
        return BARCODE_STATUS_INVALID_ARGUMENT;
    }
    if (pixel_format == BARCODE_PIXEL_FORMAT_GRAY8) {
        return barcode_engine_decode_gray(engine, pixels, width, height, row_stride, out_results);
    }
    auto *list = new (std::nothrow) barcode_result_list_t();
    if (!list) {
        return BARCODE_STATUS_OUT_OF_MEMORY;
    }
    *out_results = list;
    return BARCODE_STATUS_NOT_FOUND;
}

size_t barcode_engine_get_result_count(const barcode_result_list_t *results) {
    return results ? results->items.size() : 0;
}

barcode_status_t barcode_engine_get_result(const barcode_result_list_t *results,
                                           size_t index,
                                           barcode_result_t *out_result) {
    if (!results || !out_result || index >= results->items.size()) {
        return BARCODE_STATUS_INVALID_ARGUMENT;
    }
    *out_result = results->items[index];
    return BARCODE_STATUS_OK;
}

void barcode_engine_free_results(barcode_result_list_t *results) {
    delete results;
}

size_t barcode_engine_get_supported_formats(barcode_format_t *out_formats,
                                            size_t max_formats) {
    (void)out_formats;
    (void)max_formats;
    /* No format is claimed supported until independent test vectors pass. */
    return 0;
}

} /* extern "C" */
