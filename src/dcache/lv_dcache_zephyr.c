/**
 * @file lv_dcache_zephyr.c
 *
 */

/*********************
 *      INCLUDES
 *********************/
#include "../lvgl_public.h"

#if LV_DCACHE_PROVIDER == LV_DCACHE_ZEPHYR

#include <zephyr/cache.h>

/**********************
 *   GLOBAL FUNCTIONS
 **********************/

void lv_dcache_clean(const void * addr, size_t size)
{
    sys_cache_data_flush_range((void *)(lv_uintptr_t)addr, size);
}

void lv_dcache_invalidate(void * addr, size_t size)
{
    sys_cache_data_invd_range(addr, size);
}

void lv_dcache_clean_invalidate(void * addr, size_t size)
{
    sys_cache_data_flush_and_invd_range(addr, size);
}

uint32_t lv_dcache_get_line_size(void)
{
    /*0 when the line size isn't known: report no caching*/
    size_t line_size = sys_cache_data_line_size_get();
    return line_size ? (uint32_t)line_size : 1;
}

#endif /*LV_DCACHE_PROVIDER == LV_DCACHE_ZEPHYR*/
