/**
 * @file lv_dcache_zephyr.c
 *
 */

/*********************
 *      INCLUDES
 *********************/
#include "../lvgl_public.h"

#if LV_DCACHE_PROVIDER == LV_DCACHE_ZEPHYR

#include "lv_dcache_private.h"
#include <zephyr/cache.h>

/**********************
 *  STATIC PROTOTYPES
 **********************/
static void invalidate_range(void * addr, size_t size);
static void clean_invalidate_range(void * addr, size_t size);

/**********************
 *   GLOBAL FUNCTIONS
 **********************/

void lv_dcache_clean(const void * addr, size_t size)
{
    sys_cache_data_flush_range((void *)(lv_uintptr_t)addr, size);
}

void lv_dcache_invalidate(void * addr, size_t size)
{
    lv_dcache_invalidate_lines(addr, size, lv_dcache_get_line_size(), invalidate_range, clean_invalidate_range);
}

void lv_dcache_clean_invalidate(void * addr, size_t size)
{
    clean_invalidate_range(addr, size);
}

uint32_t lv_dcache_get_line_size(void)
{
    /*0 when the line size isn't known: report no caching*/
    size_t line_size = sys_cache_data_line_size_get();
    return line_size ? (uint32_t)line_size : 1;
}

/**********************
 *   STATIC FUNCTIONS
 **********************/

static void invalidate_range(void * addr, size_t size)
{
    sys_cache_data_invd_range(addr, size);
}

static void clean_invalidate_range(void * addr, size_t size)
{
    sys_cache_data_flush_and_invd_range(addr, size);
}

#endif /*LV_DCACHE_PROVIDER == LV_DCACHE_ZEPHYR*/
