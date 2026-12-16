/**
 * @file lv_draw_buf_pxp.c
 *
 */

/*********************
 *      INCLUDES
 *********************/

#include "lv_draw_pxp.h"

#if LV_USE_DRAW_PXP

#include "../../lv_draw_buf_private.h"

/*********************
 *      DEFINES
 *********************/

/**********************
 *      TYPEDEFS
 **********************/

/**********************
 *  STATIC PROTOTYPES
 **********************/

/**********************
 *  STATIC VARIABLES
 **********************/

/**********************
 *      MACROS
 **********************/

/**********************
 *   GLOBAL FUNCTIONS
 **********************/

/*
 * Shared memory model (see `lv_draw_buf_shared_map()`).
 * Every draw waits for the PXP (`lv_pxp_run()`), so there is no `finish_cb`. The start of a buffer is aligned to 64
 * bytes (`align`), which the PXP needs. Sources that aren't aligned, and layer or image formats the PXP can't draw,
 * go to the fallback unit.
 */
void lv_draw_buf_pxp_init_interface(lv_draw_pxp_unit_t * u)
{
    u->buf_ifc = (lv_draw_buf_interface_t) {
        .alloc_display_cb = lv_draw_buf_cpu_alloc,
        .alloc_glyph_cb = lv_draw_buf_cpu_alloc,
        .alloc_image_cb = lv_draw_buf_cpu_alloc,
        .alloc_layer_cb = lv_draw_buf_cpu_alloc,
        .free_cb = lv_draw_buf_cpu_free,
        .map_cb = lv_draw_buf_shared_map,
        .unmap_cb = lv_draw_buf_shared_unmap,
        .import_cb = lv_draw_buf_cpu_import,
        .import_unaligned_cb = lv_draw_buf_import_copy,
        .align = 64,
        .ctx = u,
    };
}

#endif /*LV_USE_DRAW_PXP*/
