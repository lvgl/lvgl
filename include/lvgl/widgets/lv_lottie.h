/**
 * @file lv_lottie.h
 *
 */

#ifndef LV_LOTTIE_H
#define LV_LOTTIE_H

#ifdef __cplusplus
extern "C" {
#endif

/*********************
 *      INCLUDES
 *********************/
#include "../lv_types.h"
#if LV_USE_LOTTIE

#include "../draw/lv_draw_buf.h"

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
 * Create a lottie animation
 * @param parent    pointer to a parent widget @nullable. When NULL, the widget
 *                  is created as a screen on the default display.
 * @return          pointer to the created Lottie animation widget
 */
lv_obj_t  * lv_lottie_create(lv_obj_t * parent);

/**
 * Set a buffer for the animation. It also defines the size of the animation.
 * The memory stays the caller's: the widget never frees it. A buffer that doesn't start on
 * `LV_DRAW_BUF_ALIGN` is used from the next aligned address; the bytes skipped don't count.
 * The widget uses the memory through the interface of the draw unit of its display.
 * If the buffer can't be used, the widget keeps its previous buffer.
 * @param obj       pointer to a lottie widget
 * @param buf       the memory. Size it with `LV_DRAW_BUF_SIZE(w, h, LV_COLOR_FORMAT_ARGB8888)`, which
 *                  leaves room for the alignment.
 * @param buf_size  size of `buf` in bytes
 * @param w         width of the animation and buffer
 * @param h         height of the animation and buffer
 * @return          `LV_RESULT_OK`, or `LV_RESULT_INVALID` if the buffer can't be used, e.g. it's too small
 */
lv_result_t lv_lottie_set_buffer(lv_obj_t * obj, void * buf, uint32_t buf_size, int32_t w, int32_t h);

/**
 * Set a draw buffer for the animation. It also defines the size of the animation
 * @param obj       pointer to a lottie widget
 * @param draw_buf  an initialized draw buffer with ARGB8888 color format
 */
void lv_lottie_set_draw_buf(lv_obj_t * obj, lv_draw_buf_t * draw_buf);

/**
 * Create a draw buffer for the animation.
 * The buffer comes from the interface of the draw unit of the widget's display.
 * It also defines the size of the animation.
 * The widget owns the buffer: it's freed when the widget is deleted or gets another buffer.
 * @param obj       pointer to a lottie widget
 * @param w         width of the animation and buffer
 * @param h         height of the animation and buffer
 * @return          the new draw buffer, or NULL on failure (the current buffer is kept)
 */
lv_draw_buf_t * lv_lottie_create_draw_buf(lv_obj_t * obj, uint32_t w, uint32_t h);

/**
 * Set the source for the animation as an array
 * @param obj       pointer to a lottie widget
 * @param src       the lottie animation converted to an nul terminated array
 * @param src_size  size of the source array in bytes
 */
void lv_lottie_set_src_data(lv_obj_t * obj, const void * src, size_t src_size);

/**
 * Set the source for the animation as a path.
 * Lottie doesn't use LVGL's File System API.
 * @param obj       pointer to a lottie widget
 * @param src       path to a json file, e.g. "path/to/file.json"
 */
void lv_lottie_set_src_file(lv_obj_t * obj, const char * src);

/**
 * Get the LVGL animation which controls the lottie animation
 * @param obj       pointer to a lottie widget
 * @return          the LVGL animation, or NULL if it has completed or been deleted
 */
lv_anim_t * lv_lottie_get_anim(lv_obj_t * obj);

/**********************
 * GLOBAL VARIABLES
 **********************/

/**********************
 *      MACROS
 **********************/

#endif /*LV_USE_LOTTIE*/

#ifdef __cplusplus
} /*extern "C"*/
#endif

#endif /*LV_LOTTIE_H*/
