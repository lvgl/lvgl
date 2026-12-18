/**
 * @file lv_draw_unit.c
 *
 */

/*********************
 *      INCLUDES
 *********************/
#include "lv_draw_private.h"
#include "sw/lv_draw_sw_private.h"
#include "nanovg/lv_draw_nanovg_private.h"
#include "opengles/lv_draw_opengles_private.h"

/*********************
 *      DEFINES
 *********************/

/**********************
 *      TYPEDEFS
 **********************/

/**********************
 *  STATIC PROTOTYPES
 **********************/

#if LV_USE_DRAW_SW || LV_USE_DRAW_NANOVG || LV_USE_DRAW_OPENGLES
    static lv_draw_unit_t * find_unit(const lv_draw_unit_draw_cbs_t * draw_cbs);
#endif

/**********************
 *  STATIC VARIABLES
 **********************/

/**********************
 *      MACROS
 **********************/

/**********************
 *   GLOBAL FUNCTIONS
 **********************/

lv_draw_unit_t * lv_draw_unit_get_next(lv_draw_unit_t * unit)
{
    if(!unit) {
        return lv_draw_get_main_unit();
    }
    return unit->next;
}

const char * lv_draw_unit_get_name(const lv_draw_unit_t * unit)
{
    LV_CHECK_ARG(unit != NULL, return NULL);
    return unit->name;
}

uint32_t lv_draw_unit_get_draw_count(const lv_draw_unit_t * unit, lv_draw_dsc_type_t type)
{
    LV_CHECK_ARG(unit != NULL, return 0);
    LV_CHECK_ARG((uint32_t)type < LV_DRAW_DSC_TYPE_COUNT, return 0);
#if LV_USE_DRAW_COUNTERS
    return unit->draw_count[type];
#else
    return 0;
#endif
}

lv_draw_unit_t * lv_draw_sw_get_draw_unit(void)
{
#if LV_USE_DRAW_SW
    return find_unit(&lv_draw_sw_draw_cbs);
#else
    return NULL;
#endif
}

lv_draw_unit_t * lv_draw_nanovg_get_draw_unit(void)
{
#if LV_USE_DRAW_NANOVG
    return find_unit(&lv_draw_nanovg_draw_cbs);
#else
    return NULL;
#endif
}

lv_draw_unit_t * lv_draw_opengles_get_draw_unit(void)
{
#if LV_USE_DRAW_OPENGLES
    return find_unit(&lv_draw_opengles_draw_cbs);
#else
    return NULL;
#endif
}

/**********************
 *   STATIC FUNCTIONS
 **********************/

#if LV_USE_DRAW_SW || LV_USE_DRAW_NANOVG || LV_USE_DRAW_OPENGLES
/* Find a unit by its callback table, so that no global has to store it */
static lv_draw_unit_t * find_unit(const lv_draw_unit_draw_cbs_t * draw_cbs)
{
    lv_draw_unit_t * u = lv_draw_get_main_unit();
    while(u && u->draw_cbs != draw_cbs) u = u->next;
    return u;
}
#endif
