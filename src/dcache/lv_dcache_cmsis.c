/**
 * @file lv_dcache_cmsis.c
 *
 */

/*********************
 *      INCLUDES
 *********************/
#include "../lvgl_public.h"

#if LV_DCACHE_PROVIDER == LV_DCACHE_CMSIS

#if !defined(__DCACHE_PRESENT) || !__DCACHE_PRESENT
    #error "The CMSIS data cache provider needs the device header of a core with a data cache (LV_DCACHE_CUSTOM_INCLUDE)"
#endif

/*Older CMSIS versions don't define the line size: the cores with a data cache (Cortex-M7, M55, M85) use 32 bytes*/
#ifdef __SCB_DCACHE_LINE_SIZE
    #define DCACHE_LINE_SIZE __SCB_DCACHE_LINE_SIZE
#else
    #define DCACHE_LINE_SIZE 32U
#endif

/**********************
 *   GLOBAL FUNCTIONS
 **********************/

/*The address goes as `void *`, which converts to the parameter of both older (`uint32_t *`) and newer
 *(`volatile void *`) CMSIS versions*/

void lv_dcache_clean(const void * addr, size_t size)
{
    SCB_CleanDCache_by_Addr((void *)(lv_uintptr_t)addr, (int32_t)size);
}

void lv_dcache_invalidate(void * addr, size_t size)
{
    SCB_InvalidateDCache_by_Addr(addr, (int32_t)size);
}

void lv_dcache_clean_invalidate(void * addr, size_t size)
{
    SCB_CleanInvalidateDCache_by_Addr(addr, (int32_t)size);
}

uint32_t lv_dcache_get_line_size(void)
{
    return DCACHE_LINE_SIZE;
}

#endif /*LV_DCACHE_PROVIDER == LV_DCACHE_CMSIS*/
