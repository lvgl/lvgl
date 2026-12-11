/**
 * @file lv_dcache_none.c
 *
 */

/*********************
 *      INCLUDES
 *********************/
#include "../lvgl_public.h"

#if LV_DCACHE_PROVIDER == LV_DCACHE_NONE

/**********************
 *   GLOBAL FUNCTIONS
 **********************/

void lv_dcache_clean(const void * addr, size_t size)
{
    LV_UNUSED(addr);
    LV_UNUSED(size);
}

void lv_dcache_invalidate(void * addr, size_t size)
{
    LV_UNUSED(addr);
    LV_UNUSED(size);
}

void lv_dcache_clean_invalidate(void * addr, size_t size)
{
    LV_UNUSED(addr);
    LV_UNUSED(size);
}

uint32_t lv_dcache_get_line_size(void)
{
    return 1;
}

#endif /*LV_DCACHE_PROVIDER == LV_DCACHE_NONE*/
