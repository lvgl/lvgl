#if LV_BUILD_TEST
#include "../lvgl.h"

#include "unity/unity.h"

static lv_draw_buf_t * g_buf;

void setUp(void)
{
}

void tearDown(void)
{
    lv_draw_buf_destroy(g_buf);
    g_buf = NULL;
}

/*A coordinate outside the buffer has no address to report*/
void test_draw_buf_args_goto_xy_out_of_range(void)
{
    LV_DRAW_BUF_DEFINE_STATIC(draw_buf, 100, 100, LV_COLOR_FORMAT_RGB565);
    LV_DRAW_BUF_INIT_STATIC(draw_buf);

    TEST_ASSERT_NULL(lv_draw_buf_goto_xy(&draw_buf, 100, 100));
    TEST_ASSERT_NULL(lv_draw_buf_goto_xy(&draw_buf, -10, -10));
}

/*An area that doesn't lie inside the buffer can't be mapped, and the mapping stays empty*/
void test_draw_buf_args_map_area_out_of_range(void)
{
    g_buf = lv_draw_buf_create(40, 30, LV_COLOR_FORMAT_ARGB8888, LV_STRIDE_AUTO);
    TEST_ASSERT_NOT_NULL(g_buf);
    lv_draw_buf_mapping_t mapping;

    lv_area_t partly_out = {30, 20, 45, 35};
    TEST_ASSERT_EQUAL(LV_RESULT_INVALID, lv_draw_buf_map(g_buf, &partly_out, LV_DRAW_BUF_ACCESS_READ, &mapping));
    TEST_ASSERT_NULL(mapping.data);

    lv_area_t negative = {-5, 0, 4, 9};
    TEST_ASSERT_EQUAL(LV_RESULT_INVALID, lv_draw_buf_map(g_buf, &negative, LV_DRAW_BUF_ACCESS_READ, &mapping));
    TEST_ASSERT_NULL(mapping.data);

    /*Unmapping the empty mapping does nothing*/
    lv_draw_buf_unmap(&mapping);
}

void test_draw_buf_args_map_null(void)
{
    lv_draw_buf_mapping_t mapping;
    TEST_ASSERT_EQUAL(LV_RESULT_INVALID, lv_draw_buf_map(NULL, NULL, LV_DRAW_BUF_ACCESS_READ, &mapping));
    TEST_ASSERT_NULL(mapping.data);

    lv_draw_buf_unmap(NULL);
}

/*A pixel outside the mapped area has no address in the mapping*/
void test_draw_buf_args_mapping_goto_xy_out_of_range(void)
{
    g_buf = lv_draw_buf_create(40, 30, LV_COLOR_FORMAT_ARGB8888, LV_STRIDE_AUTO);
    TEST_ASSERT_NOT_NULL(g_buf);
    lv_area_t area = {5, 7, 14, 20};
    lv_draw_buf_mapping_t mapping;

    TEST_ASSERT_EQUAL(LV_RESULT_OK, lv_draw_buf_map(g_buf, &area, LV_DRAW_BUF_ACCESS_READ, &mapping));
    TEST_ASSERT_NULL(lv_draw_buf_mapping_goto_xy(&mapping, 4, 7));
    TEST_ASSERT_NULL(lv_draw_buf_mapping_goto_xy(&mapping, 15, 20));
    TEST_ASSERT_NULL(lv_draw_buf_mapping_goto_xy(&mapping, 5, 21));
    lv_draw_buf_unmap(&mapping);

    /*Nothing is mapped any more*/
    TEST_ASSERT_NULL(lv_draw_buf_mapping_goto_xy(&mapping, 5, 7));
}

/*There is no interface to allocate from*/
void test_draw_buf_args_create_null_interface(void)
{
    TEST_ASSERT_NULL(lv_draw_buf_create_image(NULL, 4, 4, LV_COLOR_FORMAT_ARGB8888));
    TEST_ASSERT_NULL(lv_draw_buf_create_glyph(NULL, 4, 4, LV_COLOR_FORMAT_A8));
    TEST_ASSERT_NULL(lv_draw_buf_create_layer(NULL, 4, 4, LV_COLOR_FORMAT_ARGB8888));
    TEST_ASSERT_NULL(lv_draw_buf_create_display(NULL, 4, 4, LV_COLOR_FORMAT_RGB565));
}
/*There is nothing to import, or no interface to import into*/
void test_draw_buf_args_import_null(void)
{
    static uint8_t mem[LV_DRAW_BUF_SIZE(4, 4, LV_COLOR_FORMAT_ARGB8888)];
    TEST_ASSERT_NULL(lv_draw_buf_import(NULL, mem, sizeof(mem), 4, 4, LV_COLOR_FORMAT_ARGB8888, LV_STRIDE_AUTO,
                                       LV_DRAW_BUF_IMPORT_FLAG_NONE));
    TEST_ASSERT_NULL(lv_draw_buf_import(lv_draw_buf_get_cpu_interface(), NULL, sizeof(mem), 4, 4,
                                       LV_COLOR_FORMAT_ARGB8888, LV_STRIDE_AUTO, LV_DRAW_BUF_IMPORT_FLAG_NONE));
}
#endif /*LV_BUILD_TEST*/
