/**
 * @file lv_canvas_private.h
 *
 */

#ifndef LV_CANVAS_PRIVATE_H
#define LV_CANVAS_PRIVATE_H

#ifdef __cplusplus
extern "C" {
#endif

/*********************
 *      INCLUDES
 *********************/

#include "../image/lv_image_private.h"
#include "../../lvgl_public.h"

#if LV_USE_CANVAS

/*********************
 *      DEFINES
 *********************/

/**********************
 *      TYPEDEFS
 **********************/

/** Canvas data */
struct _lv_canvas_t {
    lv_image_t img;
    lv_draw_buf_t * draw_buf;
    lv_draw_buf_t static_buf;
    uint8_t draw_buf_owned : 1;
};


/**********************
 * GLOBAL PROTOTYPES
 **********************/

/**********************
 *      MACROS
 **********************/

#endif /* LV_USE_CANVAS != 0 */

#ifdef __cplusplus
} /*extern "C"*/
#endif

#endif /*LV_CANVAS_PRIVATE_H*/
