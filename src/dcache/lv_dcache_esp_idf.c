/**
 * @file lv_dcache_esp_idf.c
 *
 */

/*********************
 *      INCLUDES
 *********************/
#include "../lvgl_public.h"

#if LV_DCACHE_PROVIDER == LV_DCACHE_ESP_IDF

#include "lv_dcache_private.h"
#include <sdkconfig.h>
#include <esp_cache.h>

#if defined(CONFIG_CACHE_L2_CACHE_LINE_SIZE)
    #define DCACHE_LINE_SIZE CONFIG_CACHE_L2_CACHE_LINE_SIZE
#elif defined(CONFIG_CACHE_L1_DCACHE_LINE_SIZE)
    #define DCACHE_LINE_SIZE CONFIG_CACHE_L1_DCACHE_LINE_SIZE
#elif defined(CONFIG_ESP32_CACHE_L2_LINE_SIZE)
    #define DCACHE_LINE_SIZE CONFIG_ESP32_CACHE_L2_LINE_SIZE
#else
    #error "The ESP-IDF data cache provider can't determine the data cache line size"
#endif

/**********************
 *  STATIC PROTOTYPES
 **********************/
static void invalidate_aligned(void * addr, size_t size);
static void clean_invalidate_any(void * addr, size_t size);

/**********************
 *   GLOBAL FUNCTIONS
 **********************/

void lv_dcache_clean(const void * addr, size_t size)
{
    if(size == 0) return;
    esp_cache_msync((void *)(lv_uintptr_t)addr, size,
                    ESP_CACHE_MSYNC_FLAG_DIR_C2M | ESP_CACHE_MSYNC_FLAG_TYPE_DATA | ESP_CACHE_MSYNC_FLAG_UNALIGNED);
}

void lv_dcache_invalidate(void * addr, size_t size)
{
    lv_dcache_invalidate_lines(addr, size, DCACHE_LINE_SIZE, invalidate_aligned, clean_invalidate_any);
}

void lv_dcache_clean_invalidate(void * addr, size_t size)
{
    if(size == 0) return;
    clean_invalidate_any(addr, size);
}

uint32_t lv_dcache_get_line_size(void)
{
    return DCACHE_LINE_SIZE;
}

/**********************
 *   STATIC FUNCTIONS
 **********************/

/*The invalidate direction only takes ranges aligned to the cache line*/
static void invalidate_aligned(void * addr, size_t size)
{
    esp_cache_msync(addr, size, ESP_CACHE_MSYNC_FLAG_DIR_M2C | ESP_CACHE_MSYNC_FLAG_TYPE_DATA);
}

static void clean_invalidate_any(void * addr, size_t size)
{
    esp_cache_msync(addr, size,
                    ESP_CACHE_MSYNC_FLAG_DIR_C2M | ESP_CACHE_MSYNC_FLAG_INVALIDATE | ESP_CACHE_MSYNC_FLAG_TYPE_DATA |
                    ESP_CACHE_MSYNC_FLAG_UNALIGNED);
}

#endif /*LV_DCACHE_PROVIDER == LV_DCACHE_ESP_IDF*/
