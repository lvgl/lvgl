/**
 * @file lv_draw_opengles_private.h
 *
 */

#ifndef LV_DRAW_OPENGLES_PRIVATE_H
#define LV_DRAW_OPENGLES_PRIVATE_H

#ifdef __cplusplus
extern "C" {
#endif

/*********************
 *      INCLUDES
 *********************/

#include "lv_draw_opengles.h"

#if LV_USE_DRAW_OPENGLES

#include "../lv_draw_private.h"
#include "../lv_draw_buf_private.h"
#include "../../misc/cache/lv_cache.h"

/*********************
 *      DEFINES
 *********************/

/**********************
 *      TYPEDEFS
 **********************/

typedef struct {
    lv_draw_unit_t base_unit;
    lv_draw_buf_interface_t buf_ifc;
    lv_cache_t * texture_cache;
    unsigned int framebuffer;
    lv_draw_buf_t * render_draw_buf;
} lv_draw_opengles_unit_t;

/** A buffer of the OpenGL ES interface that is a texture OpenGL ES draws into: layers and displays. The rest are
 *  CPU memory, plain `lv_draw_buf_cpu_t` */
typedef struct {
    lv_draw_buf_t base;
    unsigned int texture;
    uint32_t texture_px_capacity;   /*Pixels of the texture when the buffer was created: it never grows*/
    bool owns_texture;              /*false: the texture was given by the application*/
} lv_draw_opengles_buf_t;

/**********************
 * GLOBAL PROTOTYPES
 **********************/

/** The OpenGL ES unit's draw callbacks */
extern const lv_draw_unit_draw_cbs_t lv_draw_opengles_draw_cbs;

/**
 * Set up the draw buffer interface of the OpenGL ES draw unit.
 * @param u     the OpenGL ES draw unit
 */
void lv_draw_buf_opengles_init_interface(lv_draw_opengles_unit_t * u);

/**
 * Create a texture buffer: a buffer without a texture yet. The caller sets `texture`, `texture_px_capacity`,
 * `owns_texture` and `base.ifc`.
 * @param w         width in pixels
 * @param h         height in pixels
 * @param cf        color format, one of `lv_draw_buf_opengles_cf_is_texture_readable()`
 * @param stride    stride in bytes
 * @return          the buffer, or NULL on failure
 */
lv_draw_opengles_buf_t * lv_draw_buf_opengles_create_texture(uint32_t w, uint32_t h, lv_color_format_t cf,
                                                             uint32_t stride);

/**
 * Tell if a texture buffer can be made for a color format: the format can be read back from the texture.
 * @param cf    color format
 * @return      true: it can
 */
bool lv_draw_buf_opengles_cf_is_texture_readable(lv_color_format_t cf);

/**
 * Get the framebuffer the unit draws into a texture with, made on first use.
 * @param u     the OpenGL ES draw unit
 * @return      the framebuffer object
 */
unsigned int lv_draw_opengles_get_framebuffer(lv_draw_opengles_unit_t * u);

/**
 * Create a texture.
 * @param w     width in pixels
 * @param h     height in pixels
 * @param data  `w` x `h` RGBA8888 pixels, or NULL for a texture without content
 * @return      the texture
 */
unsigned int lv_draw_opengles_create_texture(int32_t w, int32_t h, const void * data);

/**********************
 *      MACROS
 **********************/

#endif /*LV_USE_DRAW_OPENGLES*/

#ifdef __cplusplus
} /*extern "C"*/
#endif

#endif /*LV_DRAW_OPENGLES_PRIVATE_H*/
