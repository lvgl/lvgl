/**
 * @file lv_vg_lite_decoder.c
 *
 */

/*********************
 *      INCLUDES
 *********************/

#include "lv_vg_lite_decoder.h"

#if LV_USE_DRAW_VG_LITE

#include "lv_vg_lite_utils.h"
#include "../../core/lv_global.h"
#include "../../image/lv_image_decoder_private.h"

/*********************
 *      DEFINES
 *********************/

#define DECODER_NAME    "VG_LITE"

#define SWAP_UINT16(x) ((((x) & 0x00FF) << 8) | (((x) & 0xFF00) >> 8))

/**********************
 *      TYPEDEFS
 **********************/

/* This structure represents the ARGB8565 format (3 bytes per pixel). */
typedef struct {
    lv_color16_t color;
    uint8_t alpha;
} color16_alpha_t;

/**********************
 *  STATIC PROTOTYPES
 **********************/

static lv_result_t decoder_info(lv_image_decoder_t * decoder, lv_image_decoder_dsc_t * src, lv_image_header_t * header);
static lv_result_t decoder_open(lv_image_decoder_t * decoder, lv_image_decoder_dsc_t * dsc,
                                const lv_draw_buf_interface_t * ifc);
static void decoder_close(lv_image_decoder_t * decoder, lv_image_decoder_dsc_t * dsc);
static void image_color32_pre_mul(lv_color32_t * img_data, uint32_t px_size);

/**********************
 *  STATIC VARIABLES
 **********************/

/**********************
 *      MACROS
 **********************/

/**********************
 *   GLOBAL FUNCTIONS
 **********************/

void lv_vg_lite_decoder_init(void)
{
    lv_image_decoder_t * decoder = lv_image_decoder_create();
    lv_image_decoder_set_info_cb(decoder, decoder_info);
    lv_image_decoder_set_open_cb(decoder, decoder_open);
    lv_image_decoder_set_close_cb(decoder, decoder_close);

    decoder->name = DECODER_NAME;
}

void lv_vg_lite_decoder_deinit(void)
{
    lv_image_decoder_t * dec = NULL;
    while((dec = lv_image_decoder_get_next(dec)) != NULL) {
        if(dec->info_cb == decoder_info) {
            lv_image_decoder_delete(dec);
            break;
        }
    }
}

/**********************
 *   STATIC FUNCTIONS
 **********************/

static void image_color32_pre_mul(lv_color32_t * img_data, uint32_t px_size)
{
    while(px_size--) {
        lv_color_premultiply(img_data);
        img_data++;
    }
}

static uint32_t get_image_stride(const lv_image_header_t * header)
{
    /* use stride in header */
    if(header->stride) {
        return header->stride;
    }

    /* compact format stride */
    uint32_t ori_stride = header->w * lv_color_format_get_bpp(header->cf);
    ori_stride = (ori_stride + 7) >> 3; /*Round up*/
    return ori_stride;
}

static void image_decode_to_index8_line(uint8_t * dest, const uint8_t * src, int32_t w_px,
                                        lv_color_format_t color_format)
{
    uint8_t px_size;
    uint16_t mask;

    int8_t shift = 0;
    switch(color_format) {
        case LV_COLOR_FORMAT_I1:
            px_size = 1;
            shift = 7;
            break;
        case LV_COLOR_FORMAT_I2:
            px_size = 2;
            shift = 6;
            break;
        case LV_COLOR_FORMAT_I4:
            px_size = 4;
            shift = 4;
            break;
        case LV_COLOR_FORMAT_I8:
            lv_memcpy(dest, src, w_px);
            return;
        default:
            LV_ASSERT_FORMAT_MSG(false, "Unsupported color format: %d", color_format);
            return;
    }

    mask = (1 << px_size) - 1; /*E.g. px_size = 2; mask = 0x03*/

    for(int32_t i = 0; i < w_px; i++) {
        uint8_t val_act = (*src >> shift) & mask;
        dest[i] = val_act;

        shift -= px_size;
        if(shift < 0) {
            shift = 8 - px_size;
            src++;
        }
    }
}

static lv_color_format_t get_converted_cf(lv_color_format_t cf)
{
    switch(cf) {
        /**
         * VG_LITE_INDEX1, 2, and 4 require endian flipping + bit flipping,
         * so for simplicity, convert them to I8.
         */
        case LV_COLOR_FORMAT_I1:
        case LV_COLOR_FORMAT_I2:
        case LV_COLOR_FORMAT_I4:
            return LV_COLOR_FORMAT_I8;

        case LV_COLOR_FORMAT_A1:
        case LV_COLOR_FORMAT_A2:
            return LV_COLOR_FORMAT_A8;

        /**
         * If the GPU does not support the 24-bit format, convert it to ARGB8888;
         * otherwise, use the normal bin_decoder processing flow.
         */
        case LV_COLOR_FORMAT_RGB888:
            return vg_lite_query_feature(gcFEATURE_BIT_VG_24BIT) ? LV_COLOR_FORMAT_UNKNOWN : LV_COLOR_FORMAT_XRGB8888;
        case LV_COLOR_FORMAT_ARGB8565:
            return vg_lite_query_feature(gcFEATURE_BIT_VG_24BIT) ? LV_COLOR_FORMAT_UNKNOWN : LV_COLOR_FORMAT_ARGB8888;

        case LV_COLOR_FORMAT_RGB565A8:
        case LV_COLOR_FORMAT_AL88:
            return LV_COLOR_FORMAT_ARGB8888;

        case LV_COLOR_FORMAT_RGB565_SWAPPED:
            return LV_COLOR_FORMAT_RGB565;

        default:
            break;
    }

    return LV_COLOR_FORMAT_UNKNOWN;
}

static void set_premultiplied_flag_if_needed(lv_draw_buf_t * dest_buf, bool premultiply)
{
    if(premultiply && lv_color_format_has_alpha(dest_buf->header.cf)) {
        lv_draw_buf_set_flag(dest_buf, LV_IMAGE_FLAGS_PREMULTIPLIED);
    }
}

static lv_result_t decoder_info(lv_image_decoder_t * decoder, lv_image_decoder_dsc_t * dsc, lv_image_header_t * header)
{
    lv_result_t res = lv_bin_decoder_info(decoder, dsc, header);
    if(res != LV_RESULT_OK) {
        return res;
    }

    lv_color_format_t cf = get_converted_cf(header->cf);
    if(cf == LV_COLOR_FORMAT_UNKNOWN) {
        return LV_RESULT_INVALID;
    }

    header->cf = cf;
    return LV_RESULT_OK;
}

static void clear_palette_tail(lv_draw_buf_mapping_t * dest_map, uint32_t written)
{
    uint32_t palette_size = LV_COLOR_INDEXED_PALETTE_SIZE(dest_map->cf);
    lv_memzero(dest_map->palette + written, (palette_size - written) * sizeof(lv_color32_t));
}

static lv_result_t decoder_open_variable_index(lv_draw_buf_mapping_t * dest_map, const lv_draw_buf_mapping_t * src_map,
                                               bool premultiply)
{
    LV_PROFILER_DECODER_BEGIN;
    /* Since dsc->header.cf is uniformly set to I8,
     * the original format is obtained from src for conversion.
     */

    /* index format only */
    uint32_t palette_size = LV_COLOR_INDEXED_PALETTE_SIZE(src_map->cf);
    LV_ASSERT(palette_size > 0);

    /* copy palette */
    lv_memcpy(dest_map->palette, src_map->palette, palette_size * sizeof(lv_color32_t));
    clear_palette_tail(dest_map, palette_size);

    if(premultiply) {
        /* pre-multiply palette */
        image_color32_pre_mul(dest_map->palette, palette_size);
    }

    /* copy index image */
    const uint8_t * src_row = src_map->data;
    uint8_t * dest_row = dest_map->data;
    const int32_t w = lv_area_get_width(&src_map->area);
    const int32_t h = lv_area_get_height(&src_map->area);
    for(int32_t y = 0; y < h; y++) {
        image_decode_to_index8_line(dest_row, src_row, w, src_map->cf);
        src_row += src_map->stride;
        dest_row += dest_map->stride;
    }

    LV_PROFILER_DECODER_END;
    return LV_RESULT_OK;
}

static void convert_rgb565_swapped_line(uint16_t * dest, const uint16_t * src, uint32_t px_cnt)
{
    while(px_cnt--) {
        *dest = SWAP_UINT16(*src);
        dest++;
        src++;
    }
}

static void convert_rgb888_line(lv_color32_t * dest, const lv_color_t * src, uint32_t px_cnt)
{
    while(px_cnt--) {
        dest->red = src->red;
        dest->green = src->green;
        dest->blue = src->blue;
        dest->alpha = 0xFF;
        src++;
        dest++;
    }
}

static void convert_argb8565_line(lv_color32_t * dest, const color16_alpha_t * src, uint32_t px_cnt, bool premultiply)
{
    while(px_cnt--) {
        dest->red = src->color.red * 0xFF / 0x1F;
        dest->green = src->color.green * 0xFF / 0x3F;
        dest->blue = src->color.blue * 0xFF / 0x1F;
        dest->alpha = src->alpha;

        if(premultiply) {
            lv_color_premultiply(dest);
        }

        src++;
        dest++;
    }
}

static void convert_al88_line(lv_color32_t * dest, const lv_color16a_t * src, uint32_t px_cnt, bool premultiply)
{
    while(px_cnt--) {
        dest->red = src->lumi;
        dest->green = src->lumi;
        dest->blue = src->lumi;
        dest->alpha = src->alpha;

        if(premultiply) {
            lv_color_premultiply(dest);
        }

        src++;
        dest++;
    }
}

static void convert_alpha_to_a8_line(uint8_t * dest, const uint8_t * src, int32_t w_px,
                                     lv_color_format_t color_format)
{
    uint8_t px_size;
    uint8_t max_val;

    int8_t shift = 0;
    switch(color_format) {
        case LV_COLOR_FORMAT_A1:
            px_size = 1;
            shift = 7;
            max_val = 1;
            break;
        case LV_COLOR_FORMAT_A2:
            px_size = 2;
            shift = 6;
            max_val = 3;
            break;
        case LV_COLOR_FORMAT_A4:
            px_size = 4;
            shift = 4;
            max_val = 15;
            break;
        case LV_COLOR_FORMAT_A8:
            lv_memcpy(dest, src, w_px);
            return;
        default:
            LV_ASSERT_FORMAT_MSG(false, "Unsupported color format: %d", color_format);
            return;
    }

    uint16_t mask = (1 << px_size) - 1;

    for(int32_t i = 0; i < w_px; i++) {
        uint8_t val_act = (*src >> shift) & mask;
        dest[i] = (val_act * 0xFF) / max_val;

        shift -= px_size;
        if(shift < 0) {
            shift = 8 - px_size;
            src++;
        }
    }
}

static lv_result_t decoder_open_variable_alpha(lv_draw_buf_mapping_t * dest_map, const lv_draw_buf_mapping_t * src_map)
{
    LV_PROFILER_DECODER_BEGIN;

    const uint8_t * src_row = src_map->data;
    uint8_t * dest_row = dest_map->data;
    const int32_t w = lv_area_get_width(&src_map->area);
    const int32_t h = lv_area_get_height(&src_map->area);

    for(int32_t y = 0; y < h; y++) {
        convert_alpha_to_a8_line(dest_row, src_row, w, src_map->cf);
        src_row += src_map->stride;
        dest_row += dest_map->stride;
    }

    LV_PROFILER_DECODER_END;
    return LV_RESULT_OK;
}

static lv_result_t decoder_open_variable_rgb(lv_draw_buf_mapping_t * dest_map,
                                             const lv_draw_buf_mapping_t * src_map, bool premultiply)
{
    LV_PROFILER_DECODER_BEGIN;

    const int32_t w = lv_area_get_width(&src_map->area);
    const int32_t h = lv_area_get_height(&src_map->area);

    switch(src_map->cf) {
        case LV_COLOR_FORMAT_RGB565_SWAPPED: {
                for(int32_t y = 0; y < h; y++) {
                    const uint16_t * src = lv_draw_buf_mapping_goto_xy(src_map, 0, y);
                    uint16_t * dest = lv_draw_buf_mapping_goto_xy(dest_map, 0, y);
                    convert_rgb565_swapped_line(dest, src, w);
                }
            }
            break;

        case LV_COLOR_FORMAT_RGB888: {
                for(int32_t y = 0; y < h; y++) {
                    const lv_color_t * src = lv_draw_buf_mapping_goto_xy(src_map, 0, y);
                    lv_color32_t * dest = lv_draw_buf_mapping_goto_xy(dest_map, 0, y);
                    convert_rgb888_line(dest, src, w);
                }
            }
            break;

        case LV_COLOR_FORMAT_ARGB8565: {
                for(int32_t y = 0; y < h; y++) {
                    const color16_alpha_t * src = lv_draw_buf_mapping_goto_xy(src_map, 0, y);
                    lv_color32_t * dest = lv_draw_buf_mapping_goto_xy(dest_map, 0, y);
                    convert_argb8565_line(dest, src, w, premultiply);
                }
            }
            break;

        case LV_COLOR_FORMAT_RGB565A8: {
                const uint8_t * alpha_row = src_map->alpha;

                for(int32_t y = 0; y < h; y++) {
                    const lv_color16_t * src = lv_draw_buf_mapping_goto_xy(src_map, 0, y);
                    lv_color32_t * dest = lv_draw_buf_mapping_goto_xy(dest_map, 0, y);
                    const uint8_t * alpha_p = alpha_row;
                    for(int32_t x = 0; x < w; x++) {
                        dest->red = src->red * 0xFF / 0x1F;
                        dest->green = src->green * 0xFF / 0x3F;
                        dest->blue = src->blue * 0xFF / 0x1F;
                        dest->alpha = *alpha_p;

                        if(premultiply) {
                            lv_color_premultiply(dest);
                        }

                        src++;
                        dest++;
                        alpha_p++;
                    }

                    alpha_row += src_map->stride / 2;
                }
            }
            break;

        case LV_COLOR_FORMAT_AL88: {
                for(int32_t y = 0; y < h; y++) {
                    const lv_color16a_t * src = lv_draw_buf_mapping_goto_xy(src_map, 0, y);
                    lv_color32_t * dest = lv_draw_buf_mapping_goto_xy(dest_map, 0, y);
                    convert_al88_line(dest, src, w, premultiply);
                }
            }
            break;

        default:
            return LV_RESULT_INVALID;
    }

    LV_PROFILER_DECODER_END;
    return LV_RESULT_OK;
}

static bool file_read_line(lv_fs_file_t * file, void * buf, uint32_t size)
{
    uint32_t br = 0;
    lv_fs_res_t res = lv_fs_read(file, buf, size, &br);
    if(res != LV_FS_RES_OK || br != size) {
        LV_LOG_ERROR("read size: %" LV_PRIu32 " failed, br: %" LV_PRIu32 " res: %d",
                     size, br, res);
        return false;
    }

    return true;
}

static lv_result_t decoder_open_file_index(lv_draw_buf_mapping_t * dest_map,
                                           lv_fs_file_t * file,
                                           const lv_image_header_t * src_header,
                                           bool premultiply)
{
    LV_PROFILER_DECODER_BEGIN;
    uint32_t width = src_header->w;
    uint32_t height = src_header->h;
    uint8_t * src_temp = NULL;

    /* index format only */
    uint32_t palette_size = LV_COLOR_INDEXED_PALETTE_SIZE(src_header->cf);
    LV_ASSERT(palette_size > 0);

    /* read palette */
    if(!file_read_line(file, dest_map->palette, palette_size * sizeof(lv_color32_t))) {
        LV_LOG_ERROR("read palette failed");
        LV_PROFILER_DECODER_END;
        return LV_RESULT_INVALID;
    }
    clear_palette_tail(dest_map, palette_size);

    if(premultiply) {
        /* pre-multiply palette */
        image_color32_pre_mul(dest_map->palette, palette_size);
    }

    src_temp = lv_malloc(src_header->stride);
    if(!src_temp) {
        LV_LOG_ERROR("malloc src_stride: %" LV_PRIu32 " failed", (uint32_t)src_header->stride);
        LV_PROFILER_DECODER_END;
        return LV_RESULT_INVALID;
    }

    uint8_t * dest = dest_map->data;

    for(uint32_t y = 0; y < height; y++) {
        if(!file_read_line(file, src_temp, src_header->stride)) {
            lv_free(src_temp);
            LV_PROFILER_DECODER_END;
            return LV_RESULT_INVALID;
        }

        /* convert to index8 */
        image_decode_to_index8_line(dest, src_temp, width, src_header->cf);
        dest += dest_map->stride;
    }

    lv_free(src_temp);
    LV_PROFILER_DECODER_END;
    return LV_RESULT_OK;
}

static lv_result_t decoder_open_file_alpha(lv_draw_buf_mapping_t * dest_map,
                                           lv_fs_file_t * file,
                                           const lv_image_header_t * src_header)
{
    LV_PROFILER_DECODER_BEGIN;
    uint32_t width = src_header->w;
    uint32_t height = src_header->h;

    uint8_t * src_temp = lv_malloc(src_header->stride);
    if(!src_temp) {
        LV_LOG_ERROR("malloc src_stride: %" LV_PRIu32 " failed", (uint32_t)src_header->stride);
        LV_PROFILER_DECODER_END;
        return LV_RESULT_INVALID;
    }

    uint8_t * dest = dest_map->data;

    for(uint32_t y = 0; y < height; y++) {
        if(!file_read_line(file, src_temp, src_header->stride)) {
            lv_free(src_temp);
            LV_PROFILER_DECODER_END;
            return LV_RESULT_INVALID;
        }

        convert_alpha_to_a8_line(dest, src_temp, width, src_header->cf);
        dest += dest_map->stride;
    }

    lv_free(src_temp);
    LV_PROFILER_DECODER_END;
    return LV_RESULT_OK;
}

static lv_result_t decoder_open_file_rgb(lv_draw_buf_mapping_t * dest_map,
                                         lv_fs_file_t * file,
                                         const lv_image_header_t * src_header,
                                         bool premultiply)
{
    LV_PROFILER_DECODER_BEGIN;
    uint32_t width = src_header->w;
    uint32_t height = src_header->h;

    void * src_temp = lv_malloc(src_header->stride);
    if(!src_temp) {
        LV_LOG_ERROR("malloc src_stride: %" LV_PRIu32 " failed", (uint32_t)src_header->stride);
        LV_PROFILER_DECODER_END;
        return LV_RESULT_INVALID;
    }

    lv_result_t res = LV_RESULT_INVALID;

    switch(src_header->cf) {
        case LV_COLOR_FORMAT_RGB565_SWAPPED: {
                for(uint32_t y = 0; y < height; y++) {
                    if(!file_read_line(file, src_temp, src_header->stride)) {
                        goto failed;
                    }

                    uint16_t * dest = lv_draw_buf_mapping_goto_xy(dest_map, 0, (int32_t)y);
                    convert_rgb565_swapped_line(dest, src_temp, width);
                }

                res = LV_RESULT_OK;
            }
            break;

        case LV_COLOR_FORMAT_RGB888: {
                for(uint32_t y = 0; y < height; y++) {
                    if(!file_read_line(file, src_temp, src_header->stride)) {
                        goto failed;
                    }

                    lv_color32_t * dest = lv_draw_buf_mapping_goto_xy(dest_map, 0, (int32_t)y);
                    convert_rgb888_line(dest, src_temp, width);
                }

                res = LV_RESULT_OK;
            }
            break;

        case LV_COLOR_FORMAT_ARGB8565: {
                for(uint32_t y = 0; y < height; y++) {
                    if(!file_read_line(file, src_temp, src_header->stride)) {
                        goto failed;
                    }

                    lv_color32_t * dest = lv_draw_buf_mapping_goto_xy(dest_map, 0, (int32_t)y);
                    convert_argb8565_line(dest, src_temp, width, premultiply);
                }

                res = LV_RESULT_OK;
            }
            break;

        case LV_COLOR_FORMAT_RGB565A8: {
                /* First pass: read RGB565 and convert to ARGB8888, skip alpha */
                for(uint32_t y = 0; y < height; y++) {
                    if(!file_read_line(file, src_temp, src_header->stride)) {
                        goto failed;
                    }

                    const lv_color16_t * src = src_temp;
                    lv_color32_t * dest = lv_draw_buf_mapping_goto_xy(dest_map, 0, (int32_t)y);
                    for(uint32_t x = 0; x < width; x++) {
                        dest->red = src->red * 0xFF / 0x1F;
                        dest->green = src->green * 0xFF / 0x3F;
                        dest->blue = src->blue * 0xFF / 0x1F;
                        src++;
                        dest++;
                    }
                }

                /* Second pass: read A8 and update alpha, handle premultiply if needed */
                uint32_t alpha_stride = src_header->stride / 2;
                for(uint32_t y = 0; y < height; y++) {
                    if(!file_read_line(file, src_temp, alpha_stride)) {
                        goto failed;
                    }

                    lv_color32_t * dest = lv_draw_buf_mapping_goto_xy(dest_map, 0, (int32_t)y);
                    const uint8_t * src = src_temp;
                    for(uint32_t x = 0; x < width; x++) {
                        dest->alpha = *src;

                        if(premultiply) {
                            lv_color_premultiply(dest);
                        }

                        src++;
                        dest++;
                    }
                }

                res = LV_RESULT_OK;
            }
            break;

        case LV_COLOR_FORMAT_AL88: {
                for(uint32_t y = 0; y < height; y++) {
                    if(!file_read_line(file, src_temp, src_header->stride)) {
                        goto failed;
                    }

                    lv_color32_t * dest = lv_draw_buf_mapping_goto_xy(dest_map, 0, (int32_t)y);
                    convert_al88_line(dest, src_temp, width, premultiply);
                }

                res = LV_RESULT_OK;
            }
            break;

        default:
            break;
    }

failed:
    lv_free(src_temp);
    LV_PROFILER_DECODER_END;
    return res;
}

static lv_draw_buf_t * create_dest_buf(const lv_draw_buf_interface_t * ifc, uint32_t width, uint32_t height,
                                       lv_color_format_t src_cf)
{
    lv_color_format_t dest_cf = get_converted_cf(src_cf);
    if(dest_cf == LV_COLOR_FORMAT_UNKNOWN) {
        LV_LOG_WARN("NOT Supported src_cf: %d", src_cf);
        return NULL;
    }

    lv_draw_buf_t * dest_buf = lv_draw_buf_create_image(ifc, width, height, dest_cf);
    if(!dest_buf) {
        return NULL;
    }

    lv_draw_buf_clear(dest_buf, NULL);
    return dest_buf;
}

static lv_result_t decoder_open_mapped(lv_color_format_t src_cf, lv_draw_buf_mapping_t * dest_map,
                                       const lv_draw_buf_mapping_t * src_map, bool premultiply)
{
    switch(src_cf) {
        case LV_COLOR_FORMAT_I1:
        case LV_COLOR_FORMAT_I2:
        case LV_COLOR_FORMAT_I4:
        case LV_COLOR_FORMAT_I8:
            return decoder_open_variable_index(dest_map, src_map, premultiply);

        case LV_COLOR_FORMAT_A1:
        case LV_COLOR_FORMAT_A2:
            return decoder_open_variable_alpha(dest_map, src_map);

        case LV_COLOR_FORMAT_RGB565_SWAPPED:
        case LV_COLOR_FORMAT_RGB888:
        case LV_COLOR_FORMAT_ARGB8565:
        case LV_COLOR_FORMAT_RGB565A8:
        case LV_COLOR_FORMAT_AL88:
            return decoder_open_variable_rgb(dest_map, src_map, premultiply);

        default:
            LV_LOG_WARN("NOT Supported color format: %d", src_cf);
            return LV_RESULT_INVALID;
    }
}

/**
 * Decompress an RLE/LZ4 image with the bin decoder, then convert the raw data like an uncompressed one.
 * @param dsc   pointer to the decoder descriptor
 * @return      LV_RESULT_OK: no error; LV_RESULT_INVALID: can't open the image
 */
static lv_result_t decoder_open_compressed(lv_image_decoder_dsc_t * dsc,
                                           const lv_draw_buf_interface_t * ifc)
{
    lv_image_header_t src_header;

    if(dsc->src_type == LV_IMAGE_SRC_DRAW_BUF) {
        src_header = *lv_draw_buf_get_header(dsc->src);
    }
    else if(dsc->src_type == LV_IMAGE_SRC_VARIABLE) {
        src_header = ((const lv_image_dsc_t *)dsc->src)->header;
    }
    else if(dsc->src_type == LV_IMAGE_SRC_FILE) {
        lv_fs_file_t file;
        lv_fs_res_t fs_res = lv_fs_open(&file, dsc->src, LV_FS_MODE_RD);
        if(fs_res != LV_FS_RES_OK) {
            LV_LOG_ERROR("open %s failed, res: %d", (const char *)dsc->src, fs_res);
            return LV_RESULT_INVALID;
        }

        uint32_t header_br = 0;
        fs_res = lv_fs_read(&file, &src_header, sizeof(src_header), &header_br);
        lv_fs_close(&file);
        if(fs_res != LV_FS_RES_OK || header_br != sizeof(src_header)) {
            LV_LOG_ERROR("read %s lv_image_header_t failed, res: %d, br: %" LV_PRIu32, (const char *)dsc->src, fs_res,
                         header_br);
            return LV_RESULT_INVALID;
        }
    }
    else {
        return LV_RESULT_INVALID;
    }

    /*The bin decoder sizes the output from stride, so it must be the compressed image's own*/
    src_header.stride = get_image_stride(&src_header);

    lv_draw_buf_t * raw = lv_bin_decoder_decompress(dsc->src, dsc->src_type, &src_header);
    if(raw == NULL) {
        return LV_RESULT_INVALID;
    }

    const bool src_premultiplied = src_header.flags & LV_IMAGE_FLAGS_PREMULTIPLIED;
    const bool premultiply = src_premultiplied ? false : dsc->args.premultiply;

    lv_draw_buf_t * dest_buf = create_dest_buf(ifc, dsc->header.w, dsc->header.h, src_header.cf);
    if(dest_buf == NULL) {
        lv_draw_buf_destroy(raw);
        return LV_RESULT_INVALID;
    }

    lv_draw_buf_mapping_t src_map;
    lv_draw_buf_mapping_t dest_map;
    if(lv_draw_buf_map(raw, NULL, LV_DRAW_BUF_ACCESS_READ, &src_map) != LV_RESULT_OK) {
        lv_draw_buf_destroy(dest_buf);
        lv_draw_buf_destroy(raw);
        return LV_RESULT_INVALID;
    }

    if(lv_draw_buf_map(dest_buf, NULL, LV_DRAW_BUF_ACCESS_WRITE, &dest_map) != LV_RESULT_OK) {
        lv_draw_buf_unmap(&src_map);
        lv_draw_buf_destroy(dest_buf);
        lv_draw_buf_destroy(raw);
        return LV_RESULT_INVALID;
    }

    lv_result_t res = decoder_open_mapped(raw->header.cf, &dest_map, &src_map, premultiply);

    lv_draw_buf_unmap(&dest_map);
    lv_draw_buf_unmap(&src_map);
    lv_draw_buf_destroy(raw);

    if(res != LV_RESULT_OK) {
        lv_draw_buf_destroy(dest_buf);
        dsc->decoded = NULL;
        return res;
    }

    set_premultiplied_flag_if_needed(dest_buf, src_premultiplied || dsc->args.premultiply);
    dsc->decoded = dest_buf;
    return LV_RESULT_OK;
}

/**
 * Decode an image using the vg_lite gpu.
 * @param decoder pointer to the decoder
 * @param dsc     pointer to the decoder descriptor
 * @param ifc     the interface to create the decoded image with
 * @return LV_RESULT_OK: no error; LV_RESULT_INVALID: can't open the image
 */
static lv_result_t decoder_open(lv_image_decoder_t * decoder, lv_image_decoder_dsc_t * dsc,
                                const lv_draw_buf_interface_t * ifc)
{
    lv_result_t res = LV_RESULT_INVALID;

    if(dsc->header.flags & LV_IMAGE_FLAGS_COMPRESSED) {
        res = decoder_open_compressed(dsc, ifc);
        if(res != LV_RESULT_OK) {
            return res;
        }
    }
    else {
        switch(dsc->src_type) {
            case LV_IMAGE_SRC_DRAW_BUF:
            case LV_IMAGE_SRC_VARIABLE: {
                    /*The CPU reads the image to convert it: a draw buffer is mapped, an image descriptor is wrapped
                     *as CPU memory where it is*/
                    const lv_image_dsc_t * image = dsc->src;
                    lv_draw_buf_t * src_buf;
                    lv_draw_buf_t * imported_buf = NULL;
                    if(dsc->src_type == LV_IMAGE_SRC_DRAW_BUF) {
                        src_buf = (lv_draw_buf_t *)dsc->src;
                    }
                    else {
                        imported_buf = lv_draw_buf_import(lv_draw_buf_get_cpu_interface(), (void *)image->data,
                                                          image->data_size, image->header.w, image->header.h,
                                                          image->header.cf, get_image_stride(&image->header),
                                                          LV_DRAW_BUF_IMPORT_FLAG_READ_ONLY);
                        if(!imported_buf) {
                            return LV_RESULT_INVALID;
                        }
                        src_buf = imported_buf;
                    }

                    const bool src_premultiplied = image->header.flags & LV_IMAGE_FLAGS_PREMULTIPLIED;
                    const bool premultiply = src_premultiplied ? false : dsc->args.premultiply;

                    lv_draw_buf_t * dest_buf = create_dest_buf(ifc,
                                                               dsc->header.w,
                                                               dsc->header.h,
                                                               src_buf->header.cf);
                    if(!dest_buf) {
                        lv_draw_buf_destroy(imported_buf);
                        return LV_RESULT_INVALID;
                    }

                    lv_draw_buf_mapping_t src_map;
                    lv_draw_buf_mapping_t dest_map;
                    if(lv_draw_buf_map(src_buf, NULL, LV_DRAW_BUF_ACCESS_READ, &src_map) != LV_RESULT_OK) {
                        lv_draw_buf_destroy(dest_buf);
                        lv_draw_buf_destroy(imported_buf);
                        return LV_RESULT_INVALID;
                    }
                    if(lv_draw_buf_map(dest_buf, NULL, LV_DRAW_BUF_ACCESS_WRITE, &dest_map) != LV_RESULT_OK) {
                        lv_draw_buf_unmap(&src_map);
                        lv_draw_buf_destroy(dest_buf);
                        lv_draw_buf_destroy(imported_buf);
                        return LV_RESULT_INVALID;
                    }

                    res = decoder_open_mapped(src_buf->header.cf, &dest_map, &src_map, premultiply);

                    lv_draw_buf_unmap(&dest_map);
                    lv_draw_buf_unmap(&src_map);
                    lv_draw_buf_destroy(imported_buf);

                    if(res == LV_RESULT_OK) {
                        set_premultiplied_flag_if_needed(dest_buf, src_premultiplied || dsc->args.premultiply);
                        dsc->decoded = dest_buf;
                    }
                    else {
                        lv_draw_buf_destroy(dest_buf);
                        dsc->decoded = NULL;
                        return res;
                    }
                }

                break;
            case LV_IMAGE_SRC_FILE: {
                    lv_fs_file_t file;
                    lv_fs_res_t fs_res = lv_fs_open(&file, dsc->src, LV_FS_MODE_RD);
                    if(fs_res != LV_FS_RES_OK) {
                        LV_LOG_ERROR("open %s failed, res: %d", (const char *)dsc->src, fs_res);
                        return LV_RESULT_INVALID;
                    }

                    /* get real src header */
                    lv_image_header_t src_header;
                    uint32_t header_br = 0;
                    fs_res = lv_fs_read(&file, &src_header, sizeof(src_header), &header_br);
                    if(fs_res != LV_FS_RES_OK || header_br != sizeof(src_header)) {
                        LV_LOG_ERROR("read %s lv_image_header_t failed, res: %d, br: %" LV_PRIu32, (const char *)dsc->src, fs_res, header_br);
                        lv_fs_close(&file);
                        return LV_RESULT_INVALID;
                    }

                    if(src_header.magic != LV_IMAGE_HEADER_MAGIC) {
                        LV_LOG_WARN("Legacy bin image detected: %s", (const char *)dsc->src);
                        src_header.cf = src_header.magic;
                        src_header.magic = LV_IMAGE_HEADER_MAGIC;
                        src_header.flags &= ~LV_IMAGE_FLAGS_PREMULTIPLIED;
                    }

                    const bool src_premultiplied = src_header.flags & LV_IMAGE_FLAGS_PREMULTIPLIED;
                    const bool premultiply = src_premultiplied ? false : dsc->args.premultiply;

                    src_header.stride = get_image_stride(&src_header);

                    lv_draw_buf_t * dest_buf = create_dest_buf(ifc, dsc->header.w, dsc->header.h, src_header.cf);
                    if(!dest_buf) {
                        lv_fs_close(&file);
                        return LV_RESULT_INVALID;
                    }

                    lv_draw_buf_mapping_t dest_map;
                    if(lv_draw_buf_map(dest_buf, NULL, LV_DRAW_BUF_ACCESS_WRITE, &dest_map) != LV_RESULT_OK) {
                        lv_draw_buf_destroy(dest_buf);
                        lv_fs_close(&file);
                        return LV_RESULT_INVALID;
                    }

                    switch(src_header.cf) {
                        case LV_COLOR_FORMAT_I1:
                        case LV_COLOR_FORMAT_I2:
                        case LV_COLOR_FORMAT_I4:
                        case LV_COLOR_FORMAT_I8:
                            res = decoder_open_file_index(&dest_map, &file, &src_header, premultiply);
                            break;

                        case LV_COLOR_FORMAT_A1:
                        case LV_COLOR_FORMAT_A2:
                            res = decoder_open_file_alpha(&dest_map, &file, &src_header);
                            break;

                        case LV_COLOR_FORMAT_RGB565_SWAPPED:
                        case LV_COLOR_FORMAT_RGB888:
                        case LV_COLOR_FORMAT_ARGB8565:
                        case LV_COLOR_FORMAT_RGB565A8:
                        case LV_COLOR_FORMAT_AL88:
                            res = decoder_open_file_rgb(&dest_map, &file, &src_header, premultiply);
                            break;

                        default:
                            LV_LOG_WARN("NOT Supported color format: %d, src: %s", src_header.cf, (const char *)dsc->src);
                            res = LV_RESULT_INVALID;
                            break;
                    }

                    lv_draw_buf_unmap(&dest_map);

                    if(res == LV_RESULT_OK) {
                        set_premultiplied_flag_if_needed(dest_buf, src_premultiplied || dsc->args.premultiply);
                        dsc->decoded = dest_buf;
                    }
                    else {
                        LV_LOG_WARN("read %s failed", (const char *)dsc->src);
                        lv_draw_buf_destroy(dest_buf);
                        dsc->decoded = NULL;
                    }

                    lv_fs_close(&file);
                }
                break;
            default:
                break;
        }
    }

    if(dsc->args.no_cache) return res;

    /*If the image cache is disabled, just return the decoded image*/
    if(!lv_image_cache_is_enabled()) return res;

    /*Add the decoded image to the cache*/
    if(res == LV_RESULT_OK) {
        lv_image_cache_data_t search_key;
        search_key.src_type = dsc->src_type;
        search_key.src = dsc->src;
        search_key.slot.size = lv_draw_buf_calculate_size(dsc->decoded->header.h,
                                                          dsc->decoded->header.cf, dsc->decoded->header.stride);

        lv_cache_entry_t * entry = lv_image_decoder_add_to_cache(decoder, &search_key, ifc, dsc->decoded, NULL);

        if(entry == NULL) {
            lv_draw_buf_destroy((lv_draw_buf_t *)dsc->decoded);
            dsc->decoded = NULL;
            return LV_RESULT_INVALID;
        }
        dsc->cache_entry = entry;
    }

    return res;
}

static void decoder_close(lv_image_decoder_t * decoder, lv_image_decoder_dsc_t * dsc)
{
    LV_UNUSED(decoder); /*Unused*/

    if(dsc->args.no_cache || !lv_image_cache_is_enabled()) lv_draw_buf_destroy((lv_draw_buf_t *)dsc->decoded);
}

#endif /*LV_USE_DRAW_VG_LITE*/
