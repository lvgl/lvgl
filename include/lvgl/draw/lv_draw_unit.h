/**
 * @file lv_draw_unit.h
 *
 */

#ifndef LV_DRAW_UNIT_H
#define LV_DRAW_UNIT_H

#ifdef __cplusplus
extern "C" {
#endif

/*********************
 *      INCLUDES
 *********************/
#include "../lv_types.h"
#include "lv_draw.h"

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
 * Get the next draw unit.
 * @param unit  a draw unit, or NULL to get the first one, which is the main unit   @nullable
 * @return      the draw unit after `unit`, or NULL after the last one
 */
lv_draw_unit_t * lv_draw_unit_get_next(lv_draw_unit_t * unit);

/**
 * Get the name of a draw unit, e.g. "SW".
 * @param unit  pointer to a draw unit
 * @return      the name of the draw unit
 */
const char * lv_draw_unit_get_name(const lv_draw_unit_t * unit);

/**
 * Get how many descriptors of a type a draw unit has drawn since the last reset,
 * including those it drew as the fallback of another unit.
 *
 * Always 0 if LV_USE_DRAW_COUNTERS is disabled
 *
 * @param unit  pointer to a draw unit
 * @param type  the draw descriptor type
 * @return      the number of descriptors drawn
 */
uint32_t lv_draw_unit_get_draw_count(const lv_draw_unit_t * unit, lv_draw_dsc_type_t type);

/**
 * Get the software draw unit.
 * @return  the software draw unit, or NULL if it is disabled or LVGL did not create it yet
 */
lv_draw_unit_t * lv_draw_sw_get_draw_unit(void);

/**
 * Get the NanoVG draw unit.
 * @return  the NanoVG draw unit, or NULL if it is disabled or LVGL did not create it yet
 */
lv_draw_unit_t * lv_draw_nanovg_get_draw_unit(void);

/**
 * Get the OpenGL ES draw unit.
 * @return  the OpenGL ES draw unit, or NULL if it is disabled or LVGL did not create it yet
 */
lv_draw_unit_t * lv_draw_opengles_get_draw_unit(void);

/**********************
 *      MACROS
 **********************/

#ifdef __cplusplus
} /*extern "C"*/
#endif

#endif /*LV_DRAW_UNIT_H*/
