/**
 * @file lv_dcache_nuttx.c
 *
 */

/*********************
 *      INCLUDES
 *********************/
#include "../lvgl_public.h"

#if LV_DCACHE_PROVIDER == LV_DCACHE_NUTTX

#include "lv_dcache_private.h"

#ifdef __NuttX__
    #include <nuttx/cache.h>
#else
    #include "../drivers/nuttx/mock/nuttx_cache.h"
#endif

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
    lv_uintptr_t start = (lv_uintptr_t)addr;
    up_clean_dcache(start, start + size);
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
    /*0 without a data cache: report no caching*/
    size_t line_size = up_get_dcache_linesize();
    return line_size ? (uint32_t)line_size : 1;
}

/**********************
 *   STATIC FUNCTIONS
 **********************/

static void invalidate_range(void * addr, size_t size)
{
    lv_uintptr_t start = (lv_uintptr_t)addr;
    up_invalidate_dcache(start, start + size);
}

static void clean_invalidate_range(void * addr, size_t size)
{
    /*NuttX's flush is clean + invalidate*/
    lv_uintptr_t start = (lv_uintptr_t)addr;
    up_flush_dcache(start, start + size);
}

#endif /*LV_DCACHE_PROVIDER == LV_DCACHE_NUTTX*/
