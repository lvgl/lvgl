/**
 * @file lv_draw_buf_nema_gfx.c
 *
 */

/*********************
 *      INCLUDES
 *********************/

#include "lv_draw_nema_gfx.h"

#if LV_USE_NEMA_GFX

#include "../lv_draw_buf_private.h"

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
 * Every draw ends with `nema_cl_wait()` (`draw_end()`), so there is no `finish_cb`.
 */
void lv_draw_buf_nema_gfx_init_interface(lv_draw_nema_gfx_unit_t * u)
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
        /*Every draw waits for the GPU before it returns, so a mapping has nothing to wait for*/
        .finish_cb = NULL,
        .ctx = u,
    };
}

#endif /*LV_USE_NEMA_GFX*/
