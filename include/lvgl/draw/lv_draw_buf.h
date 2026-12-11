/**
 * @file lv_draw_buf.h
 *
 */

#ifndef LV_DRAW_BUF_H
#define LV_DRAW_BUF_H

#ifdef __cplusplus
extern "C" {
#endif

/*********************
 *      INCLUDES
 *********************/
#include "../lv_types.h"
#include "../core/lv_area.h"
#include "lv_color.h"
#include "../stdlib/lv_string.h"
#include "lv_image_dsc.h"

/*********************
 *      DEFINES
 *********************/

/** Use this value to let LVGL calculate stride automatically */
#define LV_STRIDE_AUTO 0
LV_EXPORT_CONST_INT(LV_STRIDE_AUTO);

/**
 * Stride alignment for draw buffers.
 * It may vary between different color formats and hardware.
 * Refine it to suit your needs.
 */

#define LV_DRAW_BUF_STRIDE(w, cf) \
    LV_ROUND_UP(((w) * LV_COLOR_FORMAT_GET_BPP(cf) + 7) / 8, LV_DRAW_BUF_STRIDE_ALIGN)

/** Allocate a slightly larger buffer, so we can adjust the start address to meet alignment */
#define LV_DRAW_BUF_SIZE(w, h, cf) \
    (LV_DRAW_BUF_STRIDE(w, cf) * (h) + LV_DRAW_BUF_ALIGN + \
     LV_COLOR_INDEXED_PALETTE_SIZE(cf) * sizeof(lv_color32_t))

/**
 * Define a static draw buffer with the given width, height, and color format.
 * Stride alignment is set to LV_DRAW_BUF_STRIDE_ALIGN.
 *
 * For platform that needs special buffer alignment, call LV_DRAW_BUF_INIT_STATIC.
 */
#define LV_DRAW_BUF_DEFINE_STATIC(name, _w, _h, _cf) \
    static LV_ATTRIBUTE_MEM_ALIGN uint8_t buf_##name[LV_DRAW_BUF_SIZE(_w, _h, _cf)]; \
    static lv_draw_buf_t name = { \
                                  .header = { \
                                              .magic = LV_IMAGE_HEADER_MAGIC, \
                                              .cf = (_cf), \
                                              .flags = LV_IMAGE_FLAGS_MODIFIABLE, \
                                              .w = (_w), \
                                              .h = (_h), \
                                              .stride = LV_DRAW_BUF_STRIDE(_w, _cf), \
                                              .reserved_2 = 0, \
                                            }, \
                                  .data_size = sizeof(buf_##name), \
                                  .data = buf_##name, \
                                  .unaligned_data = buf_##name, \
                                }

#define LV_DRAW_BUF_INIT_STATIC(name) \
    do { \
        lv_image_header_t * header = &name.header; \
        lv_draw_buf_init(&name, header->w, header->h, (lv_color_format_t)header->cf, header->stride, buf_##name, sizeof(buf_##name)); \
        lv_draw_buf_set_flag(&name, LV_IMAGE_FLAGS_MODIFIABLE); \
    } while(0)

/**********************
 *      TYPEDEFS
 **********************/

typedef void * (*lv_draw_buf_malloc_cb_t)(size_t size, lv_color_format_t color_format);

typedef void (*lv_draw_buf_free_cb_t)(void * draw_buf);

typedef void (*lv_draw_buf_copy_cb_t)(lv_draw_buf_t * dest, const lv_area_t * dest_area,
                                      const lv_draw_buf_t * src, const lv_area_t * src_area);

typedef void * (*lv_draw_buf_align_cb_t)(void * buf, lv_color_format_t color_format);

typedef void (*lv_draw_buf_cache_operation_cb_t)(const lv_draw_buf_t * draw_buf, const lv_area_t * area);

typedef uint32_t (*lv_draw_buf_width_to_stride_cb_t)(uint32_t w, lv_color_format_t color_format);

typedef void (*lv_draw_buf_clear_cb_t)(lv_draw_buf_t * draw_buf, const lv_area_t * a, lv_layer_t * layer);

struct _lv_draw_buf_t {
    lv_image_header_t header;
    uint32_t data_size;       /**< Total buf size in bytes */
    uint8_t * data;
    void * unaligned_data;    /**< Unaligned address of `data`, used internally by lvgl */
    const lv_draw_buf_handlers_t * handlers; /**< draw buffer alloc/free ops. */
    uint32_t write_count;     /**< Changes after each write mapping and each draw into the buffer.
                               *   Used internally by lvgl */
    const lv_draw_buf_interface_t * ifc;    /**< Who owns the memory and how to map it. Used internally by lvgl */
    uint16_t map_count;       /**< Live mappings. Used internally by lvgl */
    uint16_t write_map_count; /**< Live WRITE and RW mappings. Used internally by lvgl */
    uint8_t imported : 1;     /**< Wraps memory from `lv_draw_buf_import()`, which LVGL never frees.
                               *   Used internally by lvgl */
    uint8_t read_only : 1;    /**< Imported with `LV_DRAW_BUF_IMPORT_FLAG_READ_ONLY`. Used internally by lvgl */
};

/** How the CPU uses a mapped area of a draw buffer */
typedef enum {
    LV_DRAW_BUF_ACCESS_READ  = 0x01,    /**< The CPU only reads the area */
    LV_DRAW_BUF_ACCESS_WRITE = 0x02,    /**< The CPU writes every pixel of the area and doesn't read it */
    LV_DRAW_BUF_ACCESS_RW    = 0x03,    /**< The CPU reads and writes the area */
} lv_draw_buf_access_t;

/** Options of `lv_draw_buf_import()` */
typedef enum {
    LV_DRAW_BUF_IMPORT_FLAG_NONE      = 0x00,
    LV_DRAW_BUF_IMPORT_FLAG_READ_ONLY = 0x01,   /**< The memory is never written (e.g. it's in flash) */
} lv_draw_buf_import_flag_t;

/** A CPU view of an area of a draw buffer, valid until `lv_draw_buf_unmap()` */
typedef struct {
    uint8_t * data;               /**< The byte holding the first pixel of `area`. NULL in an empty mapping */
    lv_color32_t * palette;       /**< The palette of an indexed format, NULL for other formats.
                                   *   Same access as the pixels: a WRITE mapping writes it too */
    uint8_t * alpha;              /**< RGB565A8: the alpha byte of the first pixel of `area`, rows `stride / 2`
                                   *   bytes apart. NULL for other formats. Same access as the pixels */
    uint32_t stride;              /**< Bytes between the start of two rows */
    lv_area_t area;               /**< The mapped area, in buffer coordinates */
    lv_color_format_t cf;         /**< Color format of the pixels */

    /* Used internally by lvgl */
    lv_draw_buf_t * buf;
    lv_draw_buf_access_t access;
    void * priv;
} lv_draw_buf_mapping_t;

/**********************
 * GLOBAL PROTOTYPES
 **********************/

/**
 * Initialize the draw buffer with the default handlers.
 *
 * @param handlers  the draw buffer handlers to set
 */
void lv_draw_buf_init_with_default_handlers(lv_draw_buf_handlers_t * handlers);

/**
 * Initialize the draw buffer with given handlers.
 *
 * @param handlers             the draw buffer handlers to set
 * @param buf_malloc_cb        the callback to allocate memory for the buffer
 * @param buf_free_cb          the callback to free memory of the buffer
 * @param buf_copy_cb          the callback to copy a draw buffer to an other
 * @param align_pointer_cb     the callback to align the buffer
 * @param invalidate_cache_cb  the callback to invalidate the cache of the buffer
 * @param flush_cache_cb       the callback to flush buffer
 * @param width_to_stride_cb   the callback to calculate the stride based on the width and color format
 */
void lv_draw_buf_handlers_init(lv_draw_buf_handlers_t * handlers,
                               lv_draw_buf_malloc_cb_t buf_malloc_cb,
                               lv_draw_buf_free_cb_t buf_free_cb,
                               lv_draw_buf_copy_cb_t buf_copy_cb,
                               lv_draw_buf_align_cb_t align_pointer_cb,
                               lv_draw_buf_cache_operation_cb_t invalidate_cache_cb,
                               lv_draw_buf_cache_operation_cb_t flush_cache_cb,
                               lv_draw_buf_width_to_stride_cb_t width_to_stride_cb);

/**
 * Get the struct which holds the callbacks for draw buf management.
 * Custom callback can be set on the returned value
 * @return                  pointer to the struct of handlers
 */
lv_draw_buf_handlers_t * lv_draw_buf_get_handlers(void);
lv_draw_buf_handlers_t * lv_draw_buf_get_font_handlers(void);
lv_draw_buf_handlers_t * lv_draw_buf_get_image_handlers(void);


/**
 * Align the address of a buffer. The buffer needs to be large enough for the real data after alignment
 * @param buf           the data to align
 * @param color_format  the color format of the buffer
 * @return              the aligned buffer
 */
void * lv_draw_buf_align(void * buf, lv_color_format_t color_format);

/**
 * Align the address of a buffer with custom draw buffer handlers.
 * The buffer needs to be large enough for the real data after alignment
 * @param handlers      the draw buffer handlers
 * @param buf           the data to align
 * @param color_format  the color format of the buffer
 * @return              the aligned buffer
 */
void * lv_draw_buf_align_ex(const lv_draw_buf_handlers_t * handlers, void * buf, lv_color_format_t color_format);

/**
 * Invalidate the cache of the buffer
 * @param draw_buf     the draw buffer needs to be invalidated
 * @param area         the area to invalidate in the buffer. @nullable
 *                     When NULL the whole draw buffer address range is invalidated
 */
void lv_draw_buf_invalidate_cache(const lv_draw_buf_t * draw_buf, const lv_area_t * area);

/**
 * Flush the cache of the buffer
 * @param draw_buf     the draw buffer needs to be flushed
 * @param area         the area to flush in the buffer. @nullable
 *                     When NULL the whole draw buffer address range is flushed
 */
void lv_draw_buf_flush_cache(const lv_draw_buf_t * draw_buf, const lv_area_t * area);

/**
 * Calculate the stride in bytes based on a width and color format
 * @param w                 the width in pixels
 * @param color_format      the color format
 * @return                  the stride in bytes
 */
uint32_t lv_draw_buf_width_to_stride(uint32_t w, lv_color_format_t color_format);

/**
 * Calculate the stride in bytes based on a width and color format
 * @param handlers          the draw buffer handlers
 * @param w                 the width in pixels
 * @param color_format      the color format
 * @return                  the stride in bytes
 */
uint32_t lv_draw_buf_width_to_stride_ex(const lv_draw_buf_handlers_t * handlers, uint32_t w,
                                        lv_color_format_t color_format);

/**
 * Set an area of the buffer to zero, through the buffer's interface. The part of the area outside the buffer is
 * ignored. Does nothing to a buffer imported read-only.
 * @param draw_buf          pointer to draw buffer
 * @param a                 the area to clear @nullable. When NULL the whole buffer is cleared
 */
void lv_draw_buf_clear(lv_draw_buf_t * draw_buf, const lv_area_t * a);


/**
 * Note: Eventually, lv_draw_buf_malloc/free will be kept as private.
 *       For now, we use `create` to distinguish with malloc.
 *
 * Create an draw buf by allocating struct for `lv_draw_buf_t` and allocating a buffer for it
 * that meets specified requirements.
 *
 * @param w         the buffer width in pixels
 * @param h         the buffer height in pixels
 * @param cf        the color format for image
 * @param stride    the stride in bytes for image. Use 0 for automatic calculation based on
 *                  w, cf, and global stride alignment configuration.
 */
lv_draw_buf_t * lv_draw_buf_create(uint32_t w, uint32_t h, lv_color_format_t cf, uint32_t stride);

/**
 * Note: Eventually, lv_draw_buf_malloc/free will be kept as private.
 *       For now, we use `create` to distinguish with malloc.
 *
 * Create an draw buf by allocating struct for `lv_draw_buf_t` and allocating a buffer for it
 * that meets specified requirements.
 *
 * @param handlers  the draw buffer handlers
 * @param w         the buffer width in pixels
 * @param h         the buffer height in pixels
 * @param cf        the color format for image
 * @param stride    the stride in bytes for image. Use 0 for automatic calculation based on
 *                  w, cf, and global stride alignment configuration.
 */
lv_draw_buf_t * lv_draw_buf_create_ex(const lv_draw_buf_handlers_t * handlers, uint32_t w, uint32_t h,
                                      lv_color_format_t cf, uint32_t stride);

/**
 * Duplicate a draw buf with same image size, stride and color format. Copy the image data too.
 * @param draw_buf  the draw buf to duplicate
 * @return          the duplicated draw buf on success, NULL if failed
 */
lv_draw_buf_t * lv_draw_buf_dup(const lv_draw_buf_t * draw_buf);

/**
 * Duplicate a draw buf with same image size, stride and color format. Copy the image data too.
 * @param handlers  the draw buffer handlers
 * @param draw_buf  the draw buf to duplicate
 * @return          the duplicated draw buf on success, NULL if failed
 */
lv_draw_buf_t * lv_draw_buf_dup_ex(const lv_draw_buf_handlers_t * handlers, const lv_draw_buf_t * draw_buf);

/**
 * Initialize a draw buf with the given buffer and parameters. Clear draw buffer flag to zero.
 * @param draw_buf  the draw buf to initialize
 * @param w         the buffer width in pixels
 * @param h         the buffer height in pixels
 * @param cf        the color format
 * @param stride    the stride in bytes. Use 0 for automatic calculation
 * @param data      the buffer used for drawing. Unaligned `data` will be aligned internally
 *                  Might be NULL as long as width and height are 0
 * @param data_size the size of the buffer in bytes
 * @return          return LV_RESULT_OK on success, LV_RESULT_INVALID otherwise
 */
lv_result_t lv_draw_buf_init(lv_draw_buf_t * draw_buf, uint32_t w, uint32_t h, lv_color_format_t cf, uint32_t stride,
                             void * data, uint32_t data_size);

/**
 * Keep using the existing memory, reshape the draw buffer to the given width and height.
 * Return NULL if data_size is smaller than the required size.
 * Reshaping to the current shape always succeeds.
 * @param draw_buf  pointer to a draw buffer @nullable. When NULL, it returns NULL
 * @param cf        the new color format, use 0 or LV_COLOR_FORMAT_UNKNOWN to keep using the original color format.
 * @param w         the new width in pixels
 * @param h         the new height in pixels
 * @param stride    the stride in bytes for image. Use 0 for automatic calculation.
 */
lv_draw_buf_t * lv_draw_buf_reshape(lv_draw_buf_t * draw_buf, lv_color_format_t cf, uint32_t w, uint32_t h,
                                    uint32_t stride);

/**
 * Destroy a draw buf: free its memory and the lv_draw_buf_t struct through the interface it was
 * created from. Of a buffer from `lv_draw_buf_import()` only the struct is freed, never the imported memory.
 * Other buffers not marked LV_IMAGE_FLAGS_ALLOCATED (e.g. from `lv_draw_buf_init()`) are ignored.
 *
 * @param draw_buf  the draw buffer to destroy @nullable
 */
void lv_draw_buf_destroy(lv_draw_buf_t * draw_buf);

/**
 * Get the interface buffers are created from by default: the one of the main draw unit, the unit created last.
 * @return          the default interface
 */
const lv_draw_buf_interface_t * lv_draw_buf_get_default_interface(void);

/**
 * Get the interface of plain CPU memory, which no draw unit other than software reads or writes.
 * @return          the CPU interface
 */
const lv_draw_buf_interface_t * lv_draw_buf_get_cpu_interface(void);

/**
 * Create a draw buffer for an image (decoded images, canvas and other widget buffers).
 * @param ifc       the interface to allocate from, e.g. `lv_draw_buf_get_default_interface()`
 * @param w         width in pixels
 * @param h         height in pixels
 * @param cf        color format
 * @return          the new buffer, or NULL on failure or if `ifc` can't allocate images
 */
lv_draw_buf_t * lv_draw_buf_create_image(const lv_draw_buf_interface_t * ifc, uint32_t w, uint32_t h,
                                         lv_color_format_t cf);

/**
 * Create a draw buffer for a glyph (rasterized letters).
 * @param ifc       the interface to allocate from, e.g. `lv_draw_buf_get_default_interface()`
 * @param w         width in pixels
 * @param h         height in pixels
 * @param cf        color format
 * @return          the new buffer, or NULL on failure or if `ifc` can't allocate glyphs
 */
lv_draw_buf_t * lv_draw_buf_create_glyph(const lv_draw_buf_interface_t * ifc, uint32_t w, uint32_t h,
                                         lv_color_format_t cf);

/**
 * Create a draw buffer for a layer (a draw target other than the display).
 * @param ifc       the interface to allocate from, e.g. `lv_draw_buf_get_default_interface()`
 * @param w         width in pixels
 * @param h         height in pixels
 * @param cf        color format
 * @return          the new buffer, or NULL on failure or if `ifc` can't allocate layers
 */
lv_draw_buf_t * lv_draw_buf_create_layer(const lv_draw_buf_interface_t * ifc, uint32_t w, uint32_t h,
                                         lv_color_format_t cf);

/**
 * Create a draw buffer for a display to render into.
 * @param ifc       the interface to allocate from, e.g. `lv_draw_buf_get_default_interface()`
 * @param w         width in pixels
 * @param h         height in pixels
 * @param cf        color format
 * @return          the new buffer, or NULL on failure or if `ifc` can't allocate display buffers
 */
lv_draw_buf_t * lv_draw_buf_create_display(const lv_draw_buf_interface_t * ifc, uint32_t w, uint32_t h,
                                           lv_color_format_t cf);

/**
 * Get the smallest stride that memory for `lv_draw_buf_import()` can have. A larger stride is accepted when
 * it's the stride this function returns for the width the larger stride holds.
 * @param ifc       the interface to import into
 * @param w         width in pixels
 * @param cf        color format
 * @return          the stride in bytes
 */
uint32_t lv_draw_buf_get_import_stride(const lv_draw_buf_interface_t * ifc, uint32_t w, lv_color_format_t cf);

/**
 * Get how many bytes to allocate for memory to import with `lv_draw_buf_import()` at the stride of
 * `lv_draw_buf_get_import_stride()`: the pixels, the palette of indexed formats, and room to align
 * the start, so memory at any address is accepted.
 * @param ifc       the interface to import into
 * @param w         width in pixels
 * @param h         height in pixels
 * @param cf        color format
 * @return          the size in bytes
 */
uint32_t lv_draw_buf_get_import_size(const lv_draw_buf_interface_t * ifc, uint32_t w, uint32_t h,
                                     lv_color_format_t cf);

/**
 * Get the address alignment of imported memory. `lv_draw_buf_import()` moves an unaligned start up to it.
 * @param ifc       the interface to import into
 * @return          the alignment in bytes
 */
uint32_t lv_draw_buf_get_import_align(const lv_draw_buf_interface_t * ifc);

/**
 * Create a draw buffer that wraps memory the caller owns. LVGL never frees the memory, which must
 * outlive the buffer; `lv_draw_buf_destroy()` frees only the buffer.
 * Memory to write: an unaligned start is moved up to `lv_draw_buf_get_import_align()`, and memory that doesn't
 * fit the interface is rejected.
 * Read-only memory (`LV_DRAW_BUF_IMPORT_FLAG_READ_ONLY`) holds pixels already, so its start is never moved.
 * Memory that fits the interface is wrapped. Other memory, any stride that holds `w` at any address, is
 * accepted only if the interface supports it, and may be copied.
 * @param ifc       the interface to import into, e.g. `lv_draw_buf_get_default_interface()`
 * @param data      the memory: the palette first for indexed formats, then the pixels
 * @param data_size size of the memory in bytes
 * @param w         width in pixels
 * @param h         height in pixels
 * @param cf        color format
 * @param stride    bytes between the start of two rows; `LV_STRIDE_AUTO` for `lv_draw_buf_get_import_stride()`
 * @param flags     options, e.g. `LV_DRAW_BUF_IMPORT_FLAG_READ_ONLY` for memory that's never written
 * @return          the new buffer, or NULL if `ifc` can't import, or the memory doesn't fit: the stride is
 *                  below `lv_draw_buf_get_import_stride()` or isn't a stride it returns, or after
 *                  aligning the start fewer than `stride * h` bytes (plus the palette) are left.
 *                  Read-only memory that doesn't fit: NULL if the interface doesn't support it, the stride
 *                  doesn't hold `w`, or `data_size` is below `stride * h` (plus the palette)
 */
lv_draw_buf_t * lv_draw_buf_import(const lv_draw_buf_interface_t * ifc, void * data, uint32_t data_size,
                                   uint32_t w, uint32_t h, lv_color_format_t cf, uint32_t stride,
                                   lv_draw_buf_import_flag_t flags);

/**
 * Copy an area from a buffer to another. Between buffers of the same interface the interface may copy it
 * (e.g. a GPU blit), otherwise both buffers are mapped and the rows copied. When `dest_area` is the whole of
 * `dest`, the palette of an indexed format is copied too.
 * Nothing is copied when the color formats differ, the areas differ in size or don't lie inside their
 * buffers, or `dest` was imported read-only.
 * @param dest      pointer to the destination draw buffer
 * @param dest_area the area to write in the destination buffer. @nullable
 *                  When NULL, the whole buffer
 * @param src       pointer to the source draw buffer
 * @param src_area  the area to read from the source buffer. @nullable
 *                  When NULL, the whole buffer
 */
void lv_draw_buf_copy(lv_draw_buf_t * dest, const lv_area_t * dest_area,
                      const lv_draw_buf_t * src, const lv_area_t * src_area);

/**
 * Return pointer to the buffer at the given coordinates
 */
void * lv_draw_buf_goto_xy(const lv_draw_buf_t * buf, uint32_t x, uint32_t y);

/**
 * Return true if x and y exist in the draw buffer
 */
bool lv_draw_buf_is_position_valid(const lv_draw_buf_t * buf, uint32_t x, uint32_t y);

/**
 * Give the CPU access to an area of a draw buffer until `lv_draw_buf_unmap()`.
 * With READ or RW access the CPU sees the buffer's current content.
 * @param draw_buf  pointer to a draw buffer
 * @param area      the area to map, in buffer coordinates. It must lie inside the buffer. @nullable
 *                  When NULL the whole buffer is mapped
 * @param access    how the CPU uses the area. With `LV_DRAW_BUF_ACCESS_WRITE` every pixel of the area
 *                  must be written
 * @param mapping   receives the view. It's empty (`data` is NULL) on failure
 * @return          LV_RESULT_OK, or LV_RESULT_INVALID if the area doesn't lie inside the buffer, or the
 *                  access is WRITE or RW and the buffer was imported read-only
 */
lv_result_t lv_draw_buf_map(lv_draw_buf_t * draw_buf, const lv_area_t * area, lv_draw_buf_access_t access,
                            lv_draw_buf_mapping_t * mapping);

/**
 * End the CPU access started by `lv_draw_buf_map()`. After a WRITE or RW mapping, LVGL sees
 * what the CPU wrote. The mapping is empty afterwards.
 * @param mapping   pointer to a mapping. An empty mapping is ignored
 */
void lv_draw_buf_unmap(lv_draw_buf_mapping_t * mapping);

/**
 * Get a pixel's address in a mapping.
 * @param mapping   pointer to a mapping
 * @param x         X coordinate in the buffer
 * @param y         Y coordinate in the buffer
 * @return          the byte holding the pixel, or NULL if the pixel is outside the mapped area
 */
void * lv_draw_buf_mapping_goto_xy(const lv_draw_buf_mapping_t * mapping, int32_t x, int32_t y);

/**
 * Adjust the stride of a draw buf in place.
 * @param src       pointer to a draw buffer
 * @param stride    the new stride in bytes for image. Use LV_STRIDE_AUTO for automatic calculation.
 * @return          LV_RESULT_OK: success or LV_RESULT_INVALID: failed
 */
lv_result_t lv_draw_buf_adjust_stride(lv_draw_buf_t * src, uint32_t stride);

/**
 * Premultiply draw buffer color with alpha channel.
 * If it's already premultiplied, return directly.
 * Only color formats with alpha channel will be processed.
 *
 * @return LV_RESULT_OK: premultiply success
 */
lv_result_t lv_draw_buf_premultiply(lv_draw_buf_t * draw_buf);


/**
 * Get the header of a draw buffer: size, color format, stride and flags
 * @param draw_buf  pointer to a draw buffer
 * @return          the header, NULL if `draw_buf` is NULL
 */
const lv_image_header_t * lv_draw_buf_get_header(const lv_draw_buf_t * draw_buf);

/**
 * Check if a draw buffer has a given flag.
 * @param draw_buf  pointer to a draw buffer
 * @param flag      the flag to check
 * @return true: the flag is set, false: the flag is not set
 */
bool lv_draw_buf_has_flag(const lv_draw_buf_t * draw_buf, lv_image_flags_t flag);

/**
 * Set a flag to a draw buffer.
 * @param draw_buf  pointer to a draw buffer
 * @param flag      the flag to set
 */
void lv_draw_buf_set_flag(lv_draw_buf_t * draw_buf, lv_image_flags_t flag);

/**
 * Clear a flag from a draw buffer.
 * @param draw_buf  pointer to a draw buffer
 * @param flag      the flag to clear
 */
void lv_draw_buf_clear_flag(lv_draw_buf_t * draw_buf, lv_image_flags_t flag);

/**
 * As of now, draw buf share same definition as `lv_image_dsc_t`.
 * And is interchangeable with `lv_image_dsc_t`.
 */

lv_result_t lv_draw_buf_from_image(lv_draw_buf_t * buf, const lv_image_dsc_t * img);

void lv_draw_buf_to_image(const lv_draw_buf_t * buf, lv_image_dsc_t * img);

/**
 * Set the palette color of an indexed image. Valid only for `LV_COLOR_FORMAT_I1/2/4/8`
 * @param draw_buf pointer to an image descriptor
 * @param index the palette color to set:
 *   - for `LV_COLOR_FORMAT_I1`: 0..1
 *   - for `LV_COLOR_FORMAT_I2`: 0..3
 *   - for `LV_COLOR_FORMAT_I4`: 0..15
 *   - for `LV_COLOR_FORMAT_I8`: 0..255
 * @param color the color to set in lv_color32_t format
 */
void lv_draw_buf_set_palette(lv_draw_buf_t * draw_buf, uint8_t index, lv_color32_t color);

/**********************
 *      MACROS
 **********************/

#ifdef __cplusplus
} /*extern "C"*/
#endif

#endif /*LV_DRAW_BUF_H*/
