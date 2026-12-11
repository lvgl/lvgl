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

static lv_obj_t * snap_row_create(void)
{
    lv_obj_t * cont = lv_obj_create(lv_screen_active());
    lv_obj_set_size(cont, 300, 120);
    lv_obj_set_style_pad_all(cont, 0, 0);
    lv_obj_set_style_border_width(cont, 0, 0);
    lv_obj_set_flex_flow(cont, LV_FLEX_FLOW_ROW);
    return cont;
}

static void snap_row_add_items(lv_obj_t * cont, uint32_t cnt)
{
    for(uint32_t i = 0; i < cnt; i++) {
        lv_obj_t * item = lv_obj_create(cont);
        lv_obj_set_size(item, 120, 80);
    }
}

static int32_t center_dist(lv_obj_t * cont, uint32_t idx)
{
    lv_obj_t * child = lv_obj_get_child(cont, idx);
    return (child->coords.x1 + child->coords.x2) / 2 - (cont->coords.x1 + cont->coords.x2) / 2;
}

void test_scroll_snap_first_child_when_set_before_children(void)
{
    /*The first child is snapped, not the one closest after creating all the children*/
    lv_obj_t * cont = snap_row_create();
    lv_obj_set_scroll_snap_x(cont, LV_SCROLL_SNAP_CENTER);
    snap_row_add_items(cont, 6);
    lv_obj_update_layout(cont);
    TEST_ASSERT_INT32_WITHIN(1, 0, center_dist(cont, 0));
}

void test_scroll_snap_when_set_after_children(void)
{
    lv_obj_t * cont = snap_row_create();
    snap_row_add_items(cont, 6);
    lv_obj_update_layout(cont);
    lv_obj_set_scroll_snap_x(cont, LV_SCROLL_SNAP_CENTER);
    lv_obj_update_layout(cont);
    TEST_ASSERT_INT32_WITHIN(1, 0, center_dist(cont, 1));
}

void test_scroll_snap_kept_when_child_added_later(void)
{
    lv_obj_t * cont = snap_row_create();
    lv_obj_set_scroll_snap_x(cont, LV_SCROLL_SNAP_CENTER);
    snap_row_add_items(cont, 3);
    lv_obj_update_layout(cont);
    lv_obj_scroll_to_view(lv_obj_get_child(cont, 2), LV_ANIM_OFF);
    snap_row_add_items(cont, 1);
    lv_obj_update_layout(cont);
    TEST_ASSERT_INT32_WITHIN(1, 0, center_dist(cont, 2));
}

#define MAX_CAPTURED 64
static lv_area_t captured[MAX_CAPTURED];
static uint32_t captured_cnt;

static void invalidate_area_cb(lv_event_t * e)
{
    TEST_ASSERT_LESS_THAN_UINT32(MAX_CAPTURED, captured_cnt);
    captured[captured_cnt++] = *(lv_area_t *)lv_event_get_param(e);
}

static bool area_was_invalidated(const lv_area_t * area)
{
    for(uint32_t i = 0; i < captured_cnt; i++) {
        if(lv_area_is_in(area, &captured[i], 0)) return true;
    }
    return false;
}

void test_scroll_snap_scrollbar_invalidated_when_child_added(void)
{
    lv_obj_t * cont = snap_row_create();
    lv_obj_set_scroll_snap_x(cont, LV_SCROLL_SNAP_CENTER);
    lv_obj_set_scrollbar_mode(cont, LV_SCROLLBAR_MODE_ON);
    snap_row_add_items(cont, 3);
    lv_refr_now(NULL);

    lv_area_t old_hor, ver;
    lv_obj_get_scrollbar_area(cont, &old_hor, &ver);
    TEST_ASSERT_GREATER_THAN(0, lv_area_get_size(&old_hor));

    /*The scrollbar gets shorter, so its old area has to be redrawn too*/
    lv_display_t * disp = lv_display_get_default();
    captured_cnt = 0;
    lv_display_add_event_cb(disp, invalidate_area_cb, LV_EVENT_INVALIDATE_AREA, NULL);
    snap_row_add_items(cont, 1);
    lv_obj_update_layout(cont);
    lv_display_remove_event_cb_with_user_data(disp, invalidate_area_cb, NULL);

    lv_area_t new_hor;
    lv_obj_get_scrollbar_area(cont, &new_hor, &ver);
    TEST_ASSERT_TRUE(area_was_invalidated(&old_hor));
    TEST_ASSERT_TRUE(area_was_invalidated(&new_hor));
}

#endif
