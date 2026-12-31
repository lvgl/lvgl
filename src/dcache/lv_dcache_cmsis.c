/**
 * @file lv_dcache_cmsis.c
 *
 */

/*********************
 *      INCLUDES
 *********************/
#include "../lvgl_public.h"

#if LV_DCACHE_PROVIDER == LV_DCACHE_CMSIS

#include "lv_dcache_private.h"

#if !defined(__DCACHE_PRESENT) || !__DCACHE_PRESENT
    #error "The CMSIS data cache provider needs the device header of a core with a data cache (LV_DCACHE_CUSTOM_INCLUDE)"
#endif

/*Older CMSIS versions don't define the line size: the cores with a data cache (Cortex-M7, M55, M85) use 32 bytes*/
#ifdef __SCB_DCACHE_LINE_SIZE
    #define DCACHE_LINE_SIZE __SCB_DCACHE_LINE_SIZE
#else
    #define DCACHE_LINE_SIZE 32U
#endif

/*The CMSIS functions take the size as an int32_t: bigger ranges go in chunks (a multiple of any line size)*/
#define DCACHE_CHUNK_SIZE 0x40000000U

/**********************
 *  STATIC PROTOTYPES
 **********************/
static void clean_range(void * addr, size_t size);
static void invalidate_range(void * addr, size_t size);
static void clean_invalidate_range(void * addr, size_t size);

/**********************
 *   GLOBAL FUNCTIONS
 **********************/

/*The address goes as `void *`, which converts to the parameter of both older (`uint32_t *`) and newer
 *(`volatile void *`) CMSIS versions*/

void lv_dcache_clean(const void * addr, size_t size)
{
    clean_range((void *)(lv_uintptr_t)addr, size);
}

void lv_dcache_invalidate(void * addr, size_t size)
{
    lv_dcache_invalidate_lines(addr, size, DCACHE_LINE_SIZE, invalidate_range, clean_invalidate_range);
}

void lv_dcache_clean_invalidate(void * addr, size_t size)
{
    clean_invalidate_range(addr, size);
}

uint32_t lv_dcache_get_line_size(void)
{
    return DCACHE_LINE_SIZE;
}

/**********************
 *   STATIC FUNCTIONS
 **********************/

static void clean_range(void * addr, size_t size)
{
    uint8_t * p = addr;
    while(size > 0) {
        size_t chunk = size > DCACHE_CHUNK_SIZE ? DCACHE_CHUNK_SIZE : size;
        SCB_CleanDCache_by_Addr((void *)p, (int32_t)chunk);
        p += chunk;
        size -= chunk;
    }
}

static void invalidate_range(void * addr, size_t size)
{
    uint8_t * p = addr;
    while(size > 0) {
        size_t chunk = size > DCACHE_CHUNK_SIZE ? DCACHE_CHUNK_SIZE : size;
        SCB_InvalidateDCache_by_Addr((void *)p, (int32_t)chunk);
        p += chunk;
        size -= chunk;
    }
}

static void clean_invalidate_range(void * addr, size_t size)
{
    uint8_t * p = addr;
    while(size > 0) {
        size_t chunk = size > DCACHE_CHUNK_SIZE ? DCACHE_CHUNK_SIZE : size;
        SCB_CleanInvalidateDCache_by_Addr((void *)p, (int32_t)chunk);
        p += chunk;
        size -= chunk;
    }
}

#endif /*LV_DCACHE_PROVIDER == LV_DCACHE_CMSIS*/
