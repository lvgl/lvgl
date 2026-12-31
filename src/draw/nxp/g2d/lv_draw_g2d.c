/**
 * @file lv_draw_g2d.c
 *
 */

/**
 * Copyright 2024 NXP
 *
 * SPDX-License-Identifier: MIT
 */

#include "lv_draw_g2d.h"
#include "../../sw/lv_draw_sw_private.h"

#if LV_USE_DRAW_G2D
#include <g2d.h>
#include "lv_g2d_utils.h"

/*********************
 *      DEFINES
 *********************/


/**
 * Enum name differs depending on g2d version (breaking API change, not handled in g2d.h)
 * Note: enum value is the same in either case
 * See https://github.com/nxp-imx/imx-g2d-pxp/commit/d7af84b5c8ad161b6898ffabe23918cb59fe2fe9
 */
#if LV_USE_DRAW_PXP
    #if (G2D_VERSION_MAJOR >= 2) && (G2D_VERSION_MINOR < 3)
        #define G2D_HARDWARE_PXP_V1 G2D_HARDWARE_PXP
    #endif
#else
    #define G2D_HARDWARE_PXP_V1 0
#endif

/**********************
 *      TYPEDEFS
 **********************/

/**********************
 *  STATIC PROTOTYPES
 **********************/

/**
 * Tell whether G2D can draw on the layer.
 */
static bool _g2d_layer_supported(const lv_layer_t * layer);

/**
 * Tell whether G2D can draw a descriptor on the layer.
 */
static bool _g2d_can_draw_fill(lv_draw_unit_t * draw_unit, lv_layer_t * layer, const lv_draw_fill_dsc_t * dsc);
static bool _g2d_can_draw_img(lv_draw_unit_t * draw_unit, lv_layer_t * layer, const lv_draw_image_dsc_t * dsc);

/**
 * Delete the G2D draw unit.
 */
static int32_t _g2d_delete(lv_draw_unit_t * draw_unit);

static void _g2d_draw_fill(lv_draw_unit_t * draw_unit, lv_layer_t * layer, const lv_area_t * clip_area,
                           const lv_draw_fill_dsc_t * dsc, const lv_area_t * coords);
static void _g2d_draw_img(lv_draw_unit_t * draw_unit, lv_layer_t * layer, const lv_area_t * clip_area,
                          const lv_draw_image_dsc_t * dsc, const lv_area_t * coords);

/**********************
 *  STATIC VARIABLES
 **********************/

static const lv_draw_unit_draw_cbs_t draw_cbs = {
    .draw_fill_cb = _g2d_draw_fill,
    .can_draw_fill_cb = _g2d_can_draw_fill,
    .draw_image_cb = _g2d_draw_img,
    .can_draw_image_cb = _g2d_can_draw_img,
};

static int32_t is_hw_pxp = 0;
static bool init_successful = false;
static lv_draw_g2d_unit_t * g2d_unit;

/**********************
 *      MACROS
 **********************/

/**********************
 *   GLOBAL FUNCTIONS
 **********************/

void lv_draw_g2d_init(void)
{
    lv_draw_g2d_unit_t * draw_g2d_unit = lv_draw_create_unit(sizeof(lv_draw_g2d_unit_t));
    lv_draw_buf_g2d_init_interface(draw_g2d_unit);
    draw_g2d_unit->base_unit.buf_ifc = &draw_g2d_unit->buf_ifc;
    draw_g2d_unit->base_unit.delete_cb = _g2d_delete;
    draw_g2d_unit->base_unit.name = "G2D";
    draw_g2d_unit->base_unit.draw_cbs = &draw_cbs;
    draw_g2d_unit->base_unit.fallback = lv_draw_sw_get_draw_unit();
    g2d_unit = draw_g2d_unit;

    void * handle;
    int ret = g2d_open(&handle);
    if(ret != 0) {
        LV_LOG_ERROR("Cannot open G2D handle");
        return;
    }
    g2d_query_hardware(handle, G2D_HARDWARE_PXP_V1, &is_hw_pxp);
    g2d_set_handle(handle);
    init_successful = true;
}

void lv_draw_g2d_deinit(void)
{
    g2d_unit = NULL;
    init_successful = false;
}

const lv_draw_buf_interface_t * lv_draw_g2d_get_buf_interface(void)
{
    return (g2d_unit && init_successful) ? &g2d_unit->buf_ifc : NULL;
}

/**********************
 *   STATIC FUNCTIONS
 **********************/
static inline bool _g2d_dest_cf_supported(lv_color_format_t cf)
{
    bool is_cf_supported = false;

    switch(cf) {
        case LV_COLOR_FORMAT_ARGB8888:
        case LV_COLOR_FORMAT_XRGB8888:
            is_cf_supported = true;
            break;
        case LV_COLOR_FORMAT_RGB565: {
                if(!is_hw_pxp) {
                    is_cf_supported = true;
                }
            }
            break;
        default:
            break;
    }

    return is_cf_supported;
}

#if 0
static inline bool _g2d_src_cf_supported(lv_color_format_t cf)
{
    bool is_cf_supported = false;

    switch(cf) {
        case LV_COLOR_FORMAT_ARGB8888:
        case LV_COLOR_FORMAT_XRGB8888:
            is_cf_supported = true;
            break;
        case LV_COLOR_FORMAT_RGB565: {
                if(!is_hw_pxp) {
                    is_cf_supported = true;
                }
            }
            break;
        default:
            break;
    }

    return is_cf_supported;
}

static bool _g2d_draw_img_supported(const lv_draw_image_dsc_t * draw_dsc)
{
    bool has_recolor = (draw_dsc->recolor_opa > LV_OPA_MIN);
    /* Recolor is not supported. */
    if(has_recolor)
        return false;

    /* G2D can only rotate at 90x angles. */
    if(draw_dsc->rotation % 900)
        return false;

    return true;
}
#endif

static bool _g2d_layer_supported(const lv_layer_t * layer)
{
    if(!init_successful)
        return false;

    if(!_g2d_dest_cf_supported(layer->color_format))
        return false;

    return layer->draw_buf == NULL || lv_draw_g2d_buf_get_mem(layer->draw_buf) != NULL;
}

static bool _g2d_can_draw_fill(lv_draw_unit_t * draw_unit, lv_layer_t * layer, const lv_draw_fill_dsc_t * dsc)
{
    LV_UNUSED(draw_unit);

    if(!_g2d_layer_supported(layer))
        return false;

    /* Most simple case: just a plain rectangle (no radius, no gradient). */
    return (dsc->radius == 0) && (dsc->grad.dir == (lv_grad_dir_t)LV_GRAD_DIR_NONE);
}

static bool _g2d_can_draw_img(lv_draw_unit_t * draw_unit, lv_layer_t * layer, const lv_draw_image_dsc_t * dsc)
{
    LV_UNUSED(draw_unit);
    LV_UNUSED(layer);
    LV_UNUSED(dsc);

    /* TODO: Fix issue where images rendered to a different layer don't render in the final layer.*/
    return false;
#if 0
    if(!_g2d_layer_supported(layer))
        return false;

    if(!_g2d_src_cf_supported(dsc->header.cf))
        return false;

    return _g2d_draw_img_supported(dsc);
#endif
}

static int32_t _g2d_delete(lv_draw_unit_t * draw_unit)
{
    LV_UNUSED(draw_unit);
    g2d_close(g2d_get_handle());

    return LV_RESULT_OK;
}

static void _g2d_draw_fill(lv_draw_unit_t * draw_unit, lv_layer_t * layer, const lv_area_t * clip_area,
                           const lv_draw_fill_dsc_t * dsc, const lv_area_t * coords)
{
    lv_draw_g2d_fill(draw_unit, layer, clip_area, dsc, coords);
}

static void _g2d_draw_img(lv_draw_unit_t * draw_unit, lv_layer_t * layer, const lv_area_t * clip_area,
                          const lv_draw_image_dsc_t * dsc, const lv_area_t * coords)
{
    lv_draw_g2d_img(draw_unit, layer, clip_area, dsc, coords);
}

#endif /*LV_USE_DRAW_G2D */
