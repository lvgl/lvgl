/**
 * @file lv_draw_buf_dma2d.c
 *
 */

/*********************
 *      INCLUDES
 *********************/

#include "lv_draw_dma2d_private.h"

#if LV_USE_DRAW_DMA2D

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

#if LV_DRAW_DMA2D_ASYNC
    static void buf_finish(const lv_draw_buf_interface_t * ifc, lv_draw_buf_t * buf, lv_draw_buf_access_t access);
    static void buf_free(const lv_draw_buf_interface_t * ifc, lv_draw_buf_t * buf);
#endif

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
 * With `LV_DRAW_DMA2D_ASYNC` a transfer is still running when the draw callback returns, so `buf_finish()`
 * (`finish_cb`) waits for it before every map, and `buf_free()` waits before the memory is released.
 */
void lv_draw_buf_dma2d_init_interface(lv_draw_dma2d_unit_t * u)
{
    u->buf_ifc = (lv_draw_buf_interface_t) {
        .alloc_display_cb = lv_draw_buf_cpu_alloc,
        .alloc_glyph_cb = lv_draw_buf_cpu_alloc,
        .alloc_image_cb = lv_draw_buf_cpu_alloc,
        .alloc_layer_cb = lv_draw_buf_cpu_alloc,
#if LV_DRAW_DMA2D_ASYNC
        .free_cb = buf_free,
        .finish_cb = buf_finish,
#else
        /*Every draw waits for the transfer before it returns, so a mapping has nothing to wait for*/
        .free_cb = lv_draw_buf_cpu_free,
#endif
        .map_cb = lv_draw_buf_shared_map,
        .unmap_cb = lv_draw_buf_shared_unmap,
        .import_cb = lv_draw_buf_cpu_import,
        .import_unaligned_cb = lv_draw_buf_import_copy,
        /*DMA2D needs 16/32 bpp sources aligned to their pixel size; 32 also matches the M7 cache line*/
        .align = 32,
        .ctx = u,
    };
}

/**********************
 *   STATIC FUNCTIONS
 **********************/

#if LV_DRAW_DMA2D_ASYNC
/**
 * Wait for the transfer in flight before the CPU accesses a buffer: it may write the buffer or read it
 */
static void buf_finish(const lv_draw_buf_interface_t * ifc, lv_draw_buf_t * buf, lv_draw_buf_access_t access)
{
    LV_UNUSED(buf);
    LV_UNUSED(access);
    ((lv_draw_unit_t *)ifc->ctx)->wait_for_finish_cb(ifc->ctx);
}

/**
 * Wait for the transfer in flight before the memory goes back to the heap: it may still access it
 */
static void buf_free(const lv_draw_buf_interface_t * ifc, lv_draw_buf_t * buf)
{
    ((lv_draw_unit_t *)ifc->ctx)->wait_for_finish_cb(ifc->ctx);
    lv_draw_buf_cpu_free(ifc, buf);
}
#endif /*LV_DRAW_DMA2D_ASYNC*/

#endif /*LV_USE_DRAW_DMA2D*/
