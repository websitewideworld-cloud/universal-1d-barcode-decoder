#ifndef BARCODE_TYPES_H
#define BARCODE_TYPES_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct barcode_engine barcode_engine_t;
typedef struct barcode_result_list barcode_result_list_t;

typedef enum barcode_status {
    BARCODE_STATUS_OK = 0,
    BARCODE_STATUS_INVALID_ARGUMENT = -1,
    BARCODE_STATUS_OUT_OF_MEMORY = -2,
    BARCODE_STATUS_NOT_FOUND = -3,
    BARCODE_STATUS_UNSUPPORTED_FORMAT = -4,
    BARCODE_STATUS_INTERNAL_ERROR = -5
} barcode_status_t;

typedef enum barcode_pixel_format {
    BARCODE_PIXEL_FORMAT_GRAY8 = 0,
    BARCODE_PIXEL_FORMAT_RGB888 = 1,
    BARCODE_PIXEL_FORMAT_RGBA8888 = 2,
    BARCODE_PIXEL_FORMAT_BGR888 = 3,
    BARCODE_PIXEL_FORMAT_BGRA8888 = 4
} barcode_pixel_format_t;

typedef enum barcode_format {
    BARCODE_FORMAT_UNKNOWN = 0,
    BARCODE_FORMAT_CODE_11 = 1,
    BARCODE_FORMAT_CODE_2_OF_5_STANDARD = 2,
    BARCODE_FORMAT_CODE_2_OF_5_IATA = 3,
    BARCODE_FORMAT_CODE_2_OF_5_DATA_LOGIC = 4,
    BARCODE_FORMAT_CODE_2_OF_5_INDUSTRIAL = 5,
    BARCODE_FORMAT_MSI_PLESSEY = 6,
    BARCODE_FORMAT_UK_PLESSEY = 7,
    BARCODE_FORMAT_CHANNEL_CODE = 8,
    BARCODE_FORMAT_FLATTERMARKEN = 9,
    BARCODE_FORMAT_BC412 = 10,
    BARCODE_FORMAT_PHARMACODE_ONE_TRACK = 11,
    BARCODE_FORMAT_PHARMACODE_TWO_TRACK = 12,
    BARCODE_FORMAT_AUSTRALIA_POST_STANDARD = 13,
    BARCODE_FORMAT_AUSTRALIA_POST_REPLY_PAID = 14,
    BARCODE_FORMAT_AUSTRALIA_POST_ROUTING = 15,
    BARCODE_FORMAT_AUSTRALIA_POST_REDIRECTION = 16,
    BARCODE_FORMAT_DUTCH_POST_KIX = 17,
    BARCODE_FORMAT_JAPAN_POST = 18,
    BARCODE_FORMAT_KOREA_POST = 19,
    BARCODE_FORMAT_USPS_PLANET = 20,
    BARCODE_FORMAT_USPS_INTELLIGENT_MAIL = 21,
    BARCODE_FORMAT_ROYAL_MAIL_MAILMARK = 22,
    BARCODE_FORMAT_BRAZILIAN_CEPNET = 23,
    BARCODE_FORMAT_FIM = 24,
    BARCODE_FORMAT_CODE_128 = 25,
    BARCODE_FORMAT_CODE_39 = 26,
    BARCODE_FORMAT_CODE_93 = 27,
    BARCODE_FORMAT_EAN_13 = 28,
    BARCODE_FORMAT_EAN_8 = 29,
    BARCODE_FORMAT_UPC_A = 30,
    BARCODE_FORMAT_UPC_E = 31,
    BARCODE_FORMAT_ITF = 32,
    BARCODE_FORMAT_CODABAR = 33,
    BARCODE_FORMAT_TELEPEN = 34,
    BARCODE_FORMAT_GS1_DATABAR_OMNIDIRECTIONAL = 35,
    BARCODE_FORMAT_DX_FILM_EDGE = 36
} barcode_format_t;

typedef struct barcode_rect {
    int32_t x;
    int32_t y;
    int32_t width;
    int32_t height;
} barcode_rect_t;

typedef struct barcode_result {
    barcode_format_t format;
    const uint8_t *payload;
    size_t payload_length;
    const char *text;
    int32_t orientation_degrees;
    barcode_rect_t bounding_box;
    const char *decoder_id;
} barcode_result_t;

#ifdef __cplusplus
}
#endif

#endif /* BARCODE_TYPES_H */
