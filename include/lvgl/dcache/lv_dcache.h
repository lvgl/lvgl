/**
 * @file lv_dcache.h
 *
 */

#ifndef LV_DCACHE_H
#define LV_DCACHE_H

#ifdef __cplusplus
extern "C" {
#endif

/*********************
 *      INCLUDES
 *********************/
#include "../lv_types.h"

/*********************
 *      DEFINES
 *********************/

/**********************
 *      TYPEDEFS
 **********************/

/**********************
 * GLOBAL PROTOTYPES
 **********************/

/* The data cache provider picked with LV_DCACHE_PROVIDER defines these functions: one bundled with LVGL, or your
 * own with LV_DCACHE_CUSTOM. With LV_DCACHE_NONE they do nothing. Draw units and drivers call them on memory they
 * share with another bus master. */

/**
 * Write the dirty data cache lines of a memory range back to memory, so that another bus master reads what the CPU
 * wrote. The lines stay valid.
 * @param addr  start of the range
 * @param size  size of the range in bytes
 */
void lv_dcache_clean(const void * addr, size_t size);

/**
 * Drop the data cache lines of a memory range, so that the CPU reads what another bus master wrote.
 * A line only partly in the range is dropped whole, with what the CPU wrote to the rest of it: align the range to
 * `lv_dcache_get_line_size()`, or make sure the rest of its first and last lines holds nothing to write back.
 * @param addr  start of the range
 * @param size  size of the range in bytes
 */
void lv_dcache_invalidate(void * addr, size_t size);

/**
 * Clean, then invalidate the data cache lines of a memory range.
 * @param addr  start of the range
 * @param size  size of the range in bytes
 */
void lv_dcache_clean_invalidate(void * addr, size_t size);

/**
 * Get the size of a data cache line.
 * @return      the line size in bytes, 1 when nothing is cached
 */
uint32_t lv_dcache_get_line_size(void);

/**********************
 *      MACROS
 **********************/

#ifdef __cplusplus
} /*extern "C"*/
#endif

#endif /*LV_DCACHE_H*/
