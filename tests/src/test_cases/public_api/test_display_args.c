#if LV_BUILD_TEST
#include "../lvgl.h"
#include "../../lvgl_private.h"

#include "unity/unity.h"

static lv_display_t * disp_def;
static lv_display_t * g_disp;

void setUp(void)
{
    disp_def = lv_display_get_default();
    lv_display_set_default(NULL);
}

void tearDown(void)
{
    lv_display_delete(g_disp);
    g_disp = NULL;
    lv_display_set_default(disp_def);
    lv_obj_clean(lv_screen_active());
}

void test_display_args_resolution_without_default_display(void)
{
    lv_display_set_resolution(lv_display_get_default(), 2, 3);
    lv_display_set_physical_resolution(lv_display_get_default(), 4, 5);
    lv_display_set_offset(lv_display_get_default(), 6, 7);

    TEST_ASSERT_EQUAL_INT32(0, lv_display_get_horizontal_resolution(lv_display_get_default()));
    TEST_ASSERT_EQUAL_INT32(0, lv_display_get_vertical_resolution(lv_display_get_default()));
    TEST_ASSERT_EQUAL_INT32(0, lv_display_get_original_horizontal_resolution(lv_display_get_default()));
    TEST_ASSERT_EQUAL_INT32(0, lv_display_get_original_vertical_resolution(lv_display_get_default()));
    TEST_ASSERT_EQUAL_INT32(0, lv_display_get_physical_horizontal_resolution(lv_display_get_default()));
    TEST_ASSERT_EQUAL_INT32(0, lv_display_get_physical_vertical_resolution(lv_display_get_default()));
    TEST_ASSERT_EQUAL_INT32(0, lv_display_get_offset_x(lv_display_get_default()));
    TEST_ASSERT_EQUAL_INT32(0, lv_display_get_offset_y(lv_display_get_default()));
    TEST_ASSERT_EQUAL(LV_ROTATION_0, lv_display_get_rotation(lv_display_get_default()));
}

void test_display_args_dpi_tile_cnt_antialiasing_without_default_display(void)
{
    lv_display_set_dpi(lv_display_get_default(), 200);
    TEST_ASSERT_EQUAL_INT32(LV_DPI_DEF, lv_display_get_dpi(lv_display_get_default()));

    lv_display_set_antialiasing(lv_display_get_default(), false);
    TEST_ASSERT_FALSE(lv_display_get_antialiasing(lv_display_get_default()));
    lv_display_set_antialiasing(lv_display_get_default(), true);
    TEST_ASSERT_FALSE(lv_display_get_antialiasing(lv_display_get_default()));

    lv_display_set_tile_cnt(lv_display_get_default(), 20);
    TEST_ASSERT_EQUAL_INT32(0, lv_display_get_tile_cnt(lv_display_get_default()));
}

void test_display_args_layers_without_default_display(void)
{
    TEST_ASSERT_NULL(lv_display_get_screen_active(lv_display_get_default()));
    TEST_ASSERT_NULL(lv_display_get_screen_prev(lv_display_get_default()));
    TEST_ASSERT_NULL(lv_display_get_layer_top(lv_display_get_default()));
    TEST_ASSERT_NULL(lv_display_get_layer_sys(lv_display_get_default()));
    TEST_ASSERT_NULL(lv_display_get_layer_bottom(lv_display_get_default()));
    TEST_ASSERT_EQUAL_UINT32(0, lv_display_get_screen_count(lv_display_get_default()));
    TEST_ASSERT_NULL(lv_display_get_screen(lv_display_get_default(), 0));
}

void test_display_args_activity_without_default_display(void)
{
    /*Triggering activity on nothing must not disturb the display that does exist*/
    lv_display_trigger_activity(disp_def);
    lv_tick_inc(1000);

    lv_display_trigger_activity(lv_display_get_default());
    lv_tick_inc(1000);
    TEST_ASSERT_EQUAL_UINT32(2000, lv_display_get_inactive_time(disp_def));
}

static void dummy_flush_cb(lv_display_t * disp, const lv_area_t * area, uint8_t * px_map)
{
    LV_UNUSED(area);
    LV_UNUSED(px_map);
    lv_display_flush_ready(disp);
}

void test_display_args_set_buffers_too_small_keeps_the_previous_buffers(void)
{
    static uint8_t user_buf[LV_DRAW_BUF_SIZE(80, 10, LV_COLOR_FORMAT_RGB565)];
    const lv_draw_buf_interface_t * ifc = lv_draw_buf_get_default_interface();
    const uint32_t stride = lv_draw_buf_get_import_stride(ifc, 80, LV_COLOR_FORMAT_RGB565);

    g_disp = lv_display_create(80, 60);
    lv_display_set_color_format(g_disp, LV_COLOR_FORMAT_RGB565);
    lv_display_set_flush_cb(g_disp, dummy_flush_cb);
    TEST_ASSERT_EQUAL(LV_RESULT_OK, lv_display_create_draw_buffers(g_disp, 1, 0, LV_DISPLAY_RENDER_MODE_DIRECT));
    lv_draw_buf_t * buf_1 = g_disp->buf_1;

    /*One byte short of a row: no row fits*/
    TEST_ASSERT_EQUAL(LV_RESULT_INVALID, lv_display_set_buffers(g_disp, user_buf, NULL, stride - 1,
                                                                LV_DISPLAY_RENDER_MODE_PARTIAL));
    TEST_ASSERT_EQUAL_PTR(buf_1, g_disp->buf_1);
    TEST_ASSERT_EQUAL(LV_DISPLAY_RENDER_MODE_DIRECT, lv_display_get_render_mode(g_disp));
}

#endif /*LV_BUILD_TEST*/
