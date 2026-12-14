/**
 * @file lv_draw_sw_glass_private.h
 */

#ifndef LV_DRAW_SW_GLASS_PRIVATE_H
#define LV_DRAW_SW_GLASS_PRIVATE_H

#ifdef __cplusplus
extern "C" {
#endif

/*********************
 *      INCLUDES
 *********************/
#include "../lv_draw_private.h"

#if LV_USE_DRAW_SW_GLASS

/**********************
 *      TYPEDEFS
 **********************/

typedef struct {
    const lv_glass_dsc_t * glass;
    lv_area_t panel;       /**< Unclipped geometry in layer coordinates */
    lv_area_t area;        /**< Valid source and destination pixels */
    uint8_t * pixels;      /**< Top left of area in the drawing surface */
    uint32_t stride;
    lv_color_format_t cf;
    int32_t pixel_size;
    int32_t radius;
    int32_t step;          /**< Side of a sample tile in pixels */
    int32_t cols;
    int32_t rows;
    uint32_t * detail;     /**< Two RGB565 samples per word, only read by the curved rim */
    bool swapped;
} lv_draw_sw_glass_t;

/**********************
 * GLOBAL PROTOTYPES
 **********************/

void lv_draw_sw_glass(lv_layer_t * layer, const lv_area_t * clip_area, const lv_draw_blur_dsc_t * dsc,
                      const lv_area_t * coords);

void lv_draw_sw_glass_render(const lv_draw_sw_glass_t * ctx);

/**********************
 *   STATIC FUNCTIONS
 **********************/

/*Read bytes explicitly so that a padded or odd stride needs no alignment. */
static inline uint32_t lv_draw_sw_glass_unpack(uint32_t v)
{
    uint32_t r = (v >> 11) & 31;
    uint32_t g = (v >> 5) & 63;
    uint32_t b = v & 31;
    return ((r << 3 | r >> 2) << 16) | ((g << 2 | g >> 4) << 8) | (b << 3 | b >> 2);
}

static inline uint32_t lv_draw_sw_glass_read_565(const uint8_t * p, bool swapped)
{
    return lv_draw_sw_glass_unpack(p[swapped] | ((uint32_t)p[!swapped] << 8));
}

static inline uint32_t lv_draw_sw_glass_pack(uint32_t color)
{
    return ((color >> 8) & 0xf800) | ((color >> 5) & 0x07e0) | ((color >> 3) & 0x001f);
}

#endif /*LV_USE_DRAW_SW_GLASS*/

#ifdef __cplusplus
} /*extern "C"*/
#endif

#endif /*LV_DRAW_SW_GLASS_PRIVATE_H*/
