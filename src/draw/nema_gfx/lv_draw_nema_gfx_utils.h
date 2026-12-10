/**
 * MIT License
 *
 * -----------------------------------------------------------------------------
 * Copyright (c) 2008-24 Think Silicon Single Member PC
 * -----------------------------------------------------------------------------
 *
 * Permission is hereby granted, free of charge, to any person obtaining a copy
 * of this software and associated documentation files (the "Software"), to deal
 * in the Software without restriction, including without limitation the rights to
 * use, copy, modify, merge, publish, distribute, sublicense, and/or sell copies of
 * the Software, and to permit persons to whom the Software is furnished to do so,
 * subject to the following conditions:
 *
 * The above copyright notice and this permission notice (including the next paragraph)
 * shall be included in all copies or substantial portions of the Software.
 *
 * THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR IMPLIED,
 * INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY, FITNESS FOR A
 * PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE AUTHORS OR COPYRIGHT
 * HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF
 * CONTRACT, TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE SOFTWARE
 * OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.
 *
 */

/**
 * @file lv_draw_nema_gfx_utils.h
 *
 */

#ifndef LV_DRAW_NEMA_GFX_UTILS_H
#define LV_DRAW_NEMA_GFX_UTILS_H

#ifdef __cplusplus
extern "C" {
#endif

/*********************
 *      INCLUDES
 *********************/
#include "../../lvgl_public.h"

#if LV_USE_NEMA_GFX
#include "../sw/lv_draw_sw.h"

#if LV_USE_NEMA_LIB == LV_NEMA_LIB_NONE
#warning since v9.5, LV_USE_NEMA_LIB should be specified in lv_conf.h. LV_NEMA_LIB_M33_REVC will be used by default.
#endif

#if LV_USE_NEMA_LIB == LV_NEMA_LIB_NONE || LV_USE_NEMA_LIB == LV_NEMA_LIB_M33_REVC || LV_USE_NEMA_LIB == LV_NEMA_LIB_M33_NEMAPVG
#include "../../../libs/nema_gfx/include/cortex_m33/build_version.h"
#include "../../../libs/nema_gfx/include/cortex_m33/nema_blender.h"
#include "../../../libs/nema_gfx/include/cortex_m33/nema_cmdlist.h"
#include "../../../libs/nema_gfx/include/cortex_m33/nema_core.h"
#include "../../../libs/nema_gfx/include/cortex_m33/nema_easing.h"
#include "../../../libs/nema_gfx/include/cortex_m33/nema_error.h"
#include "../../../libs/nema_gfx/include/cortex_m33/nema_font.h"
#include "../../../libs/nema_gfx/include/cortex_m33/nema_graphics.h"
#include "../../../libs/nema_gfx/include/cortex_m33/nema_hal.h"
#include "../../../libs/nema_gfx/include/cortex_m33/nema_interpolators.h"
#include "../../../libs/nema_gfx/include/cortex_m33/nema_math.h"
#include "../../../libs/nema_gfx/include/cortex_m33/nema_matrix3x3.h"
#include "../../../libs/nema_gfx/include/cortex_m33/nema_matrix4x4.h"
#include "../../../libs/nema_gfx/include/cortex_m33/nema_provisional.h"
#include "../../../libs/nema_gfx/include/cortex_m33/nema_raster.h"
#include "../../../libs/nema_gfx/include/cortex_m33/nema_sys_defs.h"
#include "../../../libs/nema_gfx/include/cortex_m33/nema_transitions.h"
#include "../../../libs/nema_gfx/include/cortex_m33/nema_utils.h"
#include "../../../libs/nema_gfx/include/cortex_m33/nema_version.h"
#include "../../../libs/nema_gfx/include/cortex_m33/nema_vg_context.h"
#include "../../../libs/nema_gfx/include/cortex_m33/nema_vg_font.h"
#include "../../../libs/nema_gfx/include/cortex_m33/nema_vg.h"
#include "../../../libs/nema_gfx/include/cortex_m33/nema_vg_paint.h"
#include "../../../libs/nema_gfx/include/cortex_m33/nema_vg_path.h"
#include "../../../libs/nema_gfx/include/cortex_m33/nema_vg_tsvg.h"
#include "../../../libs/nema_gfx/include/cortex_m33/nema_vg_version.h"
#include "../../../libs/nema_gfx/include/cortex_m33/tsi_malloc.h"
#elif LV_USE_NEMA_LIB == LV_NEMA_LIB_M55 || LV_USE_NEMA_LIB == LV_NEMA_LIB_M7
#include "../../../libs/nema_gfx/include/cortex_m55_m7/build_version.h"
#include "../../../libs/nema_gfx/include/cortex_m55_m7/nema_blender.h"
#include "../../../libs/nema_gfx/include/cortex_m55_m7/nema_cmdlist.h"
#include "../../../libs/nema_gfx/include/cortex_m55_m7/nema_core.h"
#include "../../../libs/nema_gfx/include/cortex_m55_m7/nema_easing.h"
#include "../../../libs/nema_gfx/include/cortex_m55_m7/nema_error.h"
#include "../../../libs/nema_gfx/include/cortex_m55_m7/nema_font.h"
#include "../../../libs/nema_gfx/include/cortex_m55_m7/nema_graphics.h"
#include "../../../libs/nema_gfx/include/cortex_m55_m7/nema_hal.h"
#include "../../../libs/nema_gfx/include/cortex_m55_m7/nema_interpolators.h"
#include "../../../libs/nema_gfx/include/cortex_m55_m7/nema_math.h"
#include "../../../libs/nema_gfx/include/cortex_m55_m7/nema_matrix3x3.h"
#include "../../../libs/nema_gfx/include/cortex_m55_m7/nema_matrix4x4.h"
#include "../../../libs/nema_gfx/include/cortex_m55_m7/nema_provisional.h"
#include "../../../libs/nema_gfx/include/cortex_m55_m7/nema_raster.h"
#include "../../../libs/nema_gfx/include/cortex_m55_m7/nema_sys_defs.h"
#include "../../../libs/nema_gfx/include/cortex_m55_m7/nema_transitions.h"
#include "../../../libs/nema_gfx/include/cortex_m55_m7/nema_version.h"
#include "../../../libs/nema_gfx/include/cortex_m55_m7/nema_vg_context.h"
#include "../../../libs/nema_gfx/include/cortex_m55_m7/nema_vg_font.h"
#include "../../../libs/nema_gfx/include/cortex_m55_m7/nema_vg.h"
#include "../../../libs/nema_gfx/include/cortex_m55_m7/nema_vg_paint.h"
#include "../../../libs/nema_gfx/include/cortex_m55_m7/nema_vg_path.h"
#include "../../../libs/nema_gfx/include/cortex_m55_m7/nema_vg_tsvg.h"
#include "../../../libs/nema_gfx/include/cortex_m55_m7/nema_vg_version.h"
#include "../../../libs/nema_gfx/include/cortex_m55_m7/tsi_malloc.h"
#endif

/*********************
 *      DEFINES
 *********************/

#ifndef NEMA_VIRT2PHYS
#define NEMA_VIRT2PHYS
#else
uintptr_t NEMA_VIRT2PHYS(void * addr);
#endif

/*Returned by `lv_nemagfx_cf_to_nema()` for a color format NemaGFX has no format for*/
#define LV_NEMA_GFX_CF_UNSUPPORTED 0xFFFFFFFFU

/*Color depth: 1 (1 byte per pixel), 8 (RGB332), 16 (RGB565), 32 (ARGB8888)*/
#if LV_COLOR_DEPTH == 8
#define LV_NEMA_GFX_COLOR_FORMAT NEMA_L8
#define LV_NEMA_GFX_FORMAT_MULTIPLIER 1
#elif LV_COLOR_DEPTH == 16
#define LV_NEMA_GFX_COLOR_FORMAT NEMA_RGB565
#define LV_NEMA_GFX_FORMAT_MULTIPLIER 2
#elif LV_COLOR_DEPTH == 24
#define LV_NEMA_GFX_COLOR_FORMAT NEMA_BGR24
#define LV_NEMA_GFX_FORMAT_MULTIPLIER 3
#elif LV_COLOR_DEPTH == 32
#define LV_NEMA_GFX_COLOR_FORMAT NEMA_BGRA8888
#define LV_NEMA_GFX_FORMAT_MULTIPLIER 4
#else
/*Can't use GPU with other formats*/
#error Selected Color Depth Not Supported
#endif

/**********************
 * GLOBAL PROTOTYPES
 **********************/

/**
 * Check if the GPU can read an image of a color format.
 * @param     cf  The LVGL color format
 * @return        true if it can
 */
bool lv_nemagfx_is_cf_supported(lv_color_format_t cf);

/**
 * Convert a `lv_color_format_t` to a Nema color format.
 * @param     cf  The LVGL color format
 * @return        The Nema color format, or `LV_NEMA_GFX_CF_UNSUPPORTED` if NemaGFX has none for it
 */
uint32_t lv_nemagfx_cf_to_nema(lv_color_format_t cf);

/**
 * Bind the layer's draw buffer as the destination texture.
 * @param     layer  the layer to draw on
 */
void lv_nemagfx_bind_dst(lv_layer_t * layer);

/**
 * Get NemaGFX blending mode
 *
 * @param[in] lv_blend_mode The LVGL blend mode
 *
 * @return NemaGFX blending mode
 *
 */
uint32_t lv_nemagfx_blending_mode(lv_blend_mode_t lv_blend_mode);


/**
 * Get NemaGFX blending mode
 *
 * @param[in] gradient NemaGFX Gradient Buffer
 *
 * @param[in] lv_grad Gradient descriptor
 *
 * @param[in] opa Descriptor's opacity
 *
*/
void lv_nemagfx_grad_set(NEMA_VG_GRAD_HANDLE gradient, lv_grad_dsc_t lv_grad, lv_opa_t opa);

/**********************
 *      MACROS
 **********************/

#endif  /*LV_USE_NEMA_GFX*/

#ifdef __cplusplus
} /*extern "C"*/
#endif

#endif /*LV_DRAW_NEMA_GFX_UTILS_H*/
