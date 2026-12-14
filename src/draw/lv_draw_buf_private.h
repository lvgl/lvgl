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

/**
 * A draw buffer. It is never created on the stack or as a static: an interface creates it
 * (`lv_draw_buf_create_*()`, `lv_draw_buf_import()`) and embeds it in its own struct.
 */
struct _lv_draw_buf_t {
    lv_draw_buf_header_t header;
    const lv_draw_buf_interface_t * ifc;    /**< Who owns the memory and how to map it */
    uint32_t write_count;     /**< Changes after each write mapping and each draw into the buffer */
    uint16_t map_count;       /**< Live mappings */
    uint16_t write_map_count; /**< Live WRITE and RW mappings */
    uint8_t imported : 1;     /**< Wraps memory from `lv_draw_buf_import()`, which LVGL never frees */
    uint8_t read_only : 1;    /**< Imported with `LV_DRAW_BUF_IMPORT_FLAG_READ_ONLY` */
    uint8_t is_cpu_buf : 1;   /**< The buffer is a `lv_draw_buf_cpu_t`: it holds the pointer to its memory */
};

typedef lv_draw_buf_t * (*lv_draw_buf_interface_alloc_cb_t)(const lv_draw_buf_interface_t * ifc, uint32_t w, uint32_t h,
                                                            lv_color_format_t cf);

/**
 * How a draw buffer's memory is reached. One instance per draw unit; buffers keep a pointer to it.
 * Every callback gets the interface first, for its `ctx`.
 */
struct _lv_draw_buf_interface_t {
    /**
     * Allocate a buffer for a purpose; `alloc_glyph_cb`, `alloc_layer_cb` and `alloc_display_cb` have the same
     * signature. NULL: the interface doesn't provide buffers for that purpose.
     * @param ifc       this interface
     * @param w         width in pixels
     * @param h         height in pixels
     * @param cf        color format
     * @return          the new buffer, or NULL on failure. `lv_draw_buf_create_*()` sets its `ifc`.
     */
    lv_draw_buf_interface_alloc_cb_t alloc_image_cb;
    lv_draw_buf_interface_alloc_cb_t alloc_glyph_cb;
    lv_draw_buf_interface_alloc_cb_t alloc_layer_cb;
    lv_draw_buf_interface_alloc_cb_t alloc_display_cb;

    /**
     * Free a buffer this interface allocated: its memory and the struct. Called by `lv_draw_buf_destroy()`.
     * @param ifc       this interface
     * @param buf       the buffer
     */
    void (*free_cb)(const lv_draw_buf_interface_t * ifc, lv_draw_buf_t * buf);

    /**
     * Wrap memory the caller owns in a buffer. `lv_draw_buf_import()` has already checked the layout against
     * the `import_*` fields, aligned the start, resolved `LV_STRIDE_AUTO`, and sets the buffer's `ifc`,
     * `imported` and `read_only` after. `free_cb` frees only the struct of an `imported` buffer.
     * NULL: the interface can't import.
     * @param ifc       this interface
     * @param data      the memory, aligned to the import alignment
     * @param data_size bytes from `data` to the end of the memory
     * @param w         width in pixels
     * @param h         height in pixels
     * @param cf        color format
     * @param stride    bytes between the start of two rows
     * @param flags     the caller's `lv_draw_buf_import_flag_t`
     * @return          the new buffer, or NULL if the interface refuses the memory
     */
    lv_draw_buf_t * (*import_cb)(const lv_draw_buf_interface_t * ifc, void * data, uint32_t data_size,
                                 uint32_t w, uint32_t h, lv_color_format_t cf, uint32_t stride,
                                 lv_draw_buf_import_flag_t flags);

    /**
     * The smallest stride of imported memory. A larger stride is accepted when this callback returns it
     * for the width the larger stride holds, so it describes byte and pixel alignment alike.
     * NULL: `LV_DRAW_BUF_STRIDE(w, cf)`.
     * @param ifc       this interface
     * @param w         width in pixels
     * @param cf        color format
     * @return          the stride in bytes
     */
    uint32_t (*stride_cb)(const lv_draw_buf_interface_t * ifc, uint32_t w, lv_color_format_t cf);

    /** Address alignment of imported memory, in bytes. 0: `LV_DRAW_BUF_ALIGN` */
    uint32_t align;

    /**
     * Make a buffer of read-only memory whose layout doesn't fit the `import_*` fields: a smaller or
     * unaligned stride, or an unaligned start. Wrap the memory as it is if the unit reads any layout, or copy it
     * into memory the interface allocates, so that the unit can use the buffer. Called by `lv_draw_buf_import()`
     * only for `LV_DRAW_BUF_IMPORT_FLAG_READ_ONLY`, after it checked that the stride holds `w` and that the memory
     * is big enough. Set `imported` when the memory is wrapped and clear it for a copy, so that `free_cb` frees
     * the copy. `lv_draw_buf_import()` sets `ifc` and `read_only` after.
     * NULL: memory that doesn't fit is refused.
     * @param ifc       this interface
     * @param data      the memory as the caller gave it
     * @param data_size size of the memory in bytes
     * @param w         width in pixels
     * @param h         height in pixels
     * @param cf        color format
     * @param stride    bytes between the start of two rows
     * @param flags     the caller's `lv_draw_buf_import_flag_t`
     * @return          the new buffer, or NULL if the interface refuses the memory
     */
    lv_draw_buf_t * (*import_unaligned_cb)(const lv_draw_buf_interface_t * ifc, void * data, uint32_t data_size,
                                           uint32_t w, uint32_t h, lv_color_format_t cf, uint32_t stride,
                                           lv_draw_buf_import_flag_t flags);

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

    /**
     * Make a buffer hold a new shape; its content may be lost.
     * Called by `lv_draw_buf_reshape()` when the shape changes, which sets the header after it succeeds.
     * NULL: the new shape has to fit the buffer's `data_size`.
     * @param ifc       this interface
     * @param buf       the buffer
     * @param cf        the new color format
     * @param w         the new width in pixels
     * @param h         the new height in pixels
     * @param stride    the new stride in bytes
     * @return          LV_RESULT_OK, or LV_RESULT_INVALID if the buffer can't hold the shape
     */
    lv_result_t (*reshape_cb)(const lv_draw_buf_interface_t * ifc, lv_draw_buf_t * buf, lv_color_format_t cf,
                              uint32_t w, uint32_t h, uint32_t stride);

    /**
     * Set an area of the buffer to zero.
     * Called by `lv_draw_buf_clear()` with the area clipped to the buffer, never for an empty area or a
     * read-only buffer. The core bumps `write_count` after it succeeds.
     * NULL, or LV_RESULT_INVALID: the core maps the area WRITE and zeroes it.
     */
    lv_result_t (*clear_cb)(const lv_draw_buf_interface_t * ifc, lv_draw_buf_t * buf, const lv_area_t * area);

    /**
     * Copy an area between two buffers of this interface, e.g. with a GPU blit.
     * Called by `lv_draw_buf_copy()` only when both buffers have this interface, after it checked the arguments:
     * same color format, areas of the same size inside their buffers, `dest` not read-only. When `dest_area` is
     * the whole of `dest`, copy the palette of an indexed format too. The core bumps `dest`'s `write_count`
     * after it succeeds.
     * NULL, or LV_RESULT_INVALID: the core maps `src` READ and `dest` WRITE and copies the rows.
     */
    lv_result_t (*copy_cb)(const lv_draw_buf_interface_t * ifc, lv_draw_buf_t * dest, const lv_area_t * dest_area,
                           const lv_draw_buf_t * src, const lv_area_t * src_area);

    /** The interface's own state, e.g. its draw unit or allocator. The interface is passed as const,
     *  the state `ctx` points to isn't */
    void * ctx;
};

/**
 * A draw buffer in CPU memory. Interfaces with buffers that have no CPU memory (an FBO, a texture, a display
 * list) don't use it. An interface that hands out both kinds tells them apart with `lv_draw_buf_t.is_cpu_buf`,
 * which only `lv_draw_buf_cpu_init()` sets.
 */
typedef struct {
    lv_draw_buf_t base;
    uint32_t data_size;       /**< Total buf size in bytes */
    uint8_t * data;
    void * unaligned_data;    /**< Unaligned address of `data` */
} lv_draw_buf_cpu_t;

/**********************
 * GLOBAL PROTOTYPES
 **********************/

/**
 * Plain CPU memory that no other unit reads or writes: map is a view of the memory, with no cache operations.
 */
extern const lv_draw_buf_interface_t lv_draw_buf_cpu_interface;

/**
 * Get a draw buffer as a `lv_draw_buf_cpu_t`.
 * @param draw_buf  a draw buffer of any interface
 * @return          the buffer, or NULL if it isn't one in CPU memory
 */
lv_draw_buf_cpu_t * lv_draw_buf_cpu_get(const lv_draw_buf_t * draw_buf);

/**
 * Fill the CPU part of a zeroed buffer: the header, the memory and `is_cpu_buf`. For allocators and imports of
 * interfaces whose buffers start with `lv_draw_buf_cpu_t`, so they don't set `is_cpu_buf` themselves.
 * `unaligned_data` is set to `data`; an allocator that aligned the start sets it afterwards.
 * @param cpu_buf   the buffer
 * @param w         width in pixels
 * @param h         height in pixels
 * @param cf        color format
 * @param stride    bytes between the start of two rows
 * @param data      the memory
 * @param data_size size of `data` in bytes
 */
void lv_draw_buf_cpu_init(lv_draw_buf_cpu_t * cpu_buf, uint32_t w, uint32_t h, lv_color_format_t cf,
                          uint32_t stride, uint8_t * data, uint32_t data_size);

/**
 * `alloc_*_cb` for interfaces whose memory is CPU memory: allocates a buffer with the interface's stride and
 * alignment, `lv_draw_buf_get_stride()` and `lv_draw_buf_get_align()`. Free it with
 * `lv_draw_buf_cpu_free()`.
 * @param ifc       the interface the buffer is for
 * @param w         width in pixels
 * @param h         height in pixels
 * @param cf        color format
 * @return          the new buffer, or NULL on failure. `lv_draw_buf_create_*()` sets its `ifc`.
 */
lv_draw_buf_t * lv_draw_buf_cpu_alloc(const lv_draw_buf_interface_t * ifc, uint32_t w, uint32_t h,
                                      lv_color_format_t cf);

/**
 * `free_cb` for buffers in CPU memory (`lv_draw_buf_cpu_t`): frees the buffer and, unless it's `imported`, its
 * memory.
 * For buffers from `lv_draw_buf_cpu_alloc()` and `lv_draw_buf_cpu_import()`. An interface with other kinds of
 * buffers as well calls it only for those.
 */
void lv_draw_buf_cpu_free(const lv_draw_buf_interface_t * ifc, lv_draw_buf_t * buf);

/**
 * `map_cb` for memory only the CPU uses: a view of the memory.
 */
lv_result_t lv_draw_buf_cpu_map(const lv_draw_buf_interface_t * ifc, lv_draw_buf_t * buf, const lv_area_t * area,
                                lv_draw_buf_access_t access, lv_draw_buf_mapping_t * mapping);

/**
 * `map_cb` for CPU memory that another bus master shares: a view of the memory, with the data cache
 * invalidated over the area.
 */
lv_result_t lv_draw_buf_shared_map(const lv_draw_buf_interface_t * ifc, lv_draw_buf_t * buf, const lv_area_t * area,
                                   lv_draw_buf_access_t access, lv_draw_buf_mapping_t * mapping);

/**
 * `unmap_cb` for CPU memory that another bus master shares: after WRITE or RW, cleans the data cache over the
 * mapped area.
 */
void lv_draw_buf_shared_unmap(const lv_draw_buf_interface_t * ifc, lv_draw_buf_mapping_t * mapping);

/**
 * `import_cb` for interfaces whose memory is CPU memory: wraps the memory in a buffer.
 */
lv_draw_buf_t * lv_draw_buf_cpu_import(const lv_draw_buf_interface_t * ifc, void * data, uint32_t data_size,
                                       uint32_t w, uint32_t h, lv_color_format_t cf, uint32_t stride,
                                       lv_draw_buf_import_flag_t flags);

/**
 * `import_unaligned_cb` for interfaces whose unit can't read memory of any layout: copies the memory into a
 * buffer from the interface's `alloc_image_cb`, the palette of an indexed format included. The buffer isn't
 * `imported`, so `free_cb` frees the copy.
 */
lv_draw_buf_t * lv_draw_buf_import_copy(const lv_draw_buf_interface_t * ifc, void * data, uint32_t data_size,
                                        uint32_t w, uint32_t h, lv_color_format_t cf, uint32_t stride,
                                        lv_draw_buf_import_flag_t flags);

/**
 * For given width, height, color format, and stride, calculate the size needed for a new draw buffer.
 * The result is rounded up to LV_DRAW_BUF_ALIGN so the allocated buffer length is a multiple of the
 * alignment boundary (required, for example, by the ESP32 PPA whose config structure wants the full
 * allocation size rather than the bytes actually in use).
 */
uint32_t lv_draw_buf_calculate_size(uint32_t w, uint32_t h, lv_color_format_t cf, uint32_t stride);

/**
 * Get the bytes the pixels of a draw buffer take as its header describes them: the palette of an indexed
 * format, `header.h` rows of `header.stride` bytes and the alpha plane of RGB565A8. Not rounded up.
 * @param draw_buf  pointer to a draw buffer
 * @return          the size in bytes
 */
uint32_t lv_draw_buf_get_content_size(const lv_draw_buf_t * draw_buf);

/**
 * Get a pixel's address in a buffer's memory, for interfaces whose memory has a CPU address.
 * Skips the palette of indexed formats.
 * @param data      start of the memory (the palette for indexed formats)
 * @param x         X coordinate
 * @param y         Y coordinate
 * @param stride    bytes between the start of two rows
 * @param cf        color format
 * @return          the byte holding the pixel
 */
uint8_t * lv_draw_buf_data_goto_xy(uint8_t * data, uint32_t x, uint32_t y, uint32_t stride, lv_color_format_t cf);

/**
 * Set the rows of an area to zero in memory with a CPU address. Leaves the palette alone.
 * @param data      the byte holding the area's first pixel, e.g. a mapping's `data`
 * @param stride    bytes between the start of two rows
 * @param cf        color format
 * @param w         width of the area in pixels
 * @param h         height of the area in pixels
 */
void lv_draw_buf_data_clear(uint8_t * data, uint32_t stride, lv_color_format_t cf, int32_t w, int32_t h);

/**
 * Copy the rows of an area between two memories with a CPU address, of the same color format.
 * Leaves the palette alone.
 * @param dest          the byte holding the destination area's first pixel, e.g. a mapping's `data`
 * @param dest_stride   bytes between the start of two rows of `dest`
 * @param src           the byte holding the source area's first pixel
 * @param src_stride    bytes between the start of two rows of `src`
 * @param cf            color format of both
 * @param w             width of the area in pixels
 * @param h             height of the area in pixels
 */
void lv_draw_buf_data_copy(uint8_t * dest, uint32_t dest_stride, const uint8_t * src, uint32_t src_stride,
                           lv_color_format_t cf, int32_t w, int32_t h);

/**
 * Clean the data cache over an area of a draw buffer (see `lv_dcache_clean()`).
 * @param draw_buf  the buffer
 * @param area      the area, clipped to the buffer @nullable. When NULL the whole buffer
 */
void lv_draw_buf_dcache_clean(const lv_draw_buf_t * draw_buf, const lv_area_t * area);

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
 * Invalidate the data cache over an area of a draw buffer (see `lv_dcache_invalidate()`).
 * @param draw_buf  the buffer
 * @param area      the area, clipped to the buffer @nullable. When NULL the whole buffer
 */
void lv_draw_buf_dcache_invalidate(lv_draw_buf_t * draw_buf, const lv_area_t * area);
/**********************
 *      MACROS
 **********************/

#ifdef __cplusplus
} /*extern "C"*/
#endif

#endif /*LV_DRAW_BUF_PRIVATE_H*/
