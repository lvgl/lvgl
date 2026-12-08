/**
 * @file lv_test_dcache.h
 */

#ifndef LV_TEST_DCACHE_H
#define LV_TEST_DCACHE_H

#ifdef __cplusplus
extern "C" {
#endif

/*********************
 *      INCLUDES
 *********************/
#include <lvgl/lvgl.h>

/*********************
 *      DEFINES
 *********************/

/** What lv_dcache_get_line_size() returns */
#define LV_TEST_DCACHE_LINE_SIZE    32

/** How many calls are recorded; later ones are only counted */
#define LV_TEST_DCACHE_CALLS_MAX    64

/**********************
 *      TYPEDEFS
 **********************/

typedef enum {
    LV_TEST_DCACHE_OP_CLEAN,
    LV_TEST_DCACHE_OP_INVALIDATE,
    LV_TEST_DCACHE_OP_CLEAN_INVALIDATE,
} lv_test_dcache_op_t;

typedef struct {
    lv_test_dcache_op_t op;
    const void * addr;
    size_t size;
} lv_test_dcache_call_t;

/**********************
 * GLOBAL PROTOTYPES
 **********************/

/** Forget the recorded calls */
void lv_test_dcache_reset(void);

void lv_test_dcache_record(lv_test_dcache_op_t op, const void * addr, size_t size);

/** @return the number of calls since the last reset */
uint32_t lv_test_dcache_get_call_count(void);

/**
 * @param index     the call's index since the last reset
 * @return          the recorded call, NULL past the recorded ones
 */
const lv_test_dcache_call_t * lv_test_dcache_get_call(uint32_t index);

#ifdef __cplusplus
} /*extern "C"*/
#endif

#endif /*LV_TEST_DCACHE_H*/
