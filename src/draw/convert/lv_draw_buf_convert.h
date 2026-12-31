/**
 * @file lv_draw_buf_convert.h
 *
 */

#ifndef LV_DRAW_BUF_CONVERT_H
#define LV_DRAW_BUF_CONVERT_H

#ifdef __cplusplus
extern "C" {
#endif

#include "../../lvgl_public.h"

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
 * Premultiply the colors of a mapped buffer with their alpha: the palette of an indexed format, the pixels of
 * the others. For RGB565A8 the mapping must start at row 0 and cover every row, as the alpha plane follows them.
 * @param mapping   a RW mapping of the buffer
 * @return          LV_RESULT_OK, or LV_RESULT_INVALID if the color format can't be premultiplied
 */
lv_result_t lv_draw_buf_convert_premultiply(const lv_draw_buf_mapping_t * mapping);


#ifdef __cplusplus
} /* extern "C" */
#endif

#endif /* LV_DRAW_BUF_CONVERT_H */
