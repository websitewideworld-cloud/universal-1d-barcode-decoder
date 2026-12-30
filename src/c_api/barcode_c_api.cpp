#include "barcode/barcode.h"

#include "../decoders/code11/code11_decoder.hpp"
#include "../decoders/code2of5/datalogic_2of5_decoder.hpp"
#include "../decoders/code2of5/iata_2of5_decoder.hpp"
#include "../decoders/code2of5/industrial_2of5_decoder.hpp"
#include "../decoders/code2of5/itf14_decoder.hpp"
#include "../decoders/code2of5/itf_decoder.hpp"
#include "../decoders/code2of5/itf_variants_decoder.hpp"
#include "../decoders/code2of5/matrix_2of5_decoder.hpp"
#include "../decoders/code2of5/nec_2of5_decoder.hpp"
#include "../decoders/code2of5/standard_2of5_decoder.hpp"
#include "../decoders/common/codabar_decoder.hpp"
#include "../decoders/common/codablock_f_decoder.hpp"
#include "../decoders/common/code128_decoder.hpp"
#include "../decoders/common/code39_decoder.hpp"
#include "../decoders/common/code93_decoder.hpp"
#include "../decoders/common/databar_expanded_decoder.hpp"
#include "../decoders/common/databar_limited_decoder.hpp"
#include "../decoders/common/databar_omni_decoder.hpp"
#include "../decoders/common/databar_stacked_decoder.hpp"
#include "../decoders/common/databar_variants_decoder.hpp"
#include "../decoders/common/decoder_interface.hpp"
#include "../decoders/common/ean_addon_decoder.hpp"
#include "../decoders/common/ean_upc_decoder.hpp"
#include "../decoders/common/extended_variants_decoder.hpp"
#include "../decoders/common/gs1_128_decoder.hpp"
#include "../decoders/common/stacked_1d_decoder.hpp"
#include "../decoders/common/telepen_decoder.hpp"
#include "../decoders/msi/msi_decoder.hpp"
#include "../decoders/msi/uk_plessey_decoder.hpp"
#include "../decoders/other/batch11_decoders.hpp"
#include "../decoders/other/bc412_decoder.hpp"
#include "../decoders/other/channel_code_decoder.hpp"
#include "../decoders/other/code32_decoder.hpp"
#include "../decoders/other/code39_variants_decoder.hpp"
#include "../decoders/other/dx_film_edge_decoder.hpp"
#include "../decoders/other/flattermarken_decoder.hpp"
#include "../decoders/other/patch_code_decoder.hpp"
#include "../decoders/other/posicode_decoder.hpp"
#include "../decoders/other/pzn_decoder.hpp"
#include "../decoders/pharmacode/pharmacode_one_track_decoder.hpp"
#include "../decoders/pharmacode/pharmacode_two_track_decoder.hpp"
#include "../decoders/postal/auspost_decoder.hpp"
#include "../decoders/postal/batch9_postal_decoder.hpp"
#include "../decoders/postal/cepnet_decoder.hpp"
#include "../decoders/postal/fim_decoder.hpp"
#include "../decoders/postal/imb_decoder.hpp"
#include "../decoders/postal/japanpost_decoder.hpp"
#include "../decoders/postal/kix_decoder.hpp"
#include "../decoders/postal/korea_post_decoder.hpp"
#include "../decoders/postal/mailmark_decoder.hpp"
#include "../decoders/postal/planet_decoder.hpp"
#include "../decoders/postal/postal_variants_decoder.hpp"
#include "../decoders/postal/postnet_decoder.hpp"
#include "../decoders/postal/rm4scc_decoder.hpp"
#include "../decoders/postal/upu_id_tag_decoder.hpp"
#include "../detection/scanline.hpp"
#include "../image/gray_image.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <map>
#include <memory>
#include <new>
#include <string>
#include <tuple>
#include <vector>

struct barcode_engine {
    std::vector<std::unique_ptr<barcode::OneDDecoder>> decoders;
};

struct barcode_result_list {
    std::vector<barcode::DecodedSymbol> storage;
    std::vector<barcode_result_t> items;
};

struct DecodeConfig {
    uint32_t flags = BARCODE_DECODE_FLAG_DEFAULT;
    int32_t max_results = 0; // 0 = unlimited
    int32_t orientation_hint_degrees = -1;
};

struct DecodeScratch {
    std::vector<int32_t> runs;
    std::vector<uint8_t> column;
    std::vector<uint8_t> smoothed_row;
    std::vector<uint8_t> rot_buf;
    std::vector<uint8_t> skew_buf;
    std::vector<uint8_t> inv_buf;
    std::vector<uint8_t> down_buf;
    barcode::ScanlineScratch scanline;
};

static bool parse_decode_options(const barcode_decode_options_t *options, DecodeConfig &out) {
    out = DecodeConfig{};
    if (!options) {
        return true;
    }
    if (options->struct_size < sizeof(size_t)) {
        return false;
    }
    if (options->struct_size >= offsetof(barcode_decode_options_t, flags) + sizeof(uint32_t)) {
        out.flags = options->flags;
    }
    if (options->struct_size >=
        offsetof(barcode_decode_options_t, max_results) + sizeof(int32_t)) {
        if (options->max_results < 0) {
            return false;
        }
        out.max_results = options->max_results;
    }
    if (options->struct_size >=
        offsetof(barcode_decode_options_t, orientation_hint_degrees) + sizeof(int32_t)) {
        out.orientation_hint_degrees = options->orientation_hint_degrees;
    }
    return true;
}

static bool reached_max_results(const barcode_result_list_t *list, int32_t max_results) {
    return max_results > 0 && static_cast<int32_t>(list->storage.size()) >= max_results;
}

static bool has_flag(uint32_t flags, barcode_decode_flags_t flag) {
    return (flags & static_cast<uint32_t>(flag)) != 0u;
}

static bool is_weak_fallback_format(barcode_format_t fmt) {
    return fmt == BARCODE_FORMAT_DAFT || fmt == BARCODE_FORMAT_PHARMACODE_ONE_TRACK ||
           fmt == BARCODE_FORMAT_PHARMACODE_TWO_TRACK;
}

static bool is_short_unchecksummed_2of5(barcode_format_t fmt, const std::string &text) {
    if (text.size() > 2) {
        return false;
    }
    return fmt == BARCODE_FORMAT_ITF || fmt == BARCODE_FORMAT_CODE_2_OF_5_STANDARD ||
           fmt == BARCODE_FORMAT_CODE_2_OF_5_IATA || fmt == BARCODE_FORMAT_CODE_2_OF_5_DATA_LOGIC ||
           fmt == BARCODE_FORMAT_CODE_2_OF_5_INDUSTRIAL || fmt == BARCODE_FORMAT_MATRIX_2_OF_5 ||
           fmt == BARCODE_FORMAT_NEC_2_OF_5;
}

static int32_t min_consensus_hits(int32_t span_dim, barcode_format_t fmt, const std::string &text) {
    if (span_dim < 4) {
        return 1;
    }
    if (is_short_unchecksummed_2of5(fmt, text) || text.size() <= 1) {
        return (span_dim >= 16) ? 4 : 2;
    }
    return 2;
}

static void add_unique_symbol(barcode_result_list_t *list, barcode::DecodedSymbol sym,
                              int32_t max_results) {
    if (reached_max_results(list, max_results)) {
        return;
    }
    for (const auto &existing : list->storage) {
        if (existing.format == sym.format && existing.text == sym.text) {
            return;
        }
    }
    list->storage.push_back(std::move(sym));
}

static bool run_image_decoders(barcode_engine_t *engine, const barcode::GrayImageView &view,
                               bool weak_only, int32_t base_orient, int32_t max_results,
                               barcode_result_list_t *list) {
    const size_t before = list->storage.size();
    for (const auto &decoder : engine->decoders) {
        if (reached_max_results(list, max_results)) {
            break;
        }
        const bool is_weak = is_weak_fallback_format(decoder->format());
        if (weak_only ? !is_weak : is_weak) {
            continue;
        }
        barcode::DecodedSymbol sym;
        if (decoder->decode_image(view, sym)) {
            sym.orientation_degrees = (sym.orientation_degrees + base_orient) % 360;
            add_unique_symbol(list, std::move(sym), max_results);
        }
    }
    return list->storage.size() > before;
}

static bool run_scanline_consensus(barcode_engine_t *engine, const barcode::GrayImageView &view,
                                   barcode::ScanlineMode mode, bool invert, int32_t num_samples,
                                   int32_t base_orient, int32_t max_results, DecodeScratch &scratch,
                                   barcode_result_list_t *list) {
    if (reached_max_results(list, max_results)) {
        return true;
    }
    using Key = std::pair<barcode_format_t, std::string>;
    struct Vote {
        int32_t hits = 0;
        barcode::DecodedSymbol first_sym;
    };

    std::vector<int32_t> &runs = scratch.runs;
    bool found_any = false;

    // Horizontal scanlines across rows
    {
        std::map<Key, Vote> votes;
        const int32_t step = std::max<int32_t>(1, view.height / num_samples);
        std::vector<uint8_t> &smoothed_row = scratch.smoothed_row;
        for (int32_t y = 0; y < view.height; y += step) {
            const uint8_t *row_ptr = view.row(y);
            if (mode == barcode::ScanlineMode::Subpixel4xSharpen && view.height >= 3) {
                smoothed_row.resize(static_cast<size_t>(view.width));
                const uint8_t *rp = view.row(std::max<int32_t>(0, y - 1));
                const uint8_t *rc = view.row(y);
                const uint8_t *rn = view.row(std::min<int32_t>(view.height - 1, y + 1));
                for (int32_t x = 0; x < view.width; ++x) {
                    smoothed_row[static_cast<size_t>(x)] = static_cast<uint8_t>(
                        (static_cast<uint32_t>(rp[x]) + 2u * rc[x] + rn[x]) >> 2);
                }
                row_ptr = smoothed_row.data();
            }
            bool starts_with_bar = false;
            barcode::extract_run_lengths_mode(row_ptr, view.width, mode, invert, runs,
                                              starts_with_bar, scratch.scanline);
            if (runs.size() < 5) {
                continue;
            }
            for (const auto &decoder : engine->decoders) {
                if (is_weak_fallback_format(decoder->format())) {
                    continue;
                }
                barcode::DecodedSymbol sym;
                if (decoder->decode_scanline(runs, starts_with_bar, y, sym)) {
                    Key k{sym.format, sym.text};
                    auto &v = votes[k];
                    if (v.hits == 0) {
                        sym.orientation_degrees = (sym.orientation_degrees + base_orient) % 360;
                        v.first_sym = std::move(sym);
                    }
                    ++v.hits;
                }
            }
        }
        for (auto &kv : votes) {
            if (reached_max_results(list, max_results)) {
                break;
            }
            const int32_t min_hits =
                min_consensus_hits(view.height, kv.first.first, kv.first.second);
            if (kv.second.hits >= min_hits) {
                add_unique_symbol(list, std::move(kv.second.first_sym), max_results);
                found_any = true;
            }
        }
    }
    if (found_any) {
        return true;
    }

    // Vertical scanlines across columns (handles 90 / 270 deg 1D linear barcodes)
    {
        std::map<Key, Vote> votes;
        const int32_t x_step = std::max<int32_t>(1, view.width / num_samples);
        std::vector<uint8_t> &column = scratch.column;
        column.resize(static_cast<size_t>(view.height));
        for (int32_t x = 0; x < view.width; x += x_step) {
            for (int32_t y = 0; y < view.height; ++y) {
                column[static_cast<size_t>(y)] = view.row(y)[x];
            }
            bool starts_with_bar = false;
            barcode::extract_run_lengths_mode(column.data(), view.height, mode, invert, runs,
                                              starts_with_bar, scratch.scanline);
            if (runs.size() < 5) {
                continue;
            }
            for (const auto &decoder : engine->decoders) {
                if (is_weak_fallback_format(decoder->format())) {
                    continue;
                }
                barcode::DecodedSymbol sym;
                if (decoder->decode_scanline(runs, starts_with_bar, x, sym)) {
                    const int32_t col_orient = (sym.orientation_degrees == 180) ? 270 : 90;
                    sym.orientation_degrees = (col_orient + base_orient) % 360;
                    sym.bounding_box = barcode_rect_t{x, 0, 1, view.height};
                    Key k{sym.format, sym.text};
                    auto &v = votes[k];
                    if (v.hits == 0) {
                        v.first_sym = std::move(sym);
                    }
                    ++v.hits;
                }
            }
        }
        for (auto &kv : votes) {
            if (reached_max_results(list, max_results)) {
                break;
            }
            const int32_t min_hits =
                min_consensus_hits(view.width, kv.first.first, kv.first.second);
            if (kv.second.hits >= min_hits) {
                add_unique_symbol(list, std::move(kv.second.first_sym), max_results);
                found_any = true;
            }
        }
    }
    return found_any;
}

static bool try_structured_view(barcode_engine_t *engine, const barcode::GrayImageView &view,
                                int32_t base_orient, bool fast_only, bool try_harder,
                                int32_t max_results, DecodeScratch &scratch,
                                barcode_result_list_t *list) {
    if (run_image_decoders(engine, view, false, base_orient, max_results, list)) {
        return true;
    }
    if (run_scanline_consensus(engine, view, barcode::ScanlineMode::GlobalMidpoint, false, 16,
                               base_orient, max_results, scratch, list)) {
        return true;
    }
    if (run_scanline_consensus(engine, view, barcode::ScanlineMode::LocalAdaptive, false, 24,
                               base_orient, max_results, scratch, list)) {
        return true;
    }
    if (fast_only || !try_harder) {
        return false;
    }
    if (run_scanline_consensus(engine, view, barcode::ScanlineMode::LocalAdaptiveMedian3, false, 24,
                               base_orient, max_results, scratch, list)) {
        return true;
    }
    if (run_scanline_consensus(engine, view, barcode::ScanlineMode::Subpixel4xSharpen, false, 24,
                               base_orient, max_results, scratch, list)) {
        return true;
    }
    return false;
}

static barcode_status_t decode_gray_view(barcode_engine_t *engine,
                                         const barcode::GrayImageView &view,
                                         const DecodeConfig &cfg,
                                         barcode_result_list_t **out_results) {
    auto *list = new (std::nothrow) barcode_result_list_t();
    if (!list) {
        return BARCODE_STATUS_OUT_OF_MEMORY;
    }

    // Fast empty / uniform-frame rejection (contrast range <= 10)
    if (!barcode::has_sufficient_contrast(view, 10)) {
        *out_results = list;
        return BARCODE_STATUS_NOT_FOUND;
    }

    DecodeScratch scratch;
    const bool try_inverted = has_flag(cfg.flags, BARCODE_DECODE_FLAG_TRY_INVERTED);
    const bool try_rotate = has_flag(cfg.flags, BARCODE_DECODE_FLAG_TRY_ROTATE);
    const bool try_deskew = has_flag(cfg.flags, BARCODE_DECODE_FLAG_TRY_DESKEW);
    const bool try_downscale = has_flag(cfg.flags, BARCODE_DECODE_FLAG_TRY_DOWNSCALE);
    const bool try_harder = has_flag(cfg.flags, BARCODE_DECODE_FLAG_TRY_HARDER);
    const int32_t max_results = cfg.max_results;

    barcode::GrayImageView work_view = view;
    barcode::GrayImageView stripped;
    bool has_border = barcode::try_strip_outer_border(view, stripped);

    // Optional orientation hint: try the hinted rotation first
    int32_t tried_hint_deg = 0;
    if (cfg.orientation_hint_degrees == 90 || cfg.orientation_hint_degrees == 180 ||
        cfg.orientation_hint_degrees == 270) {
        tried_hint_deg = cfg.orientation_hint_degrees;
        barcode::GrayImageView rv;
        if (tried_hint_deg == 180) {
            rv = barcode::make_rotated_180(work_view, scratch.rot_buf);
        } else if (tried_hint_deg == 90) {
            rv = barcode::make_rotated_90(work_view, scratch.rot_buf);
        } else {
            rv = barcode::make_rotated_270(work_view, scratch.rot_buf);
        }
        if (rv.is_valid()) {
            try_structured_view(engine, rv, tried_hint_deg, false, try_harder, max_results, scratch,
                                list);
        }
    }

    // Stage 0 & 1: Native 0-deg full view (fast clean -> local adaptive -> median3 -> 4x subpixel)
    if (list->storage.empty()) {
        if (!try_structured_view(engine, work_view, 0, false, try_harder, max_results, scratch,
                                 list)) {
            if (has_border) {
                work_view = stripped;
                try_structured_view(engine, work_view, 0, false, try_harder, max_results, scratch,
                                    list);
            }
        }
    }

    // Stage 1b: Fast inverted scanline path (zero full-image allocation)
    if (list->storage.empty() && try_inverted) {
        if (!run_scanline_consensus(engine, work_view, barcode::ScanlineMode::GlobalMidpoint, true,
                                    16, 0, max_results, scratch, list)) {
            run_scanline_consensus(engine, work_view, barcode::ScanlineMode::LocalAdaptive, true,
                                   24, 0, max_results, scratch, list);
        }
    }

    // Stage 1c: Progressive downscaled 2x / 3x / 4x fallback for large/high-res frames
    if (list->storage.empty() && try_downscale) {
        for (int32_t factor : {2, 3, 4}) {
            if (work_view.width / factor < 64 || work_view.height / factor < 24) {
                break;
            }
            barcode::GrayImageView dv =
                barcode::make_downscaled(work_view, factor, scratch.down_buf);
            if (!dv.is_valid()) {
                continue;
            }
            if (run_scanline_consensus(engine, dv, barcode::ScanlineMode::GlobalMidpoint, false, 16,
                                       0, max_results, scratch, list) ||
                run_scanline_consensus(engine, dv, barcode::ScanlineMode::LocalAdaptive, false, 24,
                                       0, max_results, scratch, list) ||
                (try_inverted &&
                 run_scanline_consensus(engine, dv, barcode::ScanlineMode::GlobalMidpoint, true, 16,
                                        0, max_results, scratch, list))) {
                break;
            }
        }
    }

    // Stage 2: 180 / 90 / 270 deg rotations for directional image-based & 180-deg decoders
    if (list->storage.empty() && try_rotate) {
        for (int deg : {180, 90, 270}) {
            if (deg == tried_hint_deg) {
                continue;
            }
            barcode::GrayImageView rv;
            if (deg == 180) {
                rv = barcode::make_rotated_180(work_view, scratch.rot_buf);
            } else if (deg == 90) {
                rv = barcode::make_rotated_90(work_view, scratch.rot_buf);
            } else {
                rv = barcode::make_rotated_270(work_view, scratch.rot_buf);
            }
            if (!rv.is_valid()) {
                continue;
            }
            if (run_image_decoders(engine, rv, false, deg, max_results, list) ||
                (deg == 180 &&
                 run_scanline_consensus(engine, rv, barcode::ScanlineMode::LocalAdaptive, false, 16,
                                        deg, max_results, scratch, list))) {
                break;
            }
        }
    }

    // Stage 3: Small-angle projection deskew fallback (-15..+15 deg)
    if (list->storage.empty() && try_deskew && try_harder && work_view.width >= 20 &&
        work_view.height >= 20) {
        const auto angles = barcode::estimate_skew_angles(work_view);
        for (float ang : angles) {
            barcode::GrayImageView sv =
                barcode::make_rotated_angle(work_view, ang, scratch.skew_buf, 255);
            if (!sv.is_valid()) {
                continue;
            }
            if (run_image_decoders(engine, sv, false, 0, max_results, list) ||
                run_scanline_consensus(engine, sv, barcode::ScanlineMode::LocalAdaptive, false, 24,
                                       0, max_results, scratch, list) ||
                run_scanline_consensus(engine, sv, barcode::ScanlineMode::Subpixel4xSharpen, false,
                                       24, 0, max_results, scratch, list)) {
                break;
            }
        }
    }

    // Stage 4: Full inverted reflectance (light bars on dark background) for image-based decoders
    if (list->storage.empty() && try_inverted) {
        barcode::GrayImageView iv = barcode::make_inverted(work_view, scratch.inv_buf);
        if (iv.is_valid()) {
            try_structured_view(engine, iv, 0, false, try_harder, max_results, scratch, list);
        }
    }

    // Stage 5: Unchecksummed fallback decoders in strict specificity order
    // (Pharmacode Two-Track -> Pharmacode One-Track -> DAFT)
    if (list->storage.empty() && try_harder) {
        auto try_weak_format = [&](barcode_format_t target_fmt, const barcode::GrayImageView &v,
                                   int32_t deg) -> bool {
            for (const auto &decoder : engine->decoders) {
                if (decoder->format() == target_fmt) {
                    barcode::DecodedSymbol sym;
                    if (decoder->decode_image(v, sym)) {
                        sym.orientation_degrees = (sym.orientation_degrees + deg) % 360;
                        add_unique_symbol(list, std::move(sym), max_results);
                        return true;
                    }
                }
            }
            return false;
        };

        for (barcode_format_t weak_fmt :
             {BARCODE_FORMAT_PHARMACODE_TWO_TRACK, BARCODE_FORMAT_PHARMACODE_ONE_TRACK,
              BARCODE_FORMAT_DAFT}) {
            if (try_weak_format(weak_fmt, work_view, 0)) {
                break;
            }
        }
        if (list->storage.empty() && try_inverted) {
            barcode::GrayImageView iv = barcode::make_inverted(work_view, scratch.inv_buf);
            if (iv.is_valid()) {
                for (barcode_format_t weak_fmt :
                     {BARCODE_FORMAT_PHARMACODE_TWO_TRACK, BARCODE_FORMAT_PHARMACODE_ONE_TRACK,
                      BARCODE_FORMAT_DAFT}) {
                    if (try_weak_format(weak_fmt, iv, 0)) {
                        break;
                    }
                }
            }
        }
    }

    list->items.reserve(list->storage.size());
    for (const auto &sym : list->storage) {
        barcode_result_t item{};
        item.format = sym.format;
        item.payload = sym.payload.empty() ? nullptr : sym.payload.data();
        item.payload_length = sym.payload.size();
        item.text = sym.text.c_str();
        item.orientation_degrees = sym.orientation_degrees;
        item.bounding_box = sym.bounding_box;
        item.decoder_id = sym.decoder_id.c_str();
        list->items.push_back(item);
    }

    *out_results = list;
    return list->items.empty() ? BARCODE_STATUS_NOT_FOUND : BARCODE_STATUS_OK;
}

extern "C" {

const char *barcode_engine_get_version(void) { return BARCODE_VERSION_STRING; }

barcode_engine_t *barcode_engine_create(void) {
    auto *engine = new (std::nothrow) barcode_engine_t();
    if (engine) {
        engine->decoders.push_back(std::make_unique<barcode::Code128Decoder>());
        engine->decoders.push_back(std::make_unique<barcode::Code39Decoder>());
        engine->decoders.push_back(std::make_unique<barcode::Code93Decoder>());
        engine->decoders.push_back(std::make_unique<barcode::ItfDecoder>());
        engine->decoders.push_back(std::make_unique<barcode::Standard2of5Decoder>());
        engine->decoders.push_back(std::make_unique<barcode::Iata2of5Decoder>());
        engine->decoders.push_back(std::make_unique<barcode::DataLogic2of5Decoder>());
        engine->decoders.push_back(std::make_unique<barcode::CodabarDecoder>());
        engine->decoders.push_back(std::make_unique<barcode::EanUpcDecoder>(BARCODE_FORMAT_EAN_13));
        engine->decoders.push_back(std::make_unique<barcode::EanUpcDecoder>(BARCODE_FORMAT_EAN_8));
        engine->decoders.push_back(std::make_unique<barcode::EanUpcDecoder>(BARCODE_FORMAT_UPC_A));
        engine->decoders.push_back(std::make_unique<barcode::EanUpcDecoder>(BARCODE_FORMAT_UPC_E));
        engine->decoders.push_back(std::make_unique<barcode::MsiDecoder>());
        engine->decoders.push_back(std::make_unique<barcode::Code11Decoder>());
        engine->decoders.push_back(std::make_unique<barcode::TelepenDecoder>());
        engine->decoders.push_back(std::make_unique<barcode::PharmacodeOneTrackDecoder>());
        engine->decoders.push_back(std::make_unique<barcode::DataBarOmniDecoder>());
        engine->decoders.push_back(std::make_unique<barcode::DxFilmEdgeDecoder>());
        engine->decoders.push_back(std::make_unique<barcode::Matrix2of5Decoder>());
        engine->decoders.push_back(std::make_unique<barcode::FimDecoder>());
        engine->decoders.push_back(std::make_unique<barcode::Code32Decoder>());
        engine->decoders.push_back(std::make_unique<barcode::PznDecoder>());
        engine->decoders.push_back(std::make_unique<barcode::DataBarLimitedDecoder>());
        engine->decoders.push_back(std::make_unique<barcode::UkPlesseyDecoder>());
        engine->decoders.push_back(std::make_unique<barcode::ChannelCodeDecoder>());
        engine->decoders.push_back(std::make_unique<barcode::FlattermarkenDecoder>());
        engine->decoders.push_back(std::make_unique<barcode::Bc412Decoder>());
        engine->decoders.push_back(std::make_unique<barcode::PostnetDecoder>());
        engine->decoders.push_back(std::make_unique<barcode::PlanetDecoder>());
        engine->decoders.push_back(std::make_unique<barcode::Rm4sccDecoder>());
        engine->decoders.push_back(std::make_unique<barcode::KixDecoder>());
        engine->decoders.push_back(std::make_unique<barcode::AusPostDecoder>());
        engine->decoders.push_back(std::make_unique<barcode::ImbDecoder>());
        engine->decoders.push_back(std::make_unique<barcode::JapanPostDecoder>());
        engine->decoders.push_back(std::make_unique<barcode::MailmarkDecoder>());
        engine->decoders.push_back(std::make_unique<barcode::CepNetDecoder>());
        engine->decoders.push_back(std::make_unique<barcode::KoreaPostDecoder>());
        engine->decoders.push_back(std::make_unique<barcode::DataBarExpandedDecoder>());
        engine->decoders.push_back(std::make_unique<barcode::DataBarStackedDecoder>());
        engine->decoders.push_back(std::make_unique<barcode::PharmacodeTwoTrackDecoder>());
        engine->decoders.push_back(std::make_unique<barcode::Gs1128Decoder>());
        engine->decoders.push_back(std::make_unique<barcode::Itf14Decoder>());
        engine->decoders.push_back(
            std::make_unique<barcode::EanAddonDecoder>(BARCODE_FORMAT_EAN_2));
        engine->decoders.push_back(
            std::make_unique<barcode::EanAddonDecoder>(BARCODE_FORMAT_EAN_5));
        engine->decoders.push_back(
            std::make_unique<barcode::ItfVariantDecoder>(BARCODE_FORMAT_ITF_6));
        engine->decoders.push_back(
            std::make_unique<barcode::ItfVariantDecoder>(BARCODE_FORMAT_DEUTSCHE_POST_IDENTCODE));
        engine->decoders.push_back(
            std::make_unique<barcode::ItfVariantDecoder>(BARCODE_FORMAT_DEUTSCHE_POST_LEITCODE));
        engine->decoders.push_back(std::make_unique<barcode::Industrial2of5Decoder>());
        engine->decoders.push_back(
            std::make_unique<barcode::DataBarVariantDecoder>(BARCODE_FORMAT_GS1_DATABAR_TRUNCATED));
        engine->decoders.push_back(std::make_unique<barcode::DataBarVariantDecoder>(
            BARCODE_FORMAT_GS1_DATABAR_STACKED_OMNI));
        engine->decoders.push_back(std::make_unique<barcode::DataBarVariantDecoder>(
            BARCODE_FORMAT_GS1_DATABAR_EXPANDED_STACKED));
        engine->decoders.push_back(std::make_unique<barcode::CodablockFDecoder>());
        engine->decoders.push_back(
            std::make_unique<barcode::Stacked1DDecoder>(BARCODE_FORMAT_CODE_16K));
        engine->decoders.push_back(
            std::make_unique<barcode::Stacked1DDecoder>(BARCODE_FORMAT_CODE_49));
        engine->decoders.push_back(std::make_unique<barcode::PatchCodeDecoder>());
        engine->decoders.push_back(
            std::make_unique<barcode::PostalVariantDecoder>(BARCODE_FORMAT_POSTBAR_C10));
        engine->decoders.push_back(
            std::make_unique<barcode::PostalVariantDecoder>(BARCODE_FORMAT_POSTBAR_D22));
        engine->decoders.push_back(
            std::make_unique<barcode::PostalVariantDecoder>(BARCODE_FORMAT_POSTBAR_G12));
        engine->decoders.push_back(
            std::make_unique<barcode::PostalVariantDecoder>(BARCODE_FORMAT_SINGAPORE_POST));
        engine->decoders.push_back(
            std::make_unique<barcode::Code39VariantDecoder>(BARCODE_FORMAT_TRI_OPTIC));
        engine->decoders.push_back(
            std::make_unique<barcode::Code39VariantDecoder>(BARCODE_FORMAT_HIBC_CODE39));
        engine->decoders.push_back(
            std::make_unique<barcode::Code39VariantDecoder>(BARCODE_FORMAT_LOGMARS));
        engine->decoders.push_back(
            std::make_unique<barcode::Code39VariantDecoder>(BARCODE_FORMAT_VIN));
        engine->decoders.push_back(
            std::make_unique<barcode::Code39VariantDecoder>(BARCODE_FORMAT_CODE_39_EXTENDED));
        engine->decoders.push_back(
            std::make_unique<barcode::ExtendedVariantDecoder>(BARCODE_FORMAT_HIBC_CODE128));
        engine->decoders.push_back(
            std::make_unique<barcode::ExtendedVariantDecoder>(BARCODE_FORMAT_CODE_93_EXTENDED));
        engine->decoders.push_back(
            std::make_unique<barcode::ExtendedVariantDecoder>(BARCODE_FORMAT_TELEPEN_NUMERIC));
        engine->decoders.push_back(
            std::make_unique<barcode::Batch9PostalDecoder>(BARCODE_FORMAT_SWISS_POST));
        engine->decoders.push_back(
            std::make_unique<barcode::Batch9PostalDecoder>(BARCODE_FORMAT_CHINA_POST));
        engine->decoders.push_back(
            std::make_unique<barcode::Batch11Decoder>(BARCODE_FORMAT_PLESSEY));
        engine->decoders.push_back(std::make_unique<barcode::Batch11Decoder>(BARCODE_FORMAT_DAFT));
        engine->decoders.push_back(std::make_unique<barcode::Batch11Decoder>(BARCODE_FORMAT_DPD));
        engine->decoders.push_back(
            std::make_unique<barcode::Batch11Decoder>(BARCODE_FORMAT_ISBN_13));
        engine->decoders.push_back(std::make_unique<barcode::Batch11Decoder>(BARCODE_FORMAT_ISSN));
        engine->decoders.push_back(
            std::make_unique<barcode::Batch11Decoder>(BARCODE_FORMAT_JAN_13));
        engine->decoders.push_back(std::make_unique<barcode::Nec2of5Decoder>());
        engine->decoders.push_back(std::make_unique<barcode::UpuIdTagDecoder>());
        engine->decoders.push_back(std::make_unique<barcode::PosiCodeDecoder>());
    }
    return engine;
}

void barcode_engine_destroy(barcode_engine_t *engine) { delete engine; }

void barcode_decode_options_init(barcode_decode_options_t *options) {
    if (!options) {
        return;
    }
    options->struct_size = sizeof(barcode_decode_options_t);
    options->flags = BARCODE_DECODE_FLAG_DEFAULT;
    options->max_results = 0;
    options->orientation_hint_degrees = -1;
}

barcode_status_t barcode_engine_decode_gray(barcode_engine_t *engine, const uint8_t *gray_pixels,
                                            int32_t width, int32_t height, int32_t row_stride,
                                            barcode_result_list_t **out_results) {
    return barcode_engine_decode_gray_ex(engine, gray_pixels, width, height, row_stride, nullptr,
                                         out_results);
}

barcode_status_t barcode_engine_decode_gray_ex(barcode_engine_t *engine, const uint8_t *gray_pixels,
                                               int32_t width, int32_t height, int32_t row_stride,
                                               const barcode_decode_options_t *options,
                                               barcode_result_list_t **out_results) {
    if (!engine || !gray_pixels || !out_results || width <= 0 || height <= 0 ||
        row_stride < width) {
        return BARCODE_STATUS_INVALID_ARGUMENT;
    }
    DecodeConfig cfg;
    if (!parse_decode_options(options, cfg)) {
        return BARCODE_STATUS_INVALID_ARGUMENT;
    }
    const uint64_t total_pixels = static_cast<uint64_t>(width) * static_cast<uint64_t>(height);
    constexpr uint64_t kMaxPixels = 64ull * 1024ull * 1024ull;
    if (total_pixels > kMaxPixels) {
        return BARCODE_STATUS_INVALID_ARGUMENT;
    }
    if (static_cast<uint64_t>(row_stride) * static_cast<uint64_t>(height) >
        static_cast<uint64_t>(std::numeric_limits<size_t>::max())) {
        return BARCODE_STATUS_INVALID_ARGUMENT;
    }
    *out_results = nullptr;

    try {
        barcode::GrayImageView view{gray_pixels, width, height, row_stride};
        return decode_gray_view(engine, view, cfg, out_results);
    } catch (const std::bad_alloc &) {
        return BARCODE_STATUS_OUT_OF_MEMORY;
    } catch (...) {
        return BARCODE_STATUS_INTERNAL_ERROR;
    }
}

barcode_status_t barcode_engine_decode_image(barcode_engine_t *engine, const uint8_t *pixels,
                                             int32_t width, int32_t height, int32_t row_stride,
                                             barcode_pixel_format_t pixel_format,
                                             barcode_result_list_t **out_results) {
    return barcode_engine_decode_image_ex(engine, pixels, width, height, row_stride, pixel_format,
                                          nullptr, out_results);
}

barcode_status_t barcode_engine_decode_image_ex(barcode_engine_t *engine, const uint8_t *pixels,
                                                int32_t width, int32_t height, int32_t row_stride,
                                                barcode_pixel_format_t pixel_format,
                                                const barcode_decode_options_t *options,
                                                barcode_result_list_t **out_results) {
    if (!engine || !pixels || !out_results || width <= 0 || height <= 0 || row_stride <= 0) {
        return BARCODE_STATUS_INVALID_ARGUMENT;
    }
    DecodeConfig cfg;
    if (!parse_decode_options(options, cfg)) {
        return BARCODE_STATUS_INVALID_ARGUMENT;
    }
    if (static_cast<uint64_t>(row_stride) * static_cast<uint64_t>(height) >
        static_cast<uint64_t>(std::numeric_limits<size_t>::max())) {
        return BARCODE_STATUS_INVALID_ARGUMENT;
    }
    *out_results = nullptr;

    try {
        std::vector<uint8_t> gray_storage;
        barcode::GrayImageView view;
        if (!barcode::convert_to_gray(pixels, width, height, row_stride, pixel_format, gray_storage,
                                      view)) {
            return BARCODE_STATUS_INVALID_ARGUMENT;
        }

        return decode_gray_view(engine, view, cfg, out_results);
    } catch (const std::bad_alloc &) {
        return BARCODE_STATUS_OUT_OF_MEMORY;
    } catch (...) {
        return BARCODE_STATUS_INTERNAL_ERROR;
    }
}

size_t barcode_engine_get_result_count(const barcode_result_list_t *results) {
    return results ? results->items.size() : 0;
}

barcode_status_t barcode_engine_get_result(const barcode_result_list_t *results, size_t index,
                                           barcode_result_t *out_result) {
    if (!results || !out_result || index >= results->items.size()) {
        return BARCODE_STATUS_INVALID_ARGUMENT;
    }
    *out_result = results->items[index];
    return BARCODE_STATUS_OK;
}

void barcode_engine_free_results(barcode_result_list_t *results) { delete results; }

size_t barcode_engine_get_supported_formats(barcode_format_t *out_formats, size_t max_formats) {
    static constexpr barcode_format_t kSupported[] = {
        BARCODE_FORMAT_CODE_128,
        BARCODE_FORMAT_CODE_39,
        BARCODE_FORMAT_CODE_93,
        BARCODE_FORMAT_ITF,
        BARCODE_FORMAT_CODE_2_OF_5_STANDARD,
        BARCODE_FORMAT_CODE_2_OF_5_IATA,
        BARCODE_FORMAT_CODE_2_OF_5_DATA_LOGIC,
        BARCODE_FORMAT_CODABAR,
        BARCODE_FORMAT_EAN_13,
        BARCODE_FORMAT_EAN_8,
        BARCODE_FORMAT_UPC_A,
        BARCODE_FORMAT_UPC_E,
        BARCODE_FORMAT_MSI_PLESSEY,
        BARCODE_FORMAT_CODE_11,
        BARCODE_FORMAT_TELEPEN,
        BARCODE_FORMAT_PHARMACODE_ONE_TRACK,
        BARCODE_FORMAT_GS1_DATABAR_OMNIDIRECTIONAL,
        BARCODE_FORMAT_DX_FILM_EDGE,
        BARCODE_FORMAT_MATRIX_2_OF_5,
        BARCODE_FORMAT_FIM,
        BARCODE_FORMAT_CODE_32,
        BARCODE_FORMAT_PZN,
        BARCODE_FORMAT_GS1_DATABAR_LIMITED,
        BARCODE_FORMAT_UK_PLESSEY,
        BARCODE_FORMAT_CHANNEL_CODE,
        BARCODE_FORMAT_FLATTERMARKEN,
        BARCODE_FORMAT_BC412,
        BARCODE_FORMAT_POSTNET,
        BARCODE_FORMAT_USPS_PLANET,
        BARCODE_FORMAT_ROYAL_MAIL_RM4SCC,
        BARCODE_FORMAT_DUTCH_POST_KIX,
        BARCODE_FORMAT_AUSTRALIA_POST_STANDARD,
        BARCODE_FORMAT_USPS_INTELLIGENT_MAIL,
        BARCODE_FORMAT_JAPAN_POST,
        BARCODE_FORMAT_ROYAL_MAIL_MAILMARK,
        BARCODE_FORMAT_BRAZILIAN_CEPNET,
        BARCODE_FORMAT_KOREA_POST,
        BARCODE_FORMAT_GS1_DATABAR_EXPANDED,
        BARCODE_FORMAT_GS1_DATABAR_STACKED,
        BARCODE_FORMAT_PHARMACODE_TWO_TRACK,
        BARCODE_FORMAT_GS1_128,
        BARCODE_FORMAT_ITF_14,
        BARCODE_FORMAT_EAN_2,
        BARCODE_FORMAT_EAN_5,
        BARCODE_FORMAT_ITF_6,
        BARCODE_FORMAT_GS1_DATABAR_TRUNCATED,
        BARCODE_FORMAT_GS1_DATABAR_STACKED_OMNI,
        BARCODE_FORMAT_GS1_DATABAR_EXPANDED_STACKED,
        BARCODE_FORMAT_DEUTSCHE_POST_IDENTCODE,
        BARCODE_FORMAT_DEUTSCHE_POST_LEITCODE,
        BARCODE_FORMAT_CODE_2_OF_5_INDUSTRIAL,
        BARCODE_FORMAT_CODABLOCK_F,
        BARCODE_FORMAT_CODE_16K,
        BARCODE_FORMAT_CODE_49,
        BARCODE_FORMAT_PATCH_CODE,
        BARCODE_FORMAT_POSTBAR_C10,
        BARCODE_FORMAT_POSTBAR_D22,
        BARCODE_FORMAT_POSTBAR_G12,
        BARCODE_FORMAT_SINGAPORE_POST,
        BARCODE_FORMAT_AUSTRALIA_POST_REPLY_PAID,
        BARCODE_FORMAT_AUSTRALIA_POST_ROUTING,
        BARCODE_FORMAT_AUSTRALIA_POST_REDIRECTION,
        BARCODE_FORMAT_TRI_OPTIC,
        BARCODE_FORMAT_HIBC_CODE39,
        BARCODE_FORMAT_HIBC_CODE128,
        BARCODE_FORMAT_LOGMARS,
        BARCODE_FORMAT_VIN,
        BARCODE_FORMAT_CODE_39_EXTENDED,
        BARCODE_FORMAT_CODE_93_EXTENDED,
        BARCODE_FORMAT_SWISS_POST,
        BARCODE_FORMAT_CHINA_POST,
        BARCODE_FORMAT_TELEPEN_NUMERIC,
        BARCODE_FORMAT_PLESSEY,
        BARCODE_FORMAT_DAFT,
        BARCODE_FORMAT_DPD,
        BARCODE_FORMAT_ISBN_13,
        BARCODE_FORMAT_ISSN,
        BARCODE_FORMAT_JAN_13,
        BARCODE_FORMAT_NEC_2_OF_5,
        BARCODE_FORMAT_UPU_ID_TAG,
        BARCODE_FORMAT_POSICODE,
    };
    const size_t count = sizeof(kSupported) / sizeof(kSupported[0]);
    if (out_formats && max_formats > 0) {
        const size_t to_copy = std::min(count, max_formats);
        for (size_t i = 0; i < to_copy; ++i) {
            out_formats[i] = kSupported[i];
        }
    }
    return count;
}

} /* extern "C" */
