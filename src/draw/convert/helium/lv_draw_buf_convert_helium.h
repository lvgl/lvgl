/**
 * @file lv_draw_buf_convert_helium.h
 *
 */

#ifndef LV_DRAW_BUF_CONVERT_HELIUM_H
#define LV_DRAW_BUF_CONVERT_HELIUM_H

#ifdef __cplusplus
extern "C" {
#endif

#include "../../../lvgl_public.h"

#if LV_USE_DRAW_SW_ASM == LV_DRAW_SW_ASM_HELIUM

/*********************
 *      DEFINES
 *********************/

/**********************
 *      TYPEDEFS
 **********************/

#ifndef LV_DRAW_CONVERT_PREMULTIPLY_INDEXED
#define LV_DRAW_CONVERT_PREMULTIPLY_INDEXED(palette, size) \
    _lv_draw_buf_convert_premultiply_indexed_helium(palette, size)
#endif

#ifndef LV_DRAW_CONVERT_PREMULTIPLY_ARGB8888
#define LV_DRAW_CONVERT_PREMULTIPLY_ARGB8888(data, w, h, stride) \
    _lv_draw_buf_convert_premultiply_argb8888_helium(data, w, h, stride)
#endif

/**********************
 * GLOBAL PROTOTYPES
 **********************/

/**
 * Premultiply a palette with helium specific optimizations
 * @param palette   the ARGB8888 palette
 * @param size      number of colors in the palette
 * @return          LV_RESULT_OK
 */
lv_result_t _lv_draw_buf_convert_premultiply_indexed_helium(lv_color32_t * palette, uint32_t size);

/**
 * Premultiply ARGB8888 pixels with helium specific optimizations
 * @param data      the first pixel
 * @param w         width in pixels
 * @param h         height in pixels
 * @param stride    bytes from one row to the next
 * @return          LV_RESULT_OK
 */
lv_result_t _lv_draw_buf_convert_premultiply_argb8888_helium(uint8_t * data, uint32_t w, uint32_t h,
                                                             uint32_t stride);

#endif /*LV_USE_DRAW_SW_ASM == LV_DRAW_SW_ASM_HELIUM*/
#ifdef __cplusplus
} /* extern "C" */
#endif

#endif /* LV_DRAW_BUF_CONVERT_HELIUM_H */
