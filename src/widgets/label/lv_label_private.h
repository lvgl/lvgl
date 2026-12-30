/**
 * @file lv_label_private.h
 *
 */

#ifndef LV_LABEL_PRIVATE_H
#define LV_LABEL_PRIVATE_H

#ifdef __cplusplus
extern "C" {
#endif

/*********************
 *      INCLUDES
 *********************/

#include "../../draw/lv_draw_label_private.h"
#include "../../core/lv_obj_private.h"
#include "../../lvgl_public.h"

#if LV_USE_LABEL

/*********************
 *      DEFINES
 *********************/

/**********************
 *      TYPEDEFS
 **********************/

struct _lv_label_t {
    lv_obj_t obj;
    char * text;
#if LV_USE_TRANSLATION
    char * translation_tag;
#endif /*LV_USE_TRANSLATION*/
    char dot[LV_LABEL_DOT_NUM + 1]; /**< Bytes that have been replaced with dots */
    uint32_t dot_begin;  /**< Offset where bytes have been replaced with dots */
    int32_t max_lines;

    lv_typesetting_line_cache_t * line_cache;   /**< NULL if the lines are not cached, see `typesetting_cache` */

#if LV_LABEL_TEXT_SELECTION
    uint32_t sel_start;
    uint32_t sel_end;
#endif

    int32_t text_size_width;            /**< Width `text_size` was measured at */
    lv_point_t offset;                  /**< Text draw position offset */
    lv_label_long_mode_t long_mode : 4; /**< Determine what to do with the long texts */
    lv_label_typesetting_cache_t typesetting_cache : 3; /**< Determine when to cache the lines */
    uint8_t static_txt : 1;             /**< Flag to indicate the text is static */
    uint8_t recolor : 1;                /**< Enable in-line letter re-coloring*/
    uint8_t expand : 1;                 /**< Ignore real width (used by the library with LV_LABEL_LONG_MODE_SCROLL) */
    uint8_t text_flow_invalid : 1;
    uint8_t self_size_invalid : 1;      /**< 1: `text_size` needs to be measured again */
    lv_point_t text_size;
};


/**********************
 * GLOBAL PROTOTYPES
 **********************/

/**
 * Get the box of a character. Its height is the line height.
 * At the end of the text and on new lines the box has no width, that is `x2 = x1 - 1`.
 * @param obj       pointer to a label object
 * @param char_id   index of the character (not byte index)
 * @param box       store the box here, relative to the content area
 * @param is_rtl    true: the character is written from right to left
 */
void lv_label_get_character_box_internal(const lv_obj_t * obj, uint32_t char_id, lv_area_t * box, bool * is_rtl);

/**
 * Tell whether there is a character at a horizontal position of a line.
 * `lv_label_get_character_on()` can't tell it, because it returns the closest character next to the lines too.
 * @param obj       pointer to a label object
 * @param pos       a point relative to the content area
 * @return          true: there is a character; false: the point is before or after the line
 */
bool lv_label_is_character_under_pos_internal(const lv_obj_t * obj, const lv_point_t * pos);

/**********************
 *      MACROS
 **********************/

#endif /* LV_USE_LABEL != 0 */

#ifdef __cplusplus
} /*extern "C"*/
#endif

#endif /*LV_LABEL_PRIVATE_H*/
