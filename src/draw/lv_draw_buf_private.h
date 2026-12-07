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

/**
 * How a draw buffer's memory is reached. One instance per draw unit; buffers keep a pointer to it.
 * Every callback gets the interface first, for its `ctx`.
 */
struct _lv_draw_buf_interface_t {
    /**
     * Make an area of the buffer visible to the CPU. Called by `lv_draw_buf_map()` after `finish_cb`.
     * NULL: the CPU can't reach the pixels and `lv_draw_buf_map()` returns `LV_RESULT_INVALID`.
     * Fill `data`, `palette`, `stride` and, if needed, `priv`.
     * @param ifc       this interface
     * @param buf       the buffer
     * @param area      the area to map, in buffer coordinates, inside the buffer
     * @param access    how the CPU uses the area
     * @param mapping   the mapping to fill
     * @return          LV_RESULT_OK, or LV_RESULT_INVALID if the area can't be mapped
     */
    lv_result_t (*map_cb)(const lv_draw_buf_interface_t * ifc, lv_draw_buf_t * buf, const lv_area_t * area,
                          lv_draw_buf_access_t access, lv_draw_buf_mapping_t * mapping);

    /**
     * End a mapping made by `map_cb`: after WRITE or RW, make what the CPU wrote visible to the owner unit.
     * NULL: there is nothing to do.
     * Called by `lv_draw_buf_unmap()` with the mapping still filled.
     * @param ifc       this interface
     * @param mapping   the mapping
     */
    void (*unmap_cb)(const lv_draw_buf_interface_t * ifc, lv_draw_buf_mapping_t * mapping);

    /**
     * Wait until the owner unit's queued work that conflicts with `access` is done: READ waits for queued writes
     * of the buffer, WRITE and RW for any queued use of it. Waiting for all queued work is correct; tracking
     * per buffer is the unit's business, e.g. in its `ctx`.
     * Called by `lv_draw_buf_map()` before `map_cb`. NULL: the unit never queues work.
     * @param ifc       this interface
     * @param buf       the buffer
     * @param access    how the CPU is about to use the buffer
     */
    void (*finish_cb)(const lv_draw_buf_interface_t * ifc, lv_draw_buf_t * buf, lv_draw_buf_access_t access);

    /** The interface's own state, e.g. its draw unit or allocator. The interface is passed as const,
     *  the state `ctx` points to isn't */
    void * ctx;
};

/**********************
 * GLOBAL PROTOTYPES
 **********************/

/**
 * Called internally to initialize the draw_buf_handlers in lv_global
 */
void lv_draw_buf_init_handlers(void);

/**
 * The interface of buffers made with draw buffer handlers (`lv_draw_buf_create_ex()`, `lv_draw_buf_init()`):
 * map invalidates the area through `invalidate_cache_cb`, unmap after WRITE or RW flushes it through
 * `flush_cache_cb`. Goes away with the handlers.
 */
extern const lv_draw_buf_interface_t lv_draw_buf_handlers_interface;

/**
 * Plain CPU memory that no other unit reads or writes: map is a view of the memory, with no cache operations.
 */
extern const lv_draw_buf_interface_t lv_draw_buf_cpu_interface;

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
