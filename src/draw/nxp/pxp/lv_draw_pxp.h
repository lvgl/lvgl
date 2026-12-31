/**
 * @file lv_draw_pxp.h
 *
 */

/**
 * Copyright 2022-2024 NXP
 *
 * SPDX-License-Identifier: MIT
 */

#ifndef LV_DRAW_PXP_H
#define LV_DRAW_PXP_H

#ifdef __cplusplus
extern "C" {
#endif

/*********************
 *      INCLUDES
 *********************/

#include "../../../lvgl_public.h"

#if LV_USE_DRAW_PXP
#include "../../lv_draw_private.h"
#include "../../lv_draw_buf_private.h"
#include "../../../display/lv_display_private.h"
#include "../../../misc/lv_area_private.h"

/*********************
 *      DEFINES
 *********************/

/**********************
 *      TYPEDEFS
 **********************/

typedef struct _lv_draw_pxp_unit_t {
    lv_draw_unit_t base_unit;
    lv_draw_buf_interface_t buf_ifc;    /**< The unit's buffer interface; `base_unit.buf_ifc` points here */
} lv_draw_pxp_unit_t;

/**********************
 * GLOBAL PROTOTYPES
 **********************/

void lv_draw_pxp_init(void);

void lv_draw_pxp_deinit(void);

void lv_draw_pxp_rotate(const void * src_buf, void * dest_buf, int32_t src_width, int32_t src_height,
                        int32_t src_stride, int32_t dest_stride, lv_rotation_t rotation,
                        lv_color_format_t cf);

void lv_draw_pxp_fill(lv_draw_unit_t * draw_unit, lv_layer_t * layer, const lv_area_t * clip_area,
                      const lv_draw_fill_dsc_t * dsc, const lv_area_t * coords);

void lv_draw_pxp_img(lv_draw_unit_t * draw_unit, lv_layer_t * layer, const lv_area_t * clip_area,
                     const lv_draw_image_dsc_t * dsc, const lv_area_t * coords);

void lv_draw_pxp_layer(lv_draw_unit_t * draw_unit, lv_layer_t * layer, const lv_area_t * clip_area,
                       const lv_draw_image_dsc_t * dsc, const lv_area_t * coords);

/**
 * Set up the draw buffer interface of the PXP draw unit.
 * @param u     the PXP draw unit
 */
void lv_draw_buf_pxp_init_interface(lv_draw_pxp_unit_t * u);

/**********************
 *      MACROS
 **********************/
#endif /*LV_USE_DRAW_PXP*/

#ifdef __cplusplus
} /*extern "C"*/
#endif

#endif /*LV_DRAW_PXP_H*/
