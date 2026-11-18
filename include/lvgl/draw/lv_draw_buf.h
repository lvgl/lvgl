/** @file lv_draw_buf.h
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

/**********************
 *      TYPEDEFS
 **********************/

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

/** The header of a draw buffer. Now it is the same type as `lv_image_header_t`.
 *  This can change. Do not use the two types as one type.
 *  Keep `magic` in the first byte. `lv_image_src_get_type()` reads it to find the source type. */
typedef lv_image_header_t lv_draw_buf_header_t;

/**********************
 * GLOBAL PROTOTYPES
 **********************/

/**
 * Calculate the stride in bytes based on a width and color format
 * @param w                 the width in pixels
 * @param color_format      the color format
 * @return                  the stride in bytes
 */
uint32_t lv_draw_buf_width_to_stride(uint32_t w, lv_color_format_t color_format);

/**
 * Set an area of the buffer to zero. The part of the area outside the buffer is
 * ignored. Does nothing to a buffer imported read-only.
 * @param draw_buf          pointer to draw buffer
 * @param a                 the area to clear @nullable. When NULL the whole buffer is cleared
 */
void lv_draw_buf_clear(lv_draw_buf_t * draw_buf, const lv_area_t * a);


/**
 * Give the draw buffer a new shape. The content may be lost.
 * Return NULL if the buffer can't hold the new shape.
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
 * Destroy a draw buffer and free its memory. The memory of a buffer from `lv_draw_buf_import()` stays with the caller.
 *
 * @param draw_buf  the draw buffer to destroy @nullable
 */
void lv_draw_buf_destroy(lv_draw_buf_t * draw_buf);

/**
 * Get the interface that buffers are created from by default.
 * @return          the default interface
 */
const lv_draw_buf_interface_t * lv_draw_buf_get_default_interface(void);

/**
 * Get the interface of plain CPU memory, for data that only the CPU reads and writes. Draw units that need their
 * own memory don't draw into its buffers.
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
uint32_t lv_draw_buf_get_stride(const lv_draw_buf_interface_t * ifc, uint32_t w, lv_color_format_t cf);

/**
 * Get how many bytes to allocate with `lv_draw_buf_import()` at the stride of
 * `lv_draw_buf_get_stride()`. The pixels, the palette of indexed formats, and room to align
 * the start are all considered, so memory at any address is accepted.
 * @param ifc       the interface to import with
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
uint32_t lv_draw_buf_get_align(const lv_draw_buf_interface_t * ifc);

/**
 * Create a draw buffer that wraps memory the caller owns. LVGL never frees the memory, which must
 * outlive the buffer; `lv_draw_buf_destroy()` frees only the buffer.
 * An unaligned start of memory to write is moved up to `lv_draw_buf_get_align()`. Memory to write must have a
 * stride from `lv_draw_buf_get_stride()`.
 * Read-only memory (`LV_DRAW_BUF_IMPORT_FLAG_READ_ONLY`) can have any stride that holds `w` and start at any
 * address if the interface supports it, and the buffer may then be a copy of it.
 * @param ifc       the interface to import into, e.g. `lv_draw_buf_get_default_interface()`
 * @param data      the memory: the palette first for indexed formats, then the pixels
 * @param data_size size of the memory in bytes
 * @param w         width in pixels
 * @param h         height in pixels
 * @param cf        color format
 * @param stride    bytes between the start of two rows; `LV_STRIDE_AUTO` for `lv_draw_buf_get_stride()`
 * @param flags     options, e.g. `LV_DRAW_BUF_IMPORT_FLAG_READ_ONLY` for memory that's never written
 * @return          the new buffer, or NULL on failure
 */
lv_draw_buf_t * lv_draw_buf_import(const lv_draw_buf_interface_t * ifc, void * data, uint32_t data_size,
                                   uint32_t w, uint32_t h, lv_color_format_t cf, uint32_t stride,
                                   lv_draw_buf_import_flag_t flags);

/**
 * Copy an area from a buffer to another. When `dest_area` is the whole of `dest`, the palette of an indexed
 * format is copied too.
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
 * Return true if x and y exist in the draw buffer
 */
bool lv_draw_buf_is_position_valid(const lv_draw_buf_t * buf, uint32_t x, uint32_t y);

/**
 * Give the CPU access to an area of a draw buffer until `lv_draw_buf_unmap()` is called.
 * With `READ` or `RW` access the CPU sees the buffer's current content.
 * @param draw_buf  pointer to a draw buffer
 * @param area      the area to map, in buffer coordinates. It must lie inside the buffer. @nullable
 *                  When NULL the whole buffer is mapped
 * @param access    how the CPU uses the area. With `LV_DRAW_BUF_ACCESS_WRITE` every pixel of the area
 *                  must be written. A buffer imported read-only can only be mapped with READ
 * @param mapping   receives the view. It's empty (`data` is NULL) on failure
 * @return          LV_RESULT_OK, or LV_RESULT_INVALID on failure
 * @note  Use this function when the CPU must read or write the pixels of a draw buffer.
 * @note  The map will do any required operation to ensure the mapped data is coherent.
 * @note  Use `mapping->stride` or `lv_draw_buf_mapping_goto_xy()` to go to the next row.
 *    Do not use width * pixel size.
 * @note  Map only the area that you use. Use the smallest access that you need.
 * @note  Unmap immediately after the CPU access. LVGL must not draw into a mapped buffer.
 * @note  Mapped areas must not overlap if one of them has WRITE or RW access.
 */
lv_result_t lv_draw_buf_map(lv_draw_buf_t * draw_buf, const lv_area_t * area, lv_draw_buf_access_t access,
                            lv_draw_buf_mapping_t * mapping);

/**
 * End the CPU access started by `lv_draw_buf_map()`. After a WRITE or RW mapping, LVGL sees
 * what the CPU wrote. The mapping is empty afterwards.
 * @param mapping   pointer to a mapping. An empty mapping is ignored @nullable
 * @note  After unmap, do not use `data` again.
 * @note  Call this function before LVGL uses the buffer again.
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
const lv_draw_buf_header_t * lv_draw_buf_get_header(const lv_draw_buf_t * draw_buf);

/**
 * Convert the pixels of a draw buffer to the color format of another one.
 * The target format is `dest->header.cf`.
 * Supported conversions: RGB565 to RGB888.
 * @param dest  pointer to the destination draw buffer, it must have the same width and
 *              height as `src` and must not overlap it. Its stride and size must fit
 *              the pixels of its own color format, e.g. 3 bytes per pixel for RGB888
 * @param src   pointer to the source draw buffer
 * @return      LV_RESULT_OK: success; LV_RESULT_INVALID: the conversion is not supported
 *              or a buffer is too small for its width, height and stride
 */
lv_result_t lv_draw_buf_convert_format(lv_draw_buf_t * dest, const lv_draw_buf_t * src);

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
