/**
 * @file lv_obj_scroll_private.h
 *
 */

#ifndef LV_OBJ_SCROLL_PRIVATE_H
#define LV_OBJ_SCROLL_PRIVATE_H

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

/**********************
 * GLOBAL PROTOTYPES
 **********************/

/**
 * Low level function to scroll by given x and y coordinates.
 * `LV_EVENT_SCROLL` is sent.
 * @param obj       pointer to an object to scroll
 * @param x         pixels to scroll horizontally
 * @param y         pixels to scroll vertically
 * @return          `LV_RESULT_INVALID`: to object was deleted in `LV_EVENT_SCROLL`;
 *                  `LV_RESULT_OK`: if the object is still valid
 */
lv_result_t lv_obj_scroll_by_raw(lv_obj_t * obj, int32_t x, int32_t y);

/**
 * Get the input device that is scrolling a Widget.
 * @param obj       pointer to a Widget
 * @return          the input device scrolling `obj` or NULL if no input device scrolls it
 */
lv_indev_t * lv_obj_get_scrolling_indev(const lv_obj_t * obj);

/**
 * Check if a child can be snapped to, i.e. it's snappable, visible and not floating.
 * The parent's snap settings are not considered.
 * @param child     pointer to a Widget
 * @return          true: the child can be snapped to
 */
bool lv_obj_is_snap_target(const lv_obj_t * child);

/**
 * Scroll the nearest child to the snap position without animation.
 * Unlike `lv_obj_update_snap()` it doesn't send `LV_EVENT_SCROLL_SNAP_CHANGED`,
 * as the nearest child is considered the snapped one anyway.
 * The layout needs to be up to date.
 * @param obj       pointer to a Widget
 */
void lv_obj_readjust_snap(lv_obj_t * obj);

/**
 * Invalidate the whole tracks of the scrollbars, i.e. every area where the scrollbars can be drawn.
 * Useful when the content size changes, as the old and new scrollbar areas are both covered.
 * @param obj       pointer to a Widget
 */
void lv_obj_scrollbar_invalidate_track(lv_obj_t * obj);

/**********************
 *      MACROS
 **********************/

#ifdef __cplusplus
} /*extern "C"*/
#endif

#endif /*LV_OBJ_SCROLL_PRIVATE_H*/
