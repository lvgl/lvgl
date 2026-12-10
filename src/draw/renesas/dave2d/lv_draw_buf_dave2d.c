/**
 * @file lv_draw_buf_dave2d.c
 *
 */

/*********************
 *      INCLUDES
 *********************/

#include "lv_draw_dave2d.h"

#if LV_USE_DRAW_DAVE2D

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
 * Every draw waits for the render buffer to finish (`d2_flushframe()`), so there is no `finish_cb`.
 */
void lv_draw_buf_dave2d_init_interface(lv_draw_dave2d_unit_t * u)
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
        .ctx = u,
    };
}

#endif /*LV_USE_DRAW_DAVE2D*/
