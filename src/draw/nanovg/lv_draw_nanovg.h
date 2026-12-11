/**
 * @file lv_draw_nanovg.h
 *
 */

#ifndef LV_DRAW_NANOVG_H
#define LV_DRAW_NANOVG_H

#ifdef __cplusplus
extern "C" {
#endif

/*********************
 *      INCLUDES
 *********************/

#include "../../lvgl_public.h"

#if LV_USE_DRAW_NANOVG

/*********************
 *      DEFINES
 *********************/

/**********************
 *      TYPEDEFS
 **********************/

/**********************
 * GLOBAL PROTOTYPES
 **********************/

/**
 * Initialize NanoVG rendering
 */
void lv_draw_nanovg_init(void);

const lv_draw_buf_handlers_t * lv_draw_nanovg_get_draw_buf_handlers(void);

/**
 * Get the OpenGL texture holding a NanoVG draw buffer's pixels, e.g. to show a display's buffer.
 * NanoVG's queued drawing is done when this returns. The texture's first row is the buffer's last row.
 * The caller may change the bound framebuffer.
 * @param buf   a draw buffer
 * @return      the texture, or 0 if the buffer has none (CPU memory or not a NanoVG buffer)
 */
unsigned int lv_draw_nanovg_buf_get_texture(const lv_draw_buf_t * buf);

/**********************
 *      MACROS
 **********************/

#endif /*LV_USE_DRAW_NANOVG*/

#ifdef __cplusplus
} /*extern "C"*/
#endif

#endif /*LV_DRAW_NANOVG_H*/
