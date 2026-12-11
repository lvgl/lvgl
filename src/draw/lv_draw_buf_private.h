/**
 * @file lv_draw_buf_private.h
 *
 */

#ifndef LV_DRAW_BUF_PRIVATE_H
#define LV_DRAW_BUF_PRIVATE_H

#ifdef __cplusplus
extern "C" {
#endif

/*********************
 *      INCLUDES
 *********************/

#include "../lvgl_public.h"

/*********************
 *      DEFINES
 *********************/

/**********************
 *      TYPEDEFS
 **********************/

struct _lv_draw_buf_handlers_t {
    lv_draw_buf_malloc_cb_t buf_malloc_cb;
    lv_draw_buf_free_cb_t buf_free_cb;
    lv_draw_buf_copy_cb_t buf_copy_cb;
    lv_draw_buf_align_cb_t align_pointer_cb;
    lv_draw_buf_cache_operation_cb_t invalidate_cache_cb;
    lv_draw_buf_cache_operation_cb_t flush_cache_cb;
    lv_draw_buf_width_to_stride_cb_t width_to_stride_cb;
    lv_draw_buf_clear_cb_t buf_clear_cb;
};

/**********************
 * GLOBAL PROTOTYPES
 **********************/

/**
 * Called internally to initialize the draw_buf_handlers in lv_global
 */
void lv_draw_buf_init_handlers(void);

/*
 * Shared memory model, for draw units whose hardware reads and writes the memory the CPU uses.
 * - Buffers are CPU buffers (`lv_draw_buf_cpu_t`): `lv_draw_buf_cpu_alloc()`, `lv_draw_buf_cpu_import()` and
 *   `lv_draw_buf_cpu_free()`. Memory that doesn't fit the interface's `stride_cb` and `align` is wrapped when it's
 *   read-only (`lv_draw_buf_import_copy()` copies it) and refused when it's writable.
 * - `lv_draw_buf_shared_map()` invalidates the data cache of the area for every access mode, except for read-only
 *   buffers, so the CPU reads what the hardware wrote. `lv_draw_buf_shared_unmap()` cleans it after WRITE and RW, so
 *   the hardware reads what the CPU wrote.
 * - A draw that blocks until the hardware is done needs no `finish_cb`. A draw that doesn't sets a `finish_cb` that
 *   waits, which `lv_draw_buf_map()` calls before every map, and a `free_cb` that waits before the memory is released.
 * - `clear_cb`, `copy_cb` and `reshape_cb` are not set: the core clears and copies through a mapping, and a reshape
 *   has to fit `data_size`.
 */

/**
 * TODO(v10): the draw buffer should describe its own storage well enough that the
 *            layer isn't needed. Merge this back into `lv_draw_buf_clear()` then.
 *
 * @param draw_buf          pointer to draw buffer
 * @param a                 the area to clear @nullable. When NULL the whole buffer is cleared
 * @param layer             the layer `draw_buf` belongs to @nullable
 */
void lv_draw_buf_clear_ex(lv_draw_buf_t * draw_buf, const lv_area_t * a, lv_layer_t * layer);


/**********************
 *      MACROS
 **********************/

#ifdef __cplusplus
} /*extern "C"*/
#endif

#endif /*LV_DRAW_BUF_PRIVATE_H*/
