/**
 * @file lv_draw_g2d.h
 *
 */

/**
 * Copyright 2024 NXP
 *
 * SPDX-License-Identifier: MIT
 */

#ifndef LV_DRAW_G2D_H
#define LV_DRAW_G2D_H

#ifdef __cplusplus
extern "C" {
#endif

/*********************
 *      INCLUDES
 *********************/

#include "../../../lvgl_public.h"

#if LV_USE_DRAW_G2D
#include "../../sw/lv_draw_sw_private.h"
#include "../../lv_draw_private.h"
#include "../../lv_draw_buf_private.h"

/*********************
 *      DEFINES
 *********************/

/**********************
 *      TYPEDEFS
 **********************/

struct g2d_buf;

typedef struct lv_draw_g2d_unit {
    lv_draw_unit_t base_unit;
    lv_draw_buf_interface_t buf_ifc;    /**< The unit's buffer interface; `base_unit.buf_ifc` points here */
} lv_draw_g2d_unit_t;

/** A buffer of the G2D draw buffer interface */
typedef struct {
    lv_draw_buf_cpu_t cpu;
    struct g2d_buf * g2d;   /**< G2D memory, NULL for CPU memory (images, glyphs and imported memory) */
    bool cpu_dirty;         /**< The CPU wrote since the data cache was last cleaned */
    bool gpu_wrote;         /**< A device wrote since the data cache was last invalidated */
} lv_draw_g2d_buf_t;

/**********************
 * GLOBAL PROTOTYPES
 **********************/

void lv_draw_g2d_init(void);

void lv_draw_g2d_deinit(void);

/**
 * Set up the draw buffer interface of the G2D draw unit.
 * Layers and displays get G2D memory; images and glyphs get CPU memory, as G2D draws neither.
 * @param u     the G2D draw unit
 */
void lv_draw_buf_g2d_init_interface(lv_draw_g2d_unit_t * u);

/**
 * Get the draw buffer interface of the G2D draw unit, e.g. to create display buffers a compositor can import.
 * @return      the interface, or NULL if the G2D draw unit isn't initialized
 */
const lv_draw_buf_interface_t * lv_draw_g2d_get_buf_interface(void);

/**
 * Get the G2D memory of a buffer, without touching the data cache.
 * @param buf   the buffer
 * @return      the G2D memory, or NULL if `buf` isn't in G2D memory
 */
struct g2d_buf * lv_draw_g2d_buf_get_mem(const lv_draw_buf_t * buf);

/**
 * Get the G2D memory of a buffer for G2D or another device (e.g. a compositor) to use with `access`.
 * The device sees what the CPU wrote; after WRITE or RW the next map of the buffer shows what the device wrote.
 * Call it before every device access.
 * @param buf       the buffer
 * @param access    how the device uses the buffer
 * @return          the G2D memory, or NULL if `buf` isn't in G2D memory
 */
struct g2d_buf * lv_draw_g2d_buf_access(lv_draw_buf_t * buf, lv_draw_buf_access_t access);

void lv_draw_g2d_fill(lv_draw_unit_t * draw_unit, lv_layer_t * layer, const lv_area_t * clip_area,
                      const lv_draw_fill_dsc_t * dsc, const lv_area_t * coords);

void lv_draw_g2d_img(lv_draw_unit_t * draw_unit, lv_layer_t * layer, const lv_area_t * clip_area,
                     const lv_draw_image_dsc_t * dsc, const lv_area_t * coords);

/**********************
 *      MACROS
 **********************/

#endif /*LV_USE_DRAW_G2D*/

#ifdef __cplusplus
} /*extern "C"*/
#endif

#endif /*LV_DRAW_G2D_H*/
