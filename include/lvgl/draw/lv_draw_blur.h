/**
 * @file lv_draw_blur.h
 *
 */

#ifndef LV_DRAW_BLUR_H
#define LV_DRAW_BLUR_H

#ifdef __cplusplus
extern "C" {
#endif

/*********************
 *      INCLUDES
 *********************/
#include "../config/lv_conf_internal.h"
#include "lv_draw.h"
#include "lv_color.h"
#include "../core/lv_area.h"
#include "../core/lv_style.h"

/*********************
 *      DEFINES
 *********************/

/**********************
 *      TYPEDEFS
 **********************/

#if LV_USE_DRAW_SW_GLASS
/**
 * Optional color and edge effects for a software blur. A zero adjustment
 * preserves the corresponding channel. The caller owns the scratch memory.
 */
struct _lv_glass_dsc_t {
    uint32_t * buf;        /**< Scratch words, separate from the drawing surface */
    uint32_t buf_size;     /**< Capacity in bytes, see lv_glass_buf_size() */
    lv_color_t tint_color; /**< Color applied after contrast and brightness */
    lv_opa_t tint_opa;     /**< Tint opacity */
    int16_t saturation;    /**< Change in percent, -100 (gray) to 100 (double) */
    int16_t contrast;      /**< Change about mid-gray in percent, -100 to 100 */
    int16_t brightness;    /**< Offset in percent of full intensity, -100 to 100 */
    int16_t light_angle;   /**< Light direction in degrees clockwise from the right */
    int16_t refraction;    /**< Inward displacement at the rim in pixels. Negative bends outward. */
    uint8_t edge_width;    /**< Width in pixels of the curved edge. Zero disables edge effects. */
    lv_opa_t highlight_opa; /**< Opacity of directional edge lighting */
    lv_opa_t edge_clarity; /**< Amount of pre-blur detail visible through the curved edge */
    uint8_t dispersion;    /**< Red and blue separation from green at the rim, in pixels */
};
#endif

typedef struct {
    lv_draw_dsc_t base;

    /**The area to draw*/
    lv_area_t coords;

    /**
     * The intensity of blur.
     */
    int32_t blur_radius;

    /**
     * The corner radius of the blurred area
     */
    int32_t corner_radius;

    /**
     * Sets whether to prefer speed or precision
     */
    lv_blur_quality_t quality;

#if LV_USE_DRAW_SW_GLASS
    const lv_glass_dsc_t * glass; /**< Optional glass effect, NULL for ordinary blur */
#endif

} lv_draw_blur_dsc_t;

/**********************
 * GLOBAL PROTOTYPES
 **********************/

#if LV_USE_DRAW_SW_GLASS
/**
 * Calculate the scratch capacity for a glass panel.
 * @param width         panel width in pixels
 * @param height        panel height in pixels
 * @param blur_radius   positive blur radius in pixels
 * @param quality       quality passed to the blur descriptor
 * @return              required bytes, or zero if the size cannot be represented
 */
uint32_t lv_glass_buf_size(int32_t width, int32_t height, int32_t blur_radius, lv_blur_quality_t quality);

/**
 * Initialize a glass descriptor with neutral colors and no edge effects.
 * @param glass         descriptor to initialize
 * @param buf           writable array of scratch words
 * @param buf_size      available capacity in bytes
 */
void lv_glass_dsc_init(lv_glass_dsc_t * glass, uint32_t * buf, uint32_t buf_size);
#endif

/**
 * Initialize a blur draw descriptor
 * @param dsc       pointer to a draw descriptor
 */
void lv_draw_blur_dsc_init(lv_draw_blur_dsc_t * dsc);

/**
 * Get the blur draw descriptor from a generic draw descriptor.
 * `dsc` must be of type LV_DRAW_DSC_TYPE_BLUR, use `lv_draw_dsc_get_type()` to check it first.
 * @param dsc       draw descriptor
 * @return          the blur draw descriptor
 */
lv_draw_blur_dsc_t * lv_draw_dsc_get_blur_dsc(lv_draw_dsc_t * dsc);

/**
 * Create a blur draw task
 * @param layer     pointer to a layer
 * @param dsc       pointer to an initialized `lv_draw_blur_dsc_t` variable
 * @param coords    area to blur
 */
void lv_draw_blur(lv_layer_t * layer, const lv_draw_blur_dsc_t * dsc, const lv_area_t * coords);

/**********************
 *      MACROS
 **********************/

#ifdef __cplusplus
} /*extern "C"*/
#endif

#endif /*LV_DRAW_BLUR_H*/
