/**
 * @file lv_draw_buf_convert.c
 *
 */

/*********************
 *      INCLUDES
 *********************/

#include "../../lvgl_public.h"
#include "lv_draw_buf_convert.h"
#include "../lv_draw_buf_private.h"

#if LV_USE_DRAW_SW_ASM == LV_DRAW_SW_ASM_NEON
    #include "neon/lv_draw_buf_convert_neon.h"
#elif LV_USE_DRAW_SW_ASM == LV_DRAW_SW_ASM_HELIUM
    #include "helium/lv_draw_buf_convert_helium.h"
#endif

/*********************
 *      DEFINES
 *********************/

/**********************
 *  STATIC PROTOTYPES
 **********************/
static void convert_rgb565_to_rgb888(const lv_draw_buf_mapping_t * dest_map, const lv_draw_buf_mapping_t * src_map);

/**********************
 *   STATIC FUNCTIONS
 **********************/

static void convert_rgb565_to_rgb888(const lv_draw_buf_mapping_t * dest_map, const lv_draw_buf_mapping_t * src_map)
{
    const uint32_t w = lv_area_get_width(&src_map->area);
    const uint32_t h = lv_area_get_height(&src_map->area);

    for(uint32_t y = 0; y < h; y++) {
        const uint8_t * src_px = src_map->data + (size_t)y * src_map->stride;
        uint8_t * dest_px = dest_map->data + (size_t)y * dest_map->stride;

        for(uint32_t x = 0; x < w; x++) {
            /*Read through a copy, the row is not guaranteed to be aligned for 16 bit reads*/
            lv_color16_t c;
            lv_memcpy(&c, src_px, sizeof(c));
            src_px += sizeof(c);

            /*Replicate the top bits into the low bits so that the full range maps to 0..255*/
            dest_px[0] = (uint8_t)((c.blue << 3) | (c.blue >> 2));
            dest_px[1] = (uint8_t)((c.green << 2) | (c.green >> 4));
            dest_px[2] = (uint8_t)((c.red << 3) | (c.red >> 2));
            dest_px += 3;
        }
    }
}

/**********************
 *      MACROS
 **********************/

#ifndef LV_DRAW_CONVERT_PREMULTIPLY_INDEXED
    #define LV_DRAW_CONVERT_PREMULTIPLY_INDEXED(...)                         LV_RESULT_INVALID
#endif

#ifndef LV_DRAW_CONVERT_PREMULTIPLY_ARGB8888
    #define LV_DRAW_CONVERT_PREMULTIPLY_ARGB8888(...)                         LV_RESULT_INVALID
#endif

#ifndef LV_DRAW_CONVERT_PREMULTIPLY_RGB565A8
    #define LV_DRAW_CONVERT_PREMULTIPLY_RGB565A8(...)                         LV_RESULT_INVALID
#endif

#ifndef LV_DRAW_CONVERT_PREMULTIPLY_ARGB8565
    #define LV_DRAW_CONVERT_PREMULTIPLY_ARGB8565(...)                         LV_RESULT_INVALID
#endif

/**********************
 *   GLOBAL FUNCTIONS
 **********************/

lv_result_t lv_draw_buf_convert_premultiply(const lv_draw_buf_mapping_t * mapping)
{
    LV_PROFILER_DRAW_BEGIN;
    LV_ASSERT_NULL(mapping);

    /*Premultiply color with alpha, do case by case by judging color format*/
    lv_color_format_t cf = mapping->buf->header.cf;
    uint32_t w = lv_area_get_width(&mapping->area);
    uint32_t h = lv_area_get_height(&mapping->area);
    uint32_t stride = mapping->stride;
    uint8_t * data = mapping->data;
    if(LV_COLOR_FORMAT_IS_INDEXED(cf)) {
        uint32_t size = LV_COLOR_INDEXED_PALETTE_SIZE(cf);
        lv_color32_t * palette = mapping->palette;
        if(LV_RESULT_INVALID == LV_DRAW_CONVERT_PREMULTIPLY_INDEXED(palette, size)) {
            for(uint32_t i = 0; i < size; i++) {
                lv_color_premultiply(&palette[i]);
            }
        }
    }
    else if(cf == LV_COLOR_FORMAT_ARGB8888) {
        if(LV_RESULT_INVALID == LV_DRAW_CONVERT_PREMULTIPLY_ARGB8888(data, w, h, stride)) {
            uint8_t * line = data;
            for(uint32_t y = 0; y < h; y++) {
                lv_color32_t * pixel = (lv_color32_t *)line;
                for(uint32_t x = 0; x < w; x++) {
                    lv_color_premultiply(pixel);
                    pixel++;
                }
                line += stride;
            }
        }
    }
    else if(cf == LV_COLOR_FORMAT_RGB565A8) {
        if(LV_RESULT_INVALID == LV_DRAW_CONVERT_PREMULTIPLY_RGB565A8(data, w, h, stride)) {
            uint32_t alpha_stride = stride / 2;
            uint8_t * line = data;
            lv_opa_t * alpha = (lv_opa_t *)mapping->alpha;
            for(uint32_t y = 0; y < h; y++) {
                lv_color16_t * pixel = (lv_color16_t *)line;
                for(uint32_t x = 0; x < w; x++) {
                    lv_color16_premultiply(pixel, alpha[x]);
                    pixel++;
                }
                line += stride;
                alpha += alpha_stride;
            }
        }
    }
    else if(cf == LV_COLOR_FORMAT_ARGB8565) {
        if(LV_RESULT_INVALID == LV_DRAW_CONVERT_PREMULTIPLY_ARGB8565(data, w, h, stride)) {
            uint8_t * line = data;
            for(uint32_t y = 0; y < h; y++) {
                uint8_t * pixel = line;
                for(uint32_t x = 0; x < w; x++) {
                    /*Pixels are 3 bytes, so copy the color to an aligned variable*/
                    lv_color16_t c;
                    uint8_t * c_bytes = (uint8_t *)&c;
                    c_bytes[0] = pixel[0];
                    c_bytes[1] = pixel[1];
                    lv_color16_premultiply(&c, pixel[2]);
                    pixel[0] = c_bytes[0];
                    pixel[1] = c_bytes[1];
                    pixel += 3;
                }
                line += stride;
            }
        }
    }
    else {
        LV_LOG_WARN("color format: %d not supported for premultiply", cf);
        LV_PROFILER_DRAW_END;
        return LV_RESULT_INVALID;
    }

    LV_PROFILER_DRAW_END;
    return LV_RESULT_OK;
}

lv_result_t lv_draw_buf_convert_format(lv_draw_buf_t * dest, const lv_draw_buf_t * src)
{
    LV_CHECK_ARG(dest != NULL, return LV_RESULT_INVALID);
    LV_CHECK_ARG(src != NULL, return LV_RESULT_INVALID);
    LV_CHECK_ARG(dest->header.w == src->header.w && dest->header.h == src->header.h, return LV_RESULT_INVALID);

    if(src->header.cf != LV_COLOR_FORMAT_RGB565 || dest->header.cf != LV_COLOR_FORMAT_RGB888) {
        LV_LOG_WARN("converting color format %d to %d is not supported", src->header.cf, dest->header.cf);
        return LV_RESULT_INVALID;
    }

    LV_PROFILER_DRAW_BEGIN;

    lv_draw_buf_mapping_t src_map;
    lv_draw_buf_mapping_t dest_map;
    if(lv_draw_buf_map((lv_draw_buf_t *)src, NULL, LV_DRAW_BUF_ACCESS_READ, &src_map) != LV_RESULT_OK) {
        LV_PROFILER_DRAW_END;
        return LV_RESULT_INVALID;
    }

    if(lv_draw_buf_map(dest, NULL, LV_DRAW_BUF_ACCESS_WRITE, &dest_map) != LV_RESULT_OK) {
        lv_draw_buf_unmap(&src_map);
        LV_PROFILER_DRAW_END;
        return LV_RESULT_INVALID;
    }

    convert_rgb565_to_rgb888(&dest_map, &src_map);

    lv_draw_buf_unmap(&dest_map);
    lv_draw_buf_unmap(&src_map);

    LV_PROFILER_DRAW_END;
    return LV_RESULT_OK;
}
