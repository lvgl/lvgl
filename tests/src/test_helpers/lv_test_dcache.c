/**
 * @file lv_test_dcache.c
 *
 */

/*********************
 *      INCLUDES
 *********************/
#include "lv_test_dcache.h"
#include <lvgl_private/lvgl_private.h>

/**********************
 *  STATIC VARIABLES
 **********************/

static lv_test_dcache_call_t calls[LV_TEST_DCACHE_CALLS_MAX];
static uint32_t call_count;

/**********************
 *   GLOBAL FUNCTIONS
 **********************/

void lv_test_dcache_reset(void)
{
    call_count = 0;
}

uint32_t lv_test_dcache_get_call_count(void)
{
    return call_count;
}

const lv_test_dcache_call_t * lv_test_dcache_get_call(uint32_t index)
{
    if(index >= call_count || index >= LV_TEST_DCACHE_CALLS_MAX) return NULL;
    return &calls[index];
}

void lv_test_dcache_record(lv_test_dcache_op_t op, const void * addr, size_t size)
{
    if(call_count < LV_TEST_DCACHE_CALLS_MAX) {
        calls[call_count].op = op;
        calls[call_count].addr = addr;
        calls[call_count].size = size;
    }
    call_count++;
}

#if LV_DCACHE_PROVIDER == LV_DCACHE_CUSTOM

/*The provider: records each call*/

void lv_dcache_clean(const void * addr, size_t size)
{
    lv_test_dcache_record(LV_TEST_DCACHE_OP_CLEAN, addr, size);
}

void lv_dcache_invalidate(void * addr, size_t size)
{
    lv_test_dcache_record(LV_TEST_DCACHE_OP_INVALIDATE, addr, size);
}

void lv_dcache_clean_invalidate(void * addr, size_t size)
{
    lv_test_dcache_record(LV_TEST_DCACHE_OP_CLEAN_INVALIDATE, addr, size);
}

uint32_t lv_dcache_get_line_size(void)
{
    return LV_TEST_DCACHE_LINE_SIZE;
}

#endif /*LV_DCACHE_PROVIDER == LV_DCACHE_CUSTOM*/
