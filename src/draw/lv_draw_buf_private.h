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
#include "../misc/lv_area_private.h"

/*********************
 *      DEFINES
 *********************/

/**********************
 *      TYPEDEFS
 **********************/

/**
 * A draw buffer.
 * Only an interface creates a draw buffer. Do not declare one on the stack or as a static variable.
 * An interface can put this struct at the start of its own struct to add more data.
 */
struct _lv_draw_buf_t {
    lv_draw_buf_header_t header;            /**< Size, color format, stride and flags */
    const lv_draw_buf_interface_t * ifc;    /**< The interface that owns the buffer */
    uint32_t write_count;     /**< Changes after each WRITE or RW mapping and after each draw into the buffer */
    uint16_t map_count;       /**< Number of open mappings */
    uint16_t write_map_count; /**< Number of open WRITE and RW mappings */
    uint8_t imported : 1;     /**< 1: the caller of `lv_draw_buf_import()` owns the memory. LVGL does not free it */
    uint8_t read_only : 1;    /**< 1: the buffer was imported with `LV_DRAW_BUF_IMPORT_FLAG_READ_ONLY` */
    uint8_t is_cpu_buf : 1;   /**< 1: the buffer is a `lv_draw_buf_cpu_t`. Only `lv_draw_buf_cpu_init()` sets it */
};

/**
 * Allocate a draw buffer. LVGL sets the `ifc` of the new buffer.
 * @param ifc       pointer to the interface
 * @param w         width in pixels
 * @param h         height in pixels
 * @param cf        color format
 * @return          the new buffer, or NULL on failure
 */
typedef lv_draw_buf_t * (*lv_draw_buf_interface_alloc_cb_t)(const lv_draw_buf_interface_t * ifc, uint32_t w, uint32_t h,
                                                            lv_color_format_t cf);

/**
 * The functions that allocate, import and access draw buffers.
 * A draw unit supplies an interface for the memory that it uses. Each draw buffer keeps a pointer to its interface.
 * The interface must stay valid while its buffers exist.
 * A callback can be NULL. The description of each callback tells you the result.
 */
struct _lv_draw_buf_interface_t {
    /** Allocate a buffer for an image. NULL: `lv_draw_buf_create_image()` returns NULL */
    lv_draw_buf_interface_alloc_cb_t alloc_image_cb;

    /** Allocate a buffer for a glyph. NULL: `lv_draw_buf_create_glyph()` returns NULL */
    lv_draw_buf_interface_alloc_cb_t alloc_glyph_cb;

    /** Allocate a buffer for a layer. NULL: `lv_draw_buf_create_layer()` returns NULL */
    lv_draw_buf_interface_alloc_cb_t alloc_layer_cb;

    /** Allocate a buffer for a display. NULL: `lv_draw_buf_create_display()` returns NULL */
    lv_draw_buf_interface_alloc_cb_t alloc_display_cb;

    /**
     * Free a buffer of this interface. `lv_draw_buf_destroy()` calls it.
     * Free the struct and the memory. If `imported` is 1, free only the struct.
     * NULL: `lv_draw_buf_destroy()` does not free the buffer.
     * @param ifc       pointer to the interface
     * @param buf       the buffer to free
     */
    void (*free_cb)(const lv_draw_buf_interface_t * ifc, lv_draw_buf_t * buf);

    /**
     * Create a buffer that uses the memory of the caller. `lv_draw_buf_import()` calls it.
     * The stride and the address obey `stride_cb` and `align`. The memory can hold the palette and the pixel rows.
     * LVGL sets `ifc`, `imported` and `read_only` of the new buffer.
     * NULL: the interface cannot import writable memory. Read-only memory can still go to `import_unaligned_cb`.
     * @param ifc       pointer to the interface
     * @param data      the aligned start of the memory
     * @param data_size number of bytes from `data` to the end of the memory
     * @param w         width in pixels
     * @param h         height in pixels
     * @param cf        color format
     * @param stride    number of bytes between the start of two rows
     * @param flags     the flags from the caller of `lv_draw_buf_import()`
     * @return          the new buffer, or NULL on failure
     */
    lv_draw_buf_t * (*import_cb)(const lv_draw_buf_interface_t * ifc, void * data, uint32_t data_size,
                                 uint32_t w, uint32_t h, lv_color_format_t cf, uint32_t stride,
                                 lv_draw_buf_import_flag_t flags);

    /**
     * Get the smallest stride that the interface accepts for a width.
     * A larger stride is also correct if this callback returns it for the width that the larger stride can hold.
     * NULL: the stride is `LV_DRAW_BUF_STRIDE(w, cf)`.
     * @param ifc       pointer to the interface
     * @param w         width in pixels
     * @param cf        color format
     * @return          the stride in bytes
     */
    uint32_t (*stride_cb)(const lv_draw_buf_interface_t * ifc, uint32_t w, lv_color_format_t cf);

    /** Alignment of the memory address in bytes. 0: the alignment is `LV_DRAW_BUF_ALIGN` */
    uint32_t align;

    /**
     * Create a buffer from read-only memory that the interface cannot import with `import_cb`.
     * The stride and the address can have any alignment. The stride can hold `w` pixels.
     * The memory can hold the palette and the pixel rows.
     * Use the memory directly, or copy it to memory that the interface allocates.
     * Set `imported` to 1 if the buffer uses the memory directly. Set it to 0 if the buffer is a copy.
     * LVGL sets `ifc` and `read_only` of the new buffer.
     * NULL: `lv_draw_buf_import()` refuses this memory.
     * @param ifc       pointer to the interface
     * @param data      the start of the memory
     * @param data_size size of the memory in bytes
     * @param w         width in pixels
     * @param h         height in pixels
     * @param cf        color format
     * @param stride    number of bytes between the start of two rows
     * @param flags     the flags from the caller of `lv_draw_buf_import()`
     * @return          the new buffer, or NULL on failure
     */
    lv_draw_buf_t * (*import_unaligned_cb)(const lv_draw_buf_interface_t * ifc, void * data, uint32_t data_size,
                                           uint32_t w, uint32_t h, lv_color_format_t cf, uint32_t stride,
                                           lv_draw_buf_import_flag_t flags);

    /**
     * Give the CPU access to an area of a buffer. `lv_draw_buf_map()` calls it after `finish_cb`.
     * Set `data` and `stride` of the mapping. Set `palette` for an indexed format and `alpha` for RGB565A8.
     * `priv` is free for the interface to use. LVGL sets the other members after this callback.
     * NULL: the CPU cannot access the buffer, and `lv_draw_buf_map()` returns `LV_RESULT_INVALID`.
     * @param ifc       pointer to the interface
     * @param buf       the buffer to map
     * @param area      the area to map, in buffer coordinates. It is always inside the buffer
     * @param access    how the CPU uses the area
     * @param mapping   the mapping to fill. All its members are zero
     * @return          LV_RESULT_OK, or LV_RESULT_INVALID on failure
     */
    lv_result_t (*map_cb)(const lv_draw_buf_interface_t * ifc, lv_draw_buf_t * buf, const lv_area_t * area,
                          lv_draw_buf_access_t access, lv_draw_buf_mapping_t * mapping);

    /**
     * End the CPU access to an area. `lv_draw_buf_unmap()` calls it.
     * After WRITE or RW access, make sure that the draw unit can read the data that the CPU wrote.
     * NULL: no operation is necessary.
     * @param ifc       pointer to the interface
     * @param mapping   the mapping to end. All its members are still valid
     */
    void (*unmap_cb)(const lv_draw_buf_interface_t * ifc, lv_draw_buf_mapping_t * mapping);

    /**
     * Wait until the CPU can access a buffer safely. `lv_draw_buf_map()` calls it before `map_cb`.
     * For READ access, wait for the draw unit to complete all its writes to the buffer.
     * For WRITE or RW access, wait for the draw unit to complete all its reads and writes of the buffer.
     * NULL: the draw unit has no work in progress when a draw function returns.
     * @param ifc       pointer to the interface
     * @param buf       the buffer that the CPU will access
     * @param access    how the CPU will use the buffer
     * @note  It is also correct to wait for all the work of the draw unit.
     */
    void (*finish_cb)(const lv_draw_buf_interface_t * ifc, lv_draw_buf_t * buf, lv_draw_buf_access_t access);

    /**
     * Prepare a buffer for a new shape. The content can be lost.
     * `lv_draw_buf_reshape()` calls it only if the shape changes. LVGL updates the header after success.
     * NULL: LVGL accepts the new shape if the buffer is a `lv_draw_buf_cpu_t` and its `data_size` is sufficient.
     * @param ifc       pointer to the interface
     * @param buf       the buffer to change
     * @param cf        the new color format
     * @param w         the new width in pixels
     * @param h         the new height in pixels
     * @param stride    the new stride in bytes
     * @return          LV_RESULT_OK, or LV_RESULT_INVALID if the buffer cannot hold the new shape
     */
    lv_result_t (*reshape_cb)(const lv_draw_buf_interface_t * ifc, lv_draw_buf_t * buf, lv_color_format_t cf,
                              uint32_t w, uint32_t h, uint32_t stride);

    /**
     * Set an area of a buffer to zero. Do not change the palette. `lv_draw_buf_clear()` calls it.
     * LVGL updates `write_count` after success.
     * NULL: LVGL maps the area and the CPU clears it.
     * @param ifc       pointer to the interface
     * @param buf       the buffer to clear. It is never read-only
     * @param area      the area to clear, in buffer coordinates. It is always inside the buffer
     * @return          LV_RESULT_OK, or LV_RESULT_INVALID to let the CPU clear the area
     */
    lv_result_t (*clear_cb)(const lv_draw_buf_interface_t * ifc, lv_draw_buf_t * buf, const lv_area_t * area);

    /**
     * Copy an area from one buffer to another. `lv_draw_buf_copy()` calls it.
     * The two buffers use this interface and have the same color format. The two areas have the same size.
     * If `dest_area` is the full `dest` buffer, also copy the palette of an indexed format.
     * LVGL updates the `write_count` of `dest` after success.
     * NULL: LVGL maps the two areas and the CPU copies the data.
     * @param ifc       pointer to the interface
     * @param dest      the destination buffer. It is never read-only
     * @param dest_area the area to write, in `dest` coordinates. It is always inside the buffer
     * @param src       the source buffer
     * @param src_area  the area to read, in `src` coordinates. It is always inside the buffer
     * @return          LV_RESULT_OK, or LV_RESULT_INVALID to let the CPU copy the area
     */
    lv_result_t (*copy_cb)(const lv_draw_buf_interface_t * ifc, lv_draw_buf_t * dest, const lv_area_t * dest_area,
                           const lv_draw_buf_t * src, const lv_area_t * src_area);

    /** Data of the interface, for example its draw unit or its allocator. LVGL does not use it */
    void * ctx;
};

/**
 * A draw buffer in memory that the CPU can address.
 * An interface can put this struct at the start of its own struct to add more data.
 * Use `lv_draw_buf_cpu_get()` to get this type from a `lv_draw_buf_t`.
 */
typedef struct {
    lv_draw_buf_t base;       /**< The draw buffer. It must be the first member */
    uint32_t data_size;       /**< Number of bytes available from `data` */
    uint8_t * data;           /**< The aligned start of the memory: the palette of an indexed format, then the pixels */
    void * unaligned_data;    /**< The start of the memory before alignment */
} lv_draw_buf_cpu_t;

/**********************
 * GLOBAL PROTOTYPES
 **********************/

/**
 * The interface for memory that only the CPU reads and writes.
 * It does no data cache operations.
 */
extern const lv_draw_buf_interface_t lv_draw_buf_cpu_interface;

/**
 * Get a draw buffer as a `lv_draw_buf_cpu_t`.
 * @param draw_buf  pointer to a draw buffer of any interface @nullable. When NULL, it returns NULL
 * @return          the CPU buffer, or NULL if the draw buffer is not a `lv_draw_buf_cpu_t`
 */
lv_draw_buf_cpu_t * lv_draw_buf_cpu_get(const lv_draw_buf_t * draw_buf);

/**
 * Initialize a CPU buffer. Use this function in an interface that allocates its own `lv_draw_buf_cpu_t`.
 * @param cpu_buf   pointer to a CPU buffer. Set all its bytes to zero before this call
 * @param w         width in pixels
 * @param h         height in pixels
 * @param cf        color format
 * @param stride    number of bytes between the start of two rows
 * @param data      the aligned start of the memory
 * @param data_size number of bytes available from `data`
 * @note  This function sets `unaligned_data` to `data`. If the allocated address is different, set
 *        `unaligned_data` after this call.
 */
void lv_draw_buf_cpu_init(lv_draw_buf_cpu_t * cpu_buf, uint32_t w, uint32_t h, lv_color_format_t cf,
                          uint32_t stride, uint8_t * data, uint32_t data_size);

/**
 * Allocate a CPU buffer with the stride and the alignment of the interface.
 * Use this function as an `alloc_*_cb`. Use `lv_draw_buf_cpu_free()` as the `free_cb`.
 * @param ifc       pointer to the interface
 * @param w         width in pixels
 * @param h         height in pixels
 * @param cf        color format
 * @return          the new buffer, or NULL on failure
 * @note  This function does not set the `ifc` of the new buffer.
 */
lv_draw_buf_t * lv_draw_buf_cpu_alloc(const lv_draw_buf_interface_t * ifc, uint32_t w, uint32_t h,
                                      lv_color_format_t cf);

/**
 * Free a buffer from `lv_draw_buf_cpu_alloc()` or `lv_draw_buf_cpu_import()`.
 * If `imported` is 1, the memory stays with its owner. Use this function as a `free_cb`.
 * @param ifc       pointer to the interface
 * @param buf       the buffer to free. It must be a `lv_draw_buf_cpu_t`
 */
void lv_draw_buf_cpu_free(const lv_draw_buf_interface_t * ifc, lv_draw_buf_t * buf);

/**
 * Map an area of a CPU buffer with no data cache operations.
 * Use this function as a `map_cb` for memory that only the CPU uses.
 * @param ifc       pointer to the interface
 * @param buf       the buffer to map
 * @param area      the area to map, in buffer coordinates. It must be inside the buffer
 * @param access    how the CPU uses the area
 * @param mapping   the mapping to fill. Set all its bytes to zero before this call
 * @return          LV_RESULT_OK, or LV_RESULT_INVALID if the buffer is not a `lv_draw_buf_cpu_t`
 */
lv_result_t lv_draw_buf_cpu_map(const lv_draw_buf_interface_t * ifc, lv_draw_buf_t * buf, const lv_area_t * area,
                                lv_draw_buf_access_t access, lv_draw_buf_mapping_t * mapping);

/*
 * Shared memory model: the hardware of the draw unit and the CPU use the same memory.
 * - Use `lv_draw_buf_cpu_alloc()`, `lv_draw_buf_cpu_import()` and `lv_draw_buf_cpu_free()` for the buffers.
 * - Use `lv_draw_buf_shared_map()` and `lv_draw_buf_shared_unmap()` for the CPU access.
 * - If the hardware cannot read all layouts, use `lv_draw_buf_import_copy()` as the `import_unaligned_cb`.
 * - If a draw function returns before the hardware is done, set a `finish_cb` that waits for the hardware.
 *   Also wait for the hardware in the `free_cb`, before you free the memory.
 * - `clear_cb`, `copy_cb` and `reshape_cb` are not necessary.
 */

/**
 * Map an area of a CPU buffer that the hardware also uses. The CPU can then read the data that the hardware wrote.
 * This function invalidates the data cache for the area, but not for a read-only buffer.
 * Use this function as a `map_cb`, together with `lv_draw_buf_shared_unmap()`.
 * @param ifc       pointer to the interface
 * @param buf       the buffer to map
 * @param area      the area to map, in buffer coordinates. It must be inside the buffer
 * @param access    how the CPU uses the area
 * @param mapping   the mapping to fill. Set all its bytes to zero before this call
 * @return          LV_RESULT_OK, or LV_RESULT_INVALID if the buffer is not a `lv_draw_buf_cpu_t`
 */
lv_result_t lv_draw_buf_shared_map(const lv_draw_buf_interface_t * ifc, lv_draw_buf_t * buf, const lv_area_t * area,
                                   lv_draw_buf_access_t access, lv_draw_buf_mapping_t * mapping);

/**
 * End a mapping from `lv_draw_buf_shared_map()`. The hardware can then read the data that the CPU wrote.
 * This function cleans the data cache for the area after WRITE or RW access.
 * Use this function as an `unmap_cb`.
 * @param ifc       pointer to the interface
 * @param mapping   the mapping to end
 */
void lv_draw_buf_shared_unmap(const lv_draw_buf_interface_t * ifc, lv_draw_buf_mapping_t * mapping);

/**
 * Create a CPU buffer that uses the memory of the caller. Use this function as an `import_cb`.
 * @param ifc       pointer to the interface
 * @param data      the start of the memory
 * @param data_size size of the memory in bytes
 * @param w         width in pixels
 * @param h         height in pixels
 * @param cf        color format
 * @param stride    number of bytes between the start of two rows
 * @param flags     the flags from the caller of `lv_draw_buf_import()`
 * @return          the new buffer, or NULL on failure
 * @note  This function does not set `imported`. If you call it from an `import_unaligned_cb`, set `imported` to 1.
 */
lv_draw_buf_t * lv_draw_buf_cpu_import(const lv_draw_buf_interface_t * ifc, void * data, uint32_t data_size,
                                       uint32_t w, uint32_t h, lv_color_format_t cf, uint32_t stride,
                                       lv_draw_buf_import_flag_t flags);

/**
 * Create an image buffer of the interface and copy the memory into it. The copy includes the palette.
 * Use this function as an `import_unaligned_cb` if the draw unit cannot read all layouts.
 * @param ifc       pointer to the interface. It must have an `alloc_image_cb` and a `map_cb`
 * @param data      the start of the memory to copy
 * @param data_size size of the memory in bytes
 * @param w         width in pixels
 * @param h         height in pixels
 * @param cf        color format
 * @param stride    number of bytes between the start of two rows of `data`
 * @param flags     the flags from the caller of `lv_draw_buf_import()`
 * @return          the new buffer, or NULL on failure
 * @note  The new buffer does not use `data`. Its `imported` is 0.
 */
lv_draw_buf_t * lv_draw_buf_import_copy(const lv_draw_buf_interface_t * ifc, void * data, uint32_t data_size,
                                        uint32_t w, uint32_t h, lv_color_format_t cf, uint32_t stride,
                                        lv_draw_buf_import_flag_t flags);

/**
 * Calculate the memory size for a draw buffer. The size includes the palette of an indexed format and the
 * alpha plane of RGB565A8.
 * @param h         height in pixels
 * @param cf        color format
 * @param stride    number of bytes between the start of two rows, as the buffer's interface gives it
 *                  (see `lv_draw_buf_get_stride()`)
 * @return          the size in bytes, rounded up to a multiple of `LV_DRAW_BUF_ALIGN`
 */
uint32_t lv_draw_buf_calculate_size(uint32_t h, lv_color_format_t cf, uint32_t stride);

/**
 * Get the size of the content of a draw buffer. The size includes the palette of an indexed format and the
 * alpha plane of RGB565A8.
 * @param draw_buf  pointer to a draw buffer
 * @return          the size in bytes, not rounded up
 */
uint32_t lv_draw_buf_get_content_size(const lv_draw_buf_t * draw_buf);

/**
 * Get the address of a pixel in memory that the CPU can address.
 * @param data      the start of the memory. For an indexed format, this is the start of the palette
 * @param x         X coordinate of the pixel
 * @param y         Y coordinate of the pixel
 * @param stride    number of bytes between the start of two rows
 * @param cf        color format
 * @return          the address of the byte that contains the pixel
 * @note  Do not use this function with the `data` of a mapping. Use `lv_draw_buf_mapping_goto_xy()`.
 */
uint8_t * lv_draw_buf_data_goto_xy(uint8_t * data, uint32_t x, uint32_t y, uint32_t stride, lv_color_format_t cf);

/**
 * Set the pixels of an area to zero in memory that the CPU can address.
 * @param data      the address of the first pixel of the area, for example the `data` of a mapping
 * @param stride    number of bytes between the start of two rows
 * @param cf        color format
 * @param w         width of the area in pixels
 * @param h         height of the area in pixels
 * @note  This function does not clear the palette of an indexed format or the alpha plane of RGB565A8.
 */
void lv_draw_buf_data_clear(uint8_t * data, uint32_t stride, lv_color_format_t cf, int32_t w, int32_t h);

/**
 * Copy the pixels of an area in memory that the CPU can address. The source and the destination must not overlap.
 * @param dest          the address of the first pixel of the destination area, for example the `data` of a mapping
 * @param dest_stride   number of bytes between the start of two rows of `dest`
 * @param src           the address of the first pixel of the source area
 * @param src_stride    number of bytes between the start of two rows of `src`
 * @param cf            color format of the source and the destination
 * @param w             width of the area in pixels
 * @param h             height of the area in pixels
 * @note  This function does not copy the palette of an indexed format or the alpha plane of RGB565A8.
 */
void lv_draw_buf_data_copy(uint8_t * dest, uint32_t dest_stride, const uint8_t * src, uint32_t src_stride,
                           lv_color_format_t cf, int32_t w, int32_t h);

/**
 * Clean the data cache for an area of a draw buffer. The hardware can then read the data that the CPU wrote.
 * @param draw_buf  pointer to a draw buffer. If it is not a `lv_draw_buf_cpu_t`, this function does nothing
 * @param area      the area to clean, in buffer coordinates @nullable. When NULL the whole buffer is cleaned.
 *                  The part of the area outside the buffer is ignored
 */
void lv_draw_buf_dcache_clean(const lv_draw_buf_t * draw_buf, const lv_area_t * area);

/**
 * Invalidate the data cache for an area of a draw buffer. The CPU can then read the data that the hardware wrote.
 * @param draw_buf  pointer to a draw buffer. If it is not a `lv_draw_buf_cpu_t`, this function does nothing
 * @param area      the area to invalidate, in buffer coordinates @nullable. When NULL the whole buffer is
 *                  invalidated. The part of the area outside the buffer is ignored
 */
void lv_draw_buf_dcache_invalidate(lv_draw_buf_t * draw_buf, const lv_area_t * area);

static inline void lv_draw_buf_mapping_reset(lv_draw_buf_mapping_t * mapping)
{
    /* Explicit field stores avoid a byte-wise memset on embedded C libraries. */
    mapping->data = NULL;
    mapping->palette = NULL;
    mapping->alpha = NULL;
    mapping->stride = 0;
    mapping->area.x1 = mapping->area.y1 = mapping->area.x2 = mapping->area.y2 = 0;
    mapping->cf = LV_COLOR_FORMAT_UNKNOWN;
    mapping->buf = NULL;
    mapping->access = (lv_draw_buf_access_t)0;
    mapping->priv = NULL;
}

static inline lv_result_t lv_draw_buf_map_inline(lv_draw_buf_t * draw_buf, const lv_area_t * area,
                                                 lv_draw_buf_access_t access, lv_draw_buf_mapping_t * mapping)
{
    LV_CHECK_ARG(draw_buf != NULL, return LV_RESULT_INVALID);
    LV_CHECK_ARG(mapping != NULL, return LV_RESULT_INVALID);
    LV_PROFILER_DRAW_BEGIN;
    lv_draw_buf_mapping_reset(mapping);
    if(draw_buf->read_only && access != LV_DRAW_BUF_ACCESS_READ) {
        LV_PROFILER_DRAW_END;
        return LV_RESULT_INVALID;
    }

    lv_area_t full = {0, 0, draw_buf->header.w - 1, draw_buf->header.h - 1};
    if(!area) {
        area = &full;
    }
    else {
        LV_CHECK_ARG(lv_area_is_in(area, &full, 0), LV_PROFILER_DRAW_END; return LV_RESULT_INVALID);
    }

    const lv_draw_buf_interface_t * ifc = draw_buf->ifc;
    if(ifc->finish_cb) {
        ifc->finish_cb(ifc, draw_buf, access);
    }

    if(ifc->map_cb == NULL || ifc->map_cb(ifc, draw_buf, area, access, mapping) != LV_RESULT_OK) {
        lv_draw_buf_mapping_reset(mapping);
        LV_PROFILER_DRAW_END;
        return LV_RESULT_INVALID;
    }
    mapping->area = *area;
    mapping->access = access;
    mapping->buf = draw_buf;
    mapping->cf = (lv_color_format_t)draw_buf->header.cf;
    draw_buf->map_count++;
    if(mapping->access != LV_DRAW_BUF_ACCESS_READ) {
        draw_buf->write_map_count++;
    }
    LV_PROFILER_DRAW_END;
    return LV_RESULT_OK;
}

static inline void lv_draw_buf_unmap_inline(lv_draw_buf_mapping_t * mapping)
{
    LV_PROFILER_DRAW_BEGIN;
    if(!mapping || !mapping->buf) {
        LV_PROFILER_DRAW_END;
        return;
    }
    lv_draw_buf_t * draw_buf = mapping->buf;

    const lv_draw_buf_interface_t * ifc = draw_buf->ifc;
    if(ifc->unmap_cb) {
        ifc->unmap_cb(ifc, mapping);
    }

    if(mapping->access != LV_DRAW_BUF_ACCESS_READ) {
        draw_buf->write_count++;
        draw_buf->write_map_count--;
    }
    draw_buf->map_count--;
    lv_draw_buf_mapping_reset(mapping);
    LV_PROFILER_DRAW_END;
}

/**********************
 *      MACROS
 **********************/

#ifdef __cplusplus
} /*extern "C"*/
#endif

#endif /*LV_DRAW_BUF_PRIVATE_H*/
