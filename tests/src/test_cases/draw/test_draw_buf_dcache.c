#if LV_BUILD_TEST
#include "../lvgl.h"
#include "../../lvgl_private.h"

#include "unity/unity.h"
#include "lv_test_dcache.h"
#include "../src/dcache/lv_dcache_private.h"

static lv_draw_buf_t * g_buf;

/*Several allocations, so a start that is aligned by chance doesn't pass the test*/
#define ALLOC_COUNT 4
static lv_draw_buf_t * g_bufs[ALLOC_COUNT];

/*The CPU interface with the shared map and unmap*/
static lv_draw_buf_interface_t g_shared_ifc;

void setUp(void)
{
#if LV_DCACHE_PROVIDER != LV_DCACHE_CUSTOM
    TEST_IGNORE_MESSAGE("the cache operations are recorded by the LV_DCACHE_CUSTOM test provider");
#endif
    lv_test_dcache_reset();
    g_shared_ifc = lv_draw_buf_cpu_interface;
    g_shared_ifc.map_cb = lv_draw_buf_shared_map;
    g_shared_ifc.unmap_cb = lv_draw_buf_shared_unmap;
}

void tearDown(void)
{
    lv_draw_buf_destroy(g_buf);
    g_buf = NULL;
    for(uint32_t i = 0; i < ALLOC_COUNT; i++) {
        lv_draw_buf_destroy(g_bufs[i]);
        g_bufs[i] = NULL;
    }
}

static lv_draw_buf_t * create(uint32_t w, uint32_t h, lv_color_format_t cf)
{
    g_buf = lv_draw_buf_create_image(lv_draw_buf_get_cpu_interface(), w, h, cf);
    TEST_ASSERT_NOT_NULL(g_buf);
    return g_buf;
}

static void assert_call(uint32_t index, lv_test_dcache_op_t op, const void * addr, size_t size)
{
    const lv_test_dcache_call_t * call = lv_test_dcache_get_call(index);
    TEST_ASSERT_NOT_NULL(call);
    TEST_ASSERT_EQUAL(op, call->op);
    TEST_ASSERT_EQUAL_PTR(addr, call->addr);
    TEST_ASSERT_EQUAL_UINT32(size, call->size);
}

/**
 * What invalidating `size` bytes from `start` has to do: the lines fully inside are invalidated, the lines only partly
 * inside hold other data and are cleaned and invalidated, and every call is line aligned and never a plain clean.
 */
static void assert_invalidated(const void * start, size_t size)
{
    const uint32_t line = LV_TEST_DCACHE_LINE_SIZE;
    const lv_uintptr_t first = (lv_uintptr_t)start;
    const lv_uintptr_t end = first + size;

    for(uint32_t i = 0; i < lv_test_dcache_get_call_count(); i++) {
        const lv_test_dcache_call_t * call = lv_test_dcache_get_call(i);
        TEST_ASSERT_NOT_NULL(call);
        TEST_ASSERT_EQUAL_UINT32(0, (lv_uintptr_t)call->addr % line);
        TEST_ASSERT_EQUAL_UINT32(0, call->size % line);
        TEST_ASSERT_NOT_EQUAL(LV_TEST_DCACHE_OP_CLEAN, call->op);
    }

    for(lv_uintptr_t l = first - first % line; l < end; l += line) {
        bool whole = l >= first && l + line <= end;
        uint32_t covering = 0;
        for(uint32_t i = 0; i < lv_test_dcache_get_call_count(); i++) {
            const lv_test_dcache_call_t * call = lv_test_dcache_get_call(i);
            lv_uintptr_t call_start = (lv_uintptr_t)call->addr;
            if(l < call_start || l + line > call_start + call->size) continue;
            covering++;
            TEST_ASSERT_EQUAL(whole ? LV_TEST_DCACHE_OP_INVALIDATE : LV_TEST_DCACHE_OP_CLEAN_INVALIDATE, call->op);
        }
        TEST_ASSERT_GREATER_OR_EQUAL_UINT32(1, covering);
    }
}

void test_dcache_line_size_comes_from_the_provider(void)
{
    TEST_ASSERT_EQUAL_UINT32(LV_TEST_DCACHE_LINE_SIZE, lv_dcache_get_line_size());
}

void test_draw_buf_dcache_clean_of_the_whole_buffer_is_one_range(void)
{
    lv_draw_buf_t * buf = create(10, 8, LV_COLOR_FORMAT_ARGB8888);
    uint32_t stride = buf->header.stride;

    lv_draw_buf_dcache_clean(buf, NULL);

    TEST_ASSERT_EQUAL_UINT32(1, lv_test_dcache_get_call_count());
    assert_call(0, LV_TEST_DCACHE_OP_CLEAN, lv_draw_buf_cpu_get(buf)->data, stride * 8);
}

void test_draw_buf_dcache_clean_of_full_width_rows_is_one_range(void)
{
    lv_draw_buf_t * buf = create(10, 8, LV_COLOR_FORMAT_ARGB8888);
    uint32_t stride = buf->header.stride;
    lv_area_t rows = {0, 2, 9, 5};

    lv_draw_buf_dcache_clean(buf, &rows);

    TEST_ASSERT_EQUAL_UINT32(1, lv_test_dcache_get_call_count());
    assert_call(0, LV_TEST_DCACHE_OP_CLEAN, lv_draw_buf_cpu_get(buf)->data + 2 * stride, 4 * stride);
}

void test_draw_buf_dcache_clean_of_a_partial_area_is_one_range_per_row(void)
{
    lv_draw_buf_t * buf = create(10, 8, LV_COLOR_FORMAT_ARGB8888);
    uint32_t stride = buf->header.stride;
    lv_area_t area = {3, 2, 6, 4};

    lv_draw_buf_dcache_clean(buf, &area);

    TEST_ASSERT_EQUAL_UINT32(3, lv_test_dcache_get_call_count());
    for(uint32_t i = 0; i < 3; i++) {
        assert_call(i, LV_TEST_DCACHE_OP_CLEAN, lv_draw_buf_cpu_get(buf)->data + (2 + i) * stride + 3 * 4, 4 * 4);
    }
}

void test_draw_buf_dcache_ranges_hold_whole_bytes_of_sub_byte_formats(void)
{
    lv_draw_buf_t * buf = create(32, 4, LV_COLOR_FORMAT_A1);
    uint32_t stride = buf->header.stride;
    /*Pixels 3..10 are in bytes 0..1*/
    lv_area_t area = {3, 1, 10, 1};

    lv_draw_buf_dcache_clean(buf, &area);

    TEST_ASSERT_EQUAL_UINT32(1, lv_test_dcache_get_call_count());
    assert_call(0, LV_TEST_DCACHE_OP_CLEAN, lv_draw_buf_cpu_get(buf)->data + stride, 2);
}

void test_draw_buf_dcache_covers_the_palette_when_the_area_starts_at_row_0(void)
{
    lv_draw_buf_t * buf = create(16, 4, LV_COLOR_FORMAT_I1);
    uint32_t stride = buf->header.stride;
    uint32_t palette_size = 2 * sizeof(lv_color32_t);
    lv_area_t row_0 = {0, 0, 15, 0};

    lv_draw_buf_dcache_clean(buf, &row_0);

    TEST_ASSERT_EQUAL_UINT32(2, lv_test_dcache_get_call_count());
    assert_call(0, LV_TEST_DCACHE_OP_CLEAN, lv_draw_buf_cpu_get(buf)->data, palette_size);
    assert_call(1, LV_TEST_DCACHE_OP_CLEAN, lv_draw_buf_cpu_get(buf)->data + palette_size, stride);
}

void test_draw_buf_dcache_covers_the_palette_below_row_0(void)
{
    lv_draw_buf_t * buf = create(16, 4, LV_COLOR_FORMAT_I1);
    uint32_t stride = buf->header.stride;
    uint32_t palette_size = 2 * sizeof(lv_color32_t);
    lv_area_t row_1 = {0, 1, 15, 1};

    lv_draw_buf_dcache_clean(buf, &row_1);

    TEST_ASSERT_EQUAL_UINT32(2, lv_test_dcache_get_call_count());
    assert_call(0, LV_TEST_DCACHE_OP_CLEAN, lv_draw_buf_cpu_get(buf)->data, palette_size);
    assert_call(1, LV_TEST_DCACHE_OP_CLEAN, lv_draw_buf_cpu_get(buf)->data + palette_size + stride, stride);
}

void test_draw_buf_dcache_covers_the_alpha_of_rgb565a8(void)
{
    lv_draw_buf_t * buf = create(10, 8, LV_COLOR_FORMAT_RGB565A8);
    uint32_t stride = buf->header.stride;
    uint8_t * alpha = lv_draw_buf_cpu_get(buf)->data + stride * 8;
    lv_area_t area = {2, 3, 5, 4};

    lv_draw_buf_dcache_clean(buf, &area);

    TEST_ASSERT_EQUAL_UINT32(4, lv_test_dcache_get_call_count());
    assert_call(0, LV_TEST_DCACHE_OP_CLEAN, lv_draw_buf_cpu_get(buf)->data + 3 * stride + 2 * 2, 4 * 2);
    assert_call(1, LV_TEST_DCACHE_OP_CLEAN, lv_draw_buf_cpu_get(buf)->data + 4 * stride + 2 * 2, 4 * 2);
    assert_call(2, LV_TEST_DCACHE_OP_CLEAN, alpha + 3 * (stride / 2) + 2, 4);
    assert_call(3, LV_TEST_DCACHE_OP_CLEAN, alpha + 4 * (stride / 2) + 2, 4);
}

void test_draw_buf_dcache_invalidate_writes_back_the_partial_lines(void)
{
    lv_draw_buf_t * buf = create(10, 8, LV_COLOR_FORMAT_ARGB8888);
    uint32_t stride = buf->header.stride;
    lv_area_t area = {3, 2, 6, 3};

    lv_draw_buf_dcache_invalidate(buf, &area);

    /*Rows 2 and 3, columns 3 to 6: each row is a range of its own*/
    assert_invalidated(lv_draw_buf_cpu_get(buf)->data + 2 * stride + 3 * 4, 4 * 4);
    assert_invalidated(lv_draw_buf_cpu_get(buf)->data + 3 * stride + 3 * 4, 4 * 4);
}

void test_draw_buf_dcache_clips_the_area_to_the_buffer(void)
{
    lv_draw_buf_t * buf = create(10, 8, LV_COLOR_FORMAT_ARGB8888);
    uint32_t stride = buf->header.stride;
    lv_area_t partly_out = {-5, 6, 20, 12};

    lv_draw_buf_dcache_clean(buf, &partly_out);

    /*Rows 6 and 7, full width*/
    TEST_ASSERT_EQUAL_UINT32(1, lv_test_dcache_get_call_count());
    assert_call(0, LV_TEST_DCACHE_OP_CLEAN, lv_draw_buf_cpu_get(buf)->data + 6 * stride, 2 * stride);
}

void test_draw_buf_dcache_of_an_area_outside_the_buffer_does_nothing(void)
{
    lv_draw_buf_t * buf = create(10, 8, LV_COLOR_FORMAT_ARGB8888);
    lv_area_t outside = {20, 20, 30, 30};

    lv_draw_buf_dcache_clean(buf, &outside);
    lv_draw_buf_dcache_invalidate(buf, &outside);

    TEST_ASSERT_EQUAL_UINT32(0, lv_test_dcache_get_call_count());
}

void test_draw_buf_shared_map_invalidates_the_area_and_unmap_after_read_does_not_clean(void)
{
    g_buf = lv_draw_buf_create_image(&g_shared_ifc, 10, 8, LV_COLOR_FORMAT_ARGB8888);
    TEST_ASSERT_NOT_NULL(g_buf);
    uint32_t stride = g_buf->header.stride;
    lv_area_t rows = {0, 2, 9, 5};

    lv_draw_buf_mapping_t mapping;
    TEST_ASSERT_EQUAL(LV_RESULT_OK, lv_draw_buf_map(g_buf, &rows, LV_DRAW_BUF_ACCESS_READ, &mapping));
    TEST_ASSERT_EQUAL_PTR(lv_draw_buf_cpu_get(g_buf)->data + 2 * stride, mapping.data);
    assert_invalidated(lv_draw_buf_cpu_get(g_buf)->data + 2 * stride, 4 * stride);

    uint32_t calls_after_map = lv_test_dcache_get_call_count();
    lv_draw_buf_unmap(&mapping);
    TEST_ASSERT_EQUAL_UINT32(calls_after_map, lv_test_dcache_get_call_count());
}

void test_draw_buf_shared_unmap_after_write_cleans_the_area(void)
{
    g_buf = lv_draw_buf_create_image(&g_shared_ifc, 10, 8, LV_COLOR_FORMAT_ARGB8888);
    TEST_ASSERT_NOT_NULL(g_buf);
    uint32_t stride = g_buf->header.stride;
    lv_area_t rows = {0, 2, 9, 5};

    lv_draw_buf_mapping_t mapping;
    TEST_ASSERT_EQUAL(LV_RESULT_OK, lv_draw_buf_map(g_buf, &rows, LV_DRAW_BUF_ACCESS_WRITE, &mapping));
    lv_test_dcache_reset();
    lv_draw_buf_unmap(&mapping);

    TEST_ASSERT_EQUAL_UINT32(1, lv_test_dcache_get_call_count());
    assert_call(0, LV_TEST_DCACHE_OP_CLEAN, lv_draw_buf_cpu_get(g_buf)->data + 2 * stride, 4 * stride);
}


void test_draw_buf_shared_map_below_row_0_invalidates_the_palette(void)
{
    g_buf = lv_draw_buf_create_image(&g_shared_ifc, 16, 24, LV_COLOR_FORMAT_I4);
    TEST_ASSERT_NOT_NULL(g_buf);
    uint32_t stride = g_buf->header.stride;
    uint32_t palette_size = 16 * sizeof(lv_color32_t);
    lv_area_t rows = {0, 10, 15, 20};

    lv_draw_buf_mapping_t mapping;
    TEST_ASSERT_EQUAL(LV_RESULT_OK, lv_draw_buf_map(g_buf, &rows, LV_DRAW_BUF_ACCESS_READ, &mapping));
    TEST_ASSERT_EQUAL_PTR(lv_draw_buf_cpu_get(g_buf)->data, mapping.palette);
    assert_invalidated(lv_draw_buf_cpu_get(g_buf)->data, palette_size);
    assert_invalidated(lv_draw_buf_cpu_get(g_buf)->data + palette_size + 10 * stride, 11 * stride);

    lv_draw_buf_unmap(&mapping);
}

void test_draw_buf_shared_unmap_after_write_below_row_0_cleans_the_palette(void)
{
    g_buf = lv_draw_buf_create_image(&g_shared_ifc, 16, 24, LV_COLOR_FORMAT_I4);
    TEST_ASSERT_NOT_NULL(g_buf);
    uint32_t stride = g_buf->header.stride;
    uint32_t palette_size = 16 * sizeof(lv_color32_t);
    lv_area_t rows = {0, 10, 15, 20};

    lv_draw_buf_mapping_t mapping;
    TEST_ASSERT_EQUAL(LV_RESULT_OK, lv_draw_buf_map(g_buf, &rows, LV_DRAW_BUF_ACCESS_WRITE, &mapping));
    lv_test_dcache_reset();
    lv_draw_buf_unmap(&mapping);

    TEST_ASSERT_EQUAL_UINT32(2, lv_test_dcache_get_call_count());
    assert_call(0, LV_TEST_DCACHE_OP_CLEAN, lv_draw_buf_cpu_get(g_buf)->data, palette_size);
    assert_call(1, LV_TEST_DCACHE_OP_CLEAN, lv_draw_buf_cpu_get(g_buf)->data + palette_size + 10 * stride, 11 * stride);
}

/*Addresses for the split helper: never dereferenced*/
#define SPLIT_BASE 0x10000

static void invalidate_cb(void * addr, size_t size)
{
    lv_test_dcache_record(LV_TEST_DCACHE_OP_INVALIDATE, addr, size);
}

static void clean_invalidate_cb(void * addr, size_t size)
{
    lv_test_dcache_record(LV_TEST_DCACHE_OP_CLEAN_INVALIDATE, addr, size);
}

static void split(uint32_t offset, size_t size, uint32_t line_size)
{
    lv_test_dcache_reset();
    lv_dcache_invalidate_lines((void *)(lv_uintptr_t)(SPLIT_BASE + offset), size, line_size, invalidate_cb,
                               clean_invalidate_cb);
}

void test_dcache_invalidate_lines_of_an_aligned_range_is_one_invalidate(void)
{
    split(32, 96, 32);

    TEST_ASSERT_EQUAL_UINT32(1, lv_test_dcache_get_call_count());
    assert_call(0, LV_TEST_DCACHE_OP_INVALIDATE, (void *)(lv_uintptr_t)(SPLIT_BASE + 32), 96);
}

void test_dcache_invalidate_lines_cleans_the_partial_lines_at_both_edges(void)
{
    /*[SPLIT_BASE + 20, SPLIT_BASE + 140): lines 0 and 4 are partial, lines 1 to 3 are whole*/
    split(20, 120, 32);

    TEST_ASSERT_EQUAL_UINT32(3, lv_test_dcache_get_call_count());
    assert_call(0, LV_TEST_DCACHE_OP_CLEAN_INVALIDATE, (void *)(lv_uintptr_t)(SPLIT_BASE + 0), 32);
    assert_call(1, LV_TEST_DCACHE_OP_INVALIDATE, (void *)(lv_uintptr_t)(SPLIT_BASE + 32), 96);
    assert_call(2, LV_TEST_DCACHE_OP_CLEAN_INVALIDATE, (void *)(lv_uintptr_t)(SPLIT_BASE + 128), 32);
}

void test_dcache_invalidate_lines_cleans_only_the_partial_start(void)
{
    split(20, 76, 32);

    TEST_ASSERT_EQUAL_UINT32(2, lv_test_dcache_get_call_count());
    assert_call(0, LV_TEST_DCACHE_OP_CLEAN_INVALIDATE, (void *)(lv_uintptr_t)(SPLIT_BASE + 0), 32);
    assert_call(1, LV_TEST_DCACHE_OP_INVALIDATE, (void *)(lv_uintptr_t)(SPLIT_BASE + 32), 64);
}

void test_dcache_invalidate_lines_cleans_only_the_partial_end(void)
{
    split(32, 76, 32);

    TEST_ASSERT_EQUAL_UINT32(2, lv_test_dcache_get_call_count());
    assert_call(0, LV_TEST_DCACHE_OP_INVALIDATE, (void *)(lv_uintptr_t)(SPLIT_BASE + 32), 64);
    assert_call(1, LV_TEST_DCACHE_OP_CLEAN_INVALIDATE, (void *)(lv_uintptr_t)(SPLIT_BASE + 96), 32);
}

void test_dcache_invalidate_lines_inside_one_line_cleans_that_line(void)
{
    split(36, 8, 32);

    TEST_ASSERT_EQUAL_UINT32(1, lv_test_dcache_get_call_count());
    assert_call(0, LV_TEST_DCACHE_OP_CLEAN_INVALIDATE, (void *)(lv_uintptr_t)(SPLIT_BASE + 32), 32);
}

void test_dcache_invalidate_lines_across_a_boundary_without_a_whole_line_cleans_both_lines(void)
{
    split(60, 8, 32);

    TEST_ASSERT_EQUAL_UINT32(1, lv_test_dcache_get_call_count());
    assert_call(0, LV_TEST_DCACHE_OP_CLEAN_INVALIDATE, (void *)(lv_uintptr_t)(SPLIT_BASE + 32), 64);
}

void test_dcache_invalidate_lines_without_a_cache_passes_the_range_on(void)
{
    split(3, 10, 1);

    TEST_ASSERT_EQUAL_UINT32(1, lv_test_dcache_get_call_count());
    assert_call(0, LV_TEST_DCACHE_OP_INVALIDATE, (void *)(lv_uintptr_t)(SPLIT_BASE + 3), 10);
}

void test_dcache_invalidate_lines_of_an_empty_range_does_nothing(void)
{
    split(5, 0, 32);

    TEST_ASSERT_EQUAL_UINT32(0, lv_test_dcache_get_call_count());
}

void test_draw_buf_shared_alloc_starts_on_a_cache_line(void)
{
    /*The SYSHEAP config's LV_DRAW_BUF_ALIGN (852) is not a multiple of the line size*/
    for(uint32_t i = 0; i < ALLOC_COUNT; i++) {
        g_bufs[i] = lv_draw_buf_create_image(&g_shared_ifc, 3, 3, LV_COLOR_FORMAT_ARGB8888);
        TEST_ASSERT_NOT_NULL(g_bufs[i]);
        TEST_ASSERT_EQUAL_UINT32(0, (lv_uintptr_t)lv_draw_buf_cpu_get(g_bufs[i])->data % LV_TEST_DCACHE_LINE_SIZE);
        TEST_ASSERT_EQUAL_UINT32(0, (lv_uintptr_t)lv_draw_buf_cpu_get(g_bufs[i])->data % lv_draw_buf_get_align(
                                     &g_shared_ifc));
    }
}

void test_draw_buf_shared_alloc_ends_on_a_cache_line(void)
{
    /*An 8-byte palette before the rows: the last line is only partly used whatever the stride alignment*/
    g_buf = lv_draw_buf_create_image(&g_shared_ifc, 3, 3, LV_COLOR_FORMAT_I1);
    TEST_ASSERT_NOT_NULL(g_buf);

    TEST_ASSERT_GREATER_OR_EQUAL_UINT32(2 * sizeof(lv_color32_t) + 3 * g_buf->header.stride,
                                        lv_draw_buf_cpu_get(g_buf)->data_size);
    TEST_ASSERT_EQUAL_UINT32(0, lv_draw_buf_cpu_get(g_buf)->data_size % LV_TEST_DCACHE_LINE_SIZE);
}

/*Memory a test imports: a few rows of the widest stride the test configs give a 4 px wide ARGB8888 buffer*/
static uint32_t g_import_mem[256];

static lv_draw_buf_t * import_into_shared(lv_draw_buf_import_flag_t flags)
{
    /*The test memory is only 4-byte aligned: lower the interface's alignment so the import doesn't copy*/
    g_shared_ifc.align = 4;
    uint32_t stride = lv_draw_buf_get_stride(&g_shared_ifc, 4, LV_COLOR_FORMAT_ARGB8888);
    TEST_ASSERT_LESS_OR_EQUAL_UINT32(sizeof(g_import_mem), stride * 4);
    g_buf = lv_draw_buf_import(&g_shared_ifc, g_import_mem, sizeof(g_import_mem), 4, 4, LV_COLOR_FORMAT_ARGB8888,
                               stride, flags);
    TEST_ASSERT_NOT_NULL(g_buf);
    TEST_ASSERT_EQUAL_PTR(g_import_mem, lv_draw_buf_cpu_get(g_buf)->data);
    return g_buf;
}

void test_draw_buf_shared_map_of_a_read_only_import_does_not_invalidate(void)
{
    lv_draw_buf_t * buf = import_into_shared(LV_DRAW_BUF_IMPORT_FLAG_READ_ONLY);
    lv_test_dcache_reset();

    lv_draw_buf_mapping_t mapping;
    TEST_ASSERT_EQUAL(LV_RESULT_OK, lv_draw_buf_map(buf, NULL, LV_DRAW_BUF_ACCESS_READ, &mapping));
    lv_draw_buf_unmap(&mapping);

    /*Nothing writes it, so the cache can't be stale, and invalidating its edge lines could drop a neighbour's data*/
    TEST_ASSERT_EQUAL_UINT32(0, lv_test_dcache_get_call_count());
}

void test_draw_buf_shared_map_of_a_writable_import_invalidates(void)
{
    lv_draw_buf_t * buf = import_into_shared(LV_DRAW_BUF_IMPORT_FLAG_NONE);
    lv_test_dcache_reset();

    lv_draw_buf_mapping_t mapping;
    TEST_ASSERT_EQUAL(LV_RESULT_OK, lv_draw_buf_map(buf, NULL, LV_DRAW_BUF_ACCESS_READ, &mapping));
    lv_draw_buf_unmap(&mapping);

    /*The memory around the import isn't the buffer's: its edge lines are written back, not dropped*/
    assert_invalidated(g_import_mem, buf->header.stride * 4);
}

#endif /*LV_BUILD_TEST*/
