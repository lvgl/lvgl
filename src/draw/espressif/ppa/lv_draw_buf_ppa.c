/**
 * @file lv_draw_buf_ppa.c
 *
 */

/*********************
 *      INCLUDES
 *********************/

#include "lv_draw_ppa_private.h"

#if LV_USE_PPA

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
 * Every operation is blocking, so there is no `finish_cb`. The start of a buffer is aligned to
 * `LV_DRAW_PPA_CACHE_LINE_SIZE` (`align`) and the data cache line.
 */
void lv_draw_buf_ppa_init_interface(lv_draw_ppa_unit_t * u)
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
        /*Start buffers on a cache line, so that the driver accepts them as output*/
        .align = LV_DRAW_PPA_CACHE_LINE_SIZE,
        .ctx = u,
    };
}

#endif /*LV_USE_PPA*/
