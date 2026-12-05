#if LV_BUILD_TEST
#include "../lvgl.h"
#include "../../lvgl_private.h"
#include "unity/unity.h"

void setUp(void)
{
}

void tearDown(void)
{
    lv_test_mouse_release();
    lv_test_wait(50);
    lv_obj_clean(lv_screen_active());
}

void test_scroll_snap_border(void)
{
    lv_obj_t * cont = lv_obj_create(lv_screen_active());
    lv_obj_set_size(cont, 400, 200);
    lv_obj_set_style_pad_all(cont, 0, 0);
    lv_obj_set_style_pad_column(cont, 0, 0);
    lv_obj_set_style_border_width(cont, 10, 0);
    lv_obj_set_flex_flow(cont, LV_FLEX_FLOW_ROW);
    lv_obj_set_scroll_snap_x(cont, LV_SCROLL_SNAP_START);

    uint32_t i;
    for(i = 0; i < 5; i++) {
        lv_obj_t * item = lv_obj_create(cont);
        lv_obj_set_size(item, lv_pct(100), lv_pct(100));
    }
    lv_obj_update_layout(cont);
    TEST_ASSERT_EQUAL(380, lv_obj_get_width(lv_obj_get_child(cont, 0)));

    /*The snap position is inside the border, both when scrolling to a child and when snapping*/
    lv_obj_scroll_to_view(lv_obj_get_child(cont, 2), LV_ANIM_OFF);
    TEST_ASSERT_EQUAL(760, lv_obj_get_scroll_x(cont));

    /*Already snapped, nothing changes*/
    lv_obj_update_snap(cont, LV_ANIM_OFF);
    TEST_ASSERT_EQUAL(760, lv_obj_get_scroll_x(cont));

    /*Dragging and releasing snaps to the same position*/
    lv_test_mouse_move_to(300, 100);
    lv_test_mouse_press();
    lv_test_wait(50);
    for(i = 0; i < 10; i++) {
        lv_test_mouse_move_by(-10, 0);
        lv_test_wait(10);
    }
    lv_test_wait(300);
    lv_test_mouse_release();
    lv_test_wait(1000);
    TEST_ASSERT_EQUAL(760, lv_obj_get_scroll_x(cont));
}

#endif
