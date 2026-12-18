#if LV_BUILD_TEST
#include "../lvgl.h"
#include "../../lvgl_private.h"
#include "unity/unity.h"

static lv_obj_t * cont;
static lv_obj_t * snap_children[16];
static uint32_t snap_cnt;

static void snap_changed_cb(lv_event_t * e)
{
    TEST_ASSERT_LESS_THAN(LV_ARRAYLEN(snap_children), snap_cnt);
    snap_children[snap_cnt] = lv_event_get_param(e);
    snap_cnt++;
}

void setUp(void)
{
    cont = lv_obj_create(lv_screen_active());
    lv_obj_set_size(cont, 400, 200);
    lv_obj_set_style_pad_all(cont, 0, 0);
    lv_obj_set_style_pad_column(cont, 0, 0);
    lv_obj_set_style_border_width(cont, 0, 0);
    lv_obj_set_flex_flow(cont, LV_FLEX_FLOW_ROW);
    lv_obj_set_scroll_snap_x(cont, LV_SCROLL_SNAP_CENTER);

    for(uint32_t i = 0; i < 5; i++) {
        lv_obj_t * item = lv_obj_create(cont);
        lv_obj_set_size(item, 400, 200);
    }

    lv_obj_add_event_cb(cont, snap_changed_cb, LV_EVENT_SCROLL_SNAP_CHANGED, NULL);
    snap_cnt = 0;
    lv_refr_now(NULL);
}

void tearDown(void)
{
    lv_test_mouse_release();
    lv_test_wait(50);
    lv_obj_clean(lv_screen_active());
}

void test_scroll_snap_changed_drag(void)
{
    lv_test_mouse_move_to(300, 100);
    lv_test_mouse_press();
    lv_test_wait(50);

    /*Sent once when the scrolling starts, and once more when passing the half of the 2nd child*/
    for(uint32_t i = 0; i < 25; i++) {
        lv_test_mouse_move_by(-10, 0);
        lv_test_wait(10);
    }
    TEST_ASSERT_EQUAL(2, snap_cnt);
    TEST_ASSERT_EQUAL_PTR(lv_obj_get_child(cont, 0), snap_children[0]);
    TEST_ASSERT_EQUAL_PTR(lv_obj_get_child(cont, 1), snap_children[1]);

    /*No throw, so the release doesn't change the target and the animation sends nothing*/
    lv_test_wait(300);
    lv_test_mouse_release();
    lv_test_wait(1000);
    TEST_ASSERT_EQUAL(2, snap_cnt);
    TEST_ASSERT_EQUAL(400, lv_obj_get_scroll_x(cont));
}

void test_scroll_snap_changed_throw(void)
{
    lv_test_mouse_move_to(300, 100);
    lv_test_mouse_press();
    lv_test_wait(50);

    /*A quick swipe less then half of a child*/
    for(uint32_t i = 0; i < 5; i++) {
        lv_test_mouse_move_by(-30, 0);
        lv_test_wait(10);
    }
    uint32_t cnt_before_release = snap_cnt;
    lv_obj_t * last_before_release = snap_children[snap_cnt - 1];
    TEST_ASSERT_EQUAL_PTR(lv_obj_get_child(cont, 0), last_before_release);

    /*The predicted target is reported on release, before the snap animation*/
    lv_test_mouse_release();
    lv_test_wait(10);
    TEST_ASSERT_EQUAL(cnt_before_release + 1, snap_cnt);
    lv_obj_t * target = snap_children[snap_cnt - 1];
    TEST_ASSERT_NOT_EQUAL(lv_obj_get_child(cont, 0), target);

    lv_test_wait(1000);
    TEST_ASSERT_EQUAL(cnt_before_release + 1, snap_cnt);
    TEST_ASSERT_EQUAL(lv_obj_get_x(target), lv_obj_get_scroll_x(cont));
}

void test_scroll_snap_changed_programmatic(void)
{
    /*Sent once with the target, not for the children passed by the animation*/
    lv_obj_scroll_to_view(lv_obj_get_child(cont, 3), LV_ANIM_ON);
    TEST_ASSERT_EQUAL(1, snap_cnt);
    TEST_ASSERT_EQUAL_PTR(lv_obj_get_child(cont, 3), snap_children[0]);

    lv_test_wait(1000);
    TEST_ASSERT_EQUAL(1, snap_cnt);
    TEST_ASSERT_EQUAL(1200, lv_obj_get_scroll_x(cont));

    /*Plain scrolling doesn't report, `lv_obj_update_snap()` does*/
    lv_obj_scroll_to_x(cont, 820, LV_ANIM_OFF);
    TEST_ASSERT_EQUAL(1, snap_cnt);
    lv_obj_update_snap(cont, LV_ANIM_OFF);
    TEST_ASSERT_EQUAL(2, snap_cnt);
    TEST_ASSERT_EQUAL_PTR(lv_obj_get_child(cont, 2), snap_children[1]);
    TEST_ASSERT_EQUAL(800, lv_obj_get_scroll_x(cont));
}

void test_scroll_snap_changed_2d(void)
{
    /*A 2x2 grid of cells snapping on both axes*/
    lv_obj_clean(cont);
    lv_obj_set_layout(cont, LV_LAYOUT_NONE);
    lv_obj_set_scroll_snap_y(cont, LV_SCROLL_SNAP_CENTER);
    for(uint32_t i = 0; i < 4; i++) {
        lv_obj_t * item = lv_obj_create(cont);
        lv_obj_set_size(item, 400, 200);
        lv_obj_set_pos(item, (i % 2) * 400, (i / 2) * 200);
    }
    lv_obj_update_layout(cont);

    /*The cell closest on both axes is picked*/
    TEST_ASSERT_EQUAL_PTR(lv_obj_get_child(cont, 0), lv_indev_scroll_get_snap_child(cont, 0, 0));
    TEST_ASSERT_EQUAL_PTR(lv_obj_get_child(cont, 1), lv_indev_scroll_get_snap_child(cont, -400, 0));
    TEST_ASSERT_EQUAL_PTR(lv_obj_get_child(cont, 2), lv_indev_scroll_get_snap_child(cont, 0, -200));
    TEST_ASSERT_EQUAL_PTR(lv_obj_get_child(cont, 3), lv_indev_scroll_get_snap_child(cont, -350, -150));

    /*Scrolling to a cell reports it*/
    lv_obj_scroll_to_view(lv_obj_get_child(cont, 3), LV_ANIM_OFF);
    TEST_ASSERT_EQUAL_PTR(lv_obj_get_child(cont, 3), snap_children[snap_cnt - 1]);
    TEST_ASSERT_EQUAL(400, lv_obj_get_scroll_x(cont));
    TEST_ASSERT_EQUAL(200, lv_obj_get_scroll_y(cont));
}

#endif
