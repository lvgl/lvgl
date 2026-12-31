/**
 * @file lv_dcache_private.h
 *
 */

#ifndef LV_DCACHE_PRIVATE_H
#define LV_DCACHE_PRIVATE_H

#ifdef __cplusplus
extern "C" {
#endif

/*********************
 *      INCLUDES
 *********************/
#include "../lvgl_public.h"

/**********************
 *      TYPEDEFS
 **********************/

typedef void (*lv_dcache_range_cb_t)(void * addr, size_t size);

/**********************
 *   STATIC INLINE FUNCTIONS
 **********************/

/**
 * Invalidate a range without losing what the CPU wrote to the rest of its first and last lines: those lines are
 * cleaned and invalidated, the lines fully inside the range are invalidated. The callbacks get line aligned ranges.
 * @param addr                  start of the range
 * @param size                  size of the range in bytes
 * @param line_size             the data cache line size, 1 when nothing is cached
 * @param invalidate_cb         invalidates a line aligned range
 * @param clean_invalidate_cb   cleans and invalidates a line aligned range
 */
static inline void lv_dcache_invalidate_lines(void * addr, size_t size, uint32_t line_size,
                                              lv_dcache_range_cb_t invalidate_cb,
                                              lv_dcache_range_cb_t clean_invalidate_cb)
{
    if(size == 0) return;
    if(line_size <= 1) {
        invalidate_cb(addr, size);
        return;
    }

    lv_uintptr_t start = (lv_uintptr_t)addr;
    lv_uintptr_t end = start + size;
    /*The first line boundary at or after the start, the last one at or before the end*/
    lv_uintptr_t whole_start = start + (line_size - start % line_size) % line_size;
    lv_uintptr_t whole_end = end - end % line_size;

    if(whole_start >= whole_end) {
        /*No line is fully inside: the range only touches the lines around it*/
        lv_uintptr_t first = start - start % line_size;
        lv_uintptr_t last = end + (line_size - end % line_size) % line_size;
        clean_invalidate_cb((void *)first, (size_t)(last - first));
        return;
    }

    if(start < whole_start) clean_invalidate_cb((void *)(whole_start - line_size), line_size);
    invalidate_cb((void *)whole_start, (size_t)(whole_end - whole_start));
    if(end > whole_end) clean_invalidate_cb((void *)whole_end, line_size);
}

#ifdef __cplusplus
} /*extern "C"*/
#endif

#endif /*LV_DCACHE_PRIVATE_H*/
