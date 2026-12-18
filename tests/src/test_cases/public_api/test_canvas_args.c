#if LV_BUILD_TEST
#include "../lvgl.h"
#include "../../lvgl_private.h"
#include "lv_test_init.h"

#include "unity/unity.h"

/*The interface of the buffers that the default display draws*/
static inline const lv_draw_buf_interface_t * display_ifc(void)
{
    return lv_display_get_draw_buf_interface(lv_display_get_default());
}

static lv_obj_t * g_screen_active;

void setUp(void)
{
    g_screen_active = lv_screen_active();
}

void tearDown(void)
{
    lv_obj_clean(g_screen_active);
}

void test_canvas_empty_draw_buf(void)
{
    lv_obj_t * canvas = lv_canvas_create(g_screen_active);

    TEST_ASSERT_NULL(lv_canvas_get_draw_buf(canvas));
    lv_layer_t layer;

    lv_draw_buf_t * src_buf = lv_draw_buf_create_image(display_ifc(), 10, 10,
                                                       LV_COLOR_FORMAT_ARGB8888);
    TEST_ASSERT_NOT_NULL(src_buf);

    lv_canvas_copy_buf(canvas, NULL, src_buf, NULL);
    lv_draw_buf_destroy(src_buf);
    lv_canvas_fill_bg(canvas, lv_color_hex(0xFFFFFF), LV_OPA_COVER);
    lv_canvas_init_layer(canvas, &layer);
    lv_canvas_set_px(canvas, 0, 0, lv_color_hex(0x000000), LV_OPA_COVER);

    lv_color32_t src_px = lv_color_to_32(lv_color_hex(0x000000), LV_OPA_0);
    lv_color32_t dst_px = lv_canvas_get_px(canvas, 0, 0);
    TEST_ASSERT_TRUE(lv_color32_eq(src_px, dst_px));

    lv_canvas_set_palette(canvas, 0, src_px);
    lv_canvas_finish_layer(canvas, &layer);
}

void test_canvas_out_of_area(void)
{
    lv_obj_t * canvas = lv_canvas_create(g_screen_active);

    TEST_ASSERT_NOT_NULL(lv_canvas_create_draw_buf(canvas, 10, 10, LV_COLOR_FORMAT_ARGB8888));

    lv_color_t test_color = lv_color_hex(0x1234);

    lv_canvas_set_px(canvas, -1, -1, test_color, LV_OPA_0);
    lv_color32_t px = lv_canvas_get_px(canvas, -1, -1);
    TEST_ASSERT_EQUAL_UINT8(0x00, px.red);
    TEST_ASSERT_EQUAL_UINT8(0x00, px.green);
    TEST_ASSERT_EQUAL_UINT8(0x00, px.blue);
    TEST_ASSERT_EQUAL_UINT8(0x00, px.alpha);
}

#endif /*LV_BUILD_TEST*/
