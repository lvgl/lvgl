/**
 * @file lv_dcache_nuttx.c
 *
 */

/*********************
 *      INCLUDES
 *********************/
#include "../lvgl_public.h"

#if LV_DCACHE_PROVIDER == LV_DCACHE_NUTTX

#ifdef __NuttX__
    #include <nuttx/cache.h>
#else
    #include "../drivers/nuttx/mock/nuttx_cache.h"
#endif

/**********************
 *   GLOBAL FUNCTIONS
 **********************/

void lv_dcache_clean(const void * addr, size_t size)
{
    lv_uintptr_t start = (lv_uintptr_t)addr;
    up_clean_dcache(start, start + size);
}

void lv_dcache_invalidate(void * addr, size_t size)
{
    lv_uintptr_t start = (lv_uintptr_t)addr;
    up_invalidate_dcache(start, start + size);
}

void lv_dcache_clean_invalidate(void * addr, size_t size)
{
    /*NuttX's flush is clean + invalidate*/
    lv_uintptr_t start = (lv_uintptr_t)addr;
    up_flush_dcache(start, start + size);
}

uint32_t lv_dcache_get_line_size(void)
{
    /*0 without a data cache: report no caching*/
    size_t line_size = up_get_dcache_linesize();
    return line_size ? (uint32_t)line_size : 1;
}

#endif /*LV_DCACHE_PROVIDER == LV_DCACHE_NUTTX*/
