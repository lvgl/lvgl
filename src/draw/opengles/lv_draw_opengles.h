/**
 * @file lv_draw_opengles.h
 *
 */

#ifndef LV_DRAW_OPENGLES_H
#define LV_DRAW_OPENGLES_H

#ifdef __cplusplus
extern "C" {
#endif

/*********************
 *      INCLUDES
 *********************/

#include "../../lvgl_public.h"
#if LV_USE_DRAW_OPENGLES


/*********************
 *      DEFINES
 *********************/

/**********************
 *      TYPEDEFS
 **********************/

/**********************
 * GLOBAL PROTOTYPES
 **********************/

void lv_draw_opengles_init(void);
void lv_draw_opengles_deinit(void);

/**
 * Clear a region of the GPU texture that backs the given layer.
 * Needed because `lv_draw_buf_clear` operates on the CPU draw buffer,
 * which is only a dummy placeholder when the layer is rendered to a
 * GL texture. Without this, a transparent screen background leaves
 * stale pixels on the texture between frames.
 *
 * @param layer layer whose backing texture must be cleared
 * @param area  area (in layer/screen coordinates) to clear
 */
void lv_draw_opengles_clear_layer_area(lv_layer_t * layer, const lv_area_t * area);

const lv_draw_buf_handlers_t * lv_draw_opengles_get_draw_buf_handlers(void);

/**
 * Create a draw buffer that OpenGL ES draws into an existing texture.
 * The texture has to be RGBA, `w` x `h` pixels, and stay valid until the buffer is destroyed.
 * Destroying the buffer doesn't delete the texture.
 * @param texture   the OpenGL texture
 * @param w         width of the texture in pixels
 * @param h         height of the texture in pixels
 * @param cf        color format of the buffer
 * @return          the draw buffer, or NULL on error. Destroy it with `lv_draw_buf_destroy()`
 */
lv_draw_buf_t * lv_draw_opengles_buf_create_from_texture(unsigned int texture, uint32_t w, uint32_t h,
                                                         lv_color_format_t cf);

/**
 * Get the texture OpenGL ES draws into for a draw buffer, e.g. to show the display's buffer.
 * @param draw_buf  a draw buffer
 * @return          the texture, or 0 if the buffer isn't a texture of OpenGL ES
 */
unsigned int lv_draw_opengles_buf_get_texture(const lv_draw_buf_t * draw_buf);

/**********************
 *      MACROS
 **********************/

#endif /*LV_USE_DRAW_OPENGLES*/

#ifdef __cplusplus
} /*extern "C"*/
#endif

#endif /*LV_DRAW_OPENGLES_H*/
