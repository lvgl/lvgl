#if LV_BUILD_TEST
#include "../lvgl.h"

#include "unity/unity.h"

/*The interface of the buffers that the default display draws*/
static inline const lv_draw_buf_interface_t * display_ifc(void)
{
    return lv_display_get_draw_buf_interface(lv_display_get_default());
}

static lv_draw_buf_t * g_buf;

void setUp(void)
{
}

void tearDown(void)
{
    lv_draw_buf_destroy(g_buf);
    g_buf = NULL;
}

static void fill_ff(lv_draw_buf_t * buf)
{
    lv_draw_buf_mapping_t mapping;
    TEST_ASSERT_EQUAL(LV_RESULT_OK, lv_draw_buf_map(buf, NULL, LV_DRAW_BUF_ACCESS_WRITE, &mapping));
    int32_t h = lv_area_get_height(&mapping.area);
    for(int32_t y = 0; y < h; y++) {
        lv_memset((uint8_t *)mapping.data + y * mapping.stride, 0xff, mapping.stride);
    }
    lv_draw_buf_unmap(&mapping);
}

static uint32_t read_argb8888(lv_draw_buf_t * buf, int32_t x, int32_t y)
{
    lv_draw_buf_mapping_t mapping;
    TEST_ASSERT_EQUAL(LV_RESULT_OK, lv_draw_buf_map(buf, NULL, LV_DRAW_BUF_ACCESS_READ, &mapping));
    uint32_t px = *(uint32_t *)lv_draw_buf_mapping_goto_xy(&mapping, x, y);
    lv_draw_buf_unmap(&mapping);
    return px;
}

/*An area that doesn't lie inside the buffer can't be mapped, and the mapping stays empty*/
void test_draw_buf_args_map_area_out_of_range(void)
{
    g_buf = lv_draw_buf_create_image(display_ifc(), 40, 30, LV_COLOR_FORMAT_ARGB8888);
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
    g_buf = lv_draw_buf_create_image(display_ifc(), 40, 30, LV_COLOR_FORMAT_ARGB8888);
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

/*Copying needs one color format on both sides*/
void test_draw_buf_args_copy_color_format_mismatch(void)
{
    const lv_draw_buf_interface_t * ifc = lv_draw_buf_get_cpu_interface();
    g_buf = lv_draw_buf_create_layer(ifc, 4, 4, LV_COLOR_FORMAT_ARGB8888);
    lv_draw_buf_t * src = lv_draw_buf_create_layer(ifc, 4, 4, LV_COLOR_FORMAT_XRGB8888);
    TEST_ASSERT_NOT_NULL(g_buf);
    TEST_ASSERT_NOT_NULL(src);
    lv_draw_buf_clear(g_buf, NULL);
    fill_ff(src);

    lv_draw_buf_copy(g_buf, NULL, src, NULL);
    TEST_ASSERT_EQUAL_HEX32(0, read_argb8888(g_buf, 0, 0));
    lv_draw_buf_destroy(src);
}

/*An area that doesn't lie inside its buffer has nothing to copy to or from*/
void test_draw_buf_args_copy_area_out_of_range(void)
{
    const lv_draw_buf_interface_t * ifc = lv_draw_buf_get_cpu_interface();
    g_buf = lv_draw_buf_create_layer(ifc, 4, 4, LV_COLOR_FORMAT_ARGB8888);
    lv_draw_buf_t * src = lv_draw_buf_create_layer(ifc, 4, 4, LV_COLOR_FORMAT_ARGB8888);
    TEST_ASSERT_NOT_NULL(g_buf);
    TEST_ASSERT_NOT_NULL(src);
    lv_draw_buf_clear(g_buf, NULL);
    fill_ff(src);

    lv_area_t inside = {0, 0, 1, 1};
    lv_area_t partly_out = {3, 3, 4, 4};
    lv_draw_buf_copy(g_buf, &partly_out, src, &inside);
    lv_draw_buf_copy(g_buf, &inside, src, &partly_out);
    TEST_ASSERT_EQUAL_HEX32(0, read_argb8888(g_buf, 0, 0));
    TEST_ASSERT_EQUAL_HEX32(0, read_argb8888(g_buf, 3, 3));
    lv_draw_buf_destroy(src);
}
#endif /*LV_BUILD_TEST*/
