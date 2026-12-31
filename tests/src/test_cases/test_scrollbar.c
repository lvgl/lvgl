#if LV_BUILD_TEST
#include "../lvgl.h"
#include "../../lvgl_private.h"

#include "unity/unity.h"

void setUp(void)
{
    /* Function run before every test */
}

void tearDown(void)
{
    /* Function run after every test */
    lv_obj_clean(lv_screen_active());
}

static lv_obj_t * scrollbar_test_child(int32_t x, int32_t y)
{
    lv_obj_t * child = lv_obj_create(lv_screen_active());
    lv_obj_set_scrollable(child, false);
    lv_obj_set_size(child, 200, 200);
    lv_obj_set_pos(child, x, y);
    return child;
}

void test_scrollbar_is_redrawn_when_a_child_moves_between_outside_positions(void)
{
    lv_obj_t * child = scrollbar_test_child(-10, -10);
    lv_refr_now(NULL);

    /*Out of the parent before and after the move, so the scrollbar area has to be
     *invalidated even though the child never was inside*/
    lv_obj_set_pos(child, 700, 400);
    lv_refr_now(NULL);

    /*compare_core() so the screen is not invalidated as a whole before the comparison,
     *that would repaint the scrollbars and hide the bug*/
    TEST_ASSERT_MESSAGE(lv_test_screenshot_compare_core("scrollbar_child_moved_outside.png"),
                        "scrollbar_child_moved_outside.png");
}

void test_scrollbar_is_redrawn_when_a_child_moves_into_the_parent(void)
{
    /*Hangs off the bottom edge, so the scrollbars stay visible for the whole test*/
    scrollbar_test_child(500, 400);

    lv_obj_t * mover = scrollbar_test_child(200, 1400);
    lv_refr_now(NULL);

    /*The scrollable area shrinks, so the scrollbar gets longer and has to be redrawn*/
    lv_obj_set_pos(mover, 200, 100);
    lv_refr_now(NULL);

    TEST_ASSERT_MESSAGE(lv_test_screenshot_compare_core("scrollbar_child_moved_inside.png"),
                        "scrollbar_child_moved_inside.png");
}

static void count_invalidation_event(lv_event_t * e)
{
    uint32_t * count = lv_event_get_user_data(e);
    (*count)++;
}

void test_scrollbar_invalidation_is_batched_when_children_move(void)
{
    lv_obj_t * parent = lv_obj_create(lv_screen_active());
    lv_obj_set_size(parent, 180, 180);

    for(int32_t i = 0; i < 16; i++) {
        lv_obj_t * child = lv_obj_create(parent);
        lv_obj_set_size(child, 20, 20);
        lv_obj_set_pos(child, 10, 300 + i * 2);
    }
    lv_obj_update_layout(parent);

    for(int32_t i = 0; i < 16; i++) {
        lv_obj_set_y(lv_obj_get_child(parent, i), 400 + i * 2);
    }

    uint32_t invalidations = 0;
    lv_display_t * disp = lv_display_get_default();
    /*In FULL mode invalidation sends a refresh request instead of an area event.*/
    lv_event_code_t inv_event = (lv_display_get_render_mode(disp) == LV_DISPLAY_RENDER_MODE_FULL)
                                ? LV_EVENT_REFR_REQUEST : LV_EVENT_INVALIDATE_AREA;
    lv_display_add_event_cb(disp, count_invalidation_event, inv_event, &invalidations);
    lv_obj_update_layout(parent);
    lv_display_remove_event_cb_with_user_data(disp, count_invalidation_event, &invalidations);

    /*The children are clipped, leaving only the old and new scrollbar areas.*/
    TEST_ASSERT_GREATER_THAN_UINT32(0, invalidations);
    TEST_ASSERT_LESS_OR_EQUAL_UINT32(2, invalidations);
}

static uint32_t read_pixel_rgb(lv_draw_buf_t * buf, int32_t x, int32_t y)
{
    lv_draw_buf_mapping_t mapping;
    TEST_ASSERT_EQUAL(LV_RESULT_OK, lv_draw_buf_map(buf, NULL, LV_DRAW_BUF_ACCESS_READ, &mapping));
    uint32_t pixel = *(const uint32_t *)lv_draw_buf_mapping_goto_xy(&mapping, x, y) & 0xffffff;
    lv_draw_buf_unmap(&mapping);
    return pixel;
}

void test_scrollbar_is_redrawn_when_all_children_move_out_and_back(void)
{
    lv_obj_t * parent = lv_obj_create(lv_screen_active());
    lv_obj_remove_style_all(parent);
    lv_obj_set_pos(parent, 20, 20);
    lv_obj_set_size(parent, 180, 180);
    lv_obj_set_style_bg_color(parent, lv_color_hex(0xffffff), LV_PART_MAIN);
    lv_obj_set_style_bg_opa(parent, LV_OPA_COVER, LV_PART_MAIN);
    lv_obj_set_style_bg_color(parent, lv_color_hex(0xff0000), LV_PART_SCROLLBAR);
    lv_obj_set_style_bg_opa(parent, LV_OPA_COVER, LV_PART_SCROLLBAR);
    lv_obj_set_style_width(parent, 8, LV_PART_SCROLLBAR);
    lv_obj_set_scroll_dir(parent, LV_DIR_VER);
    lv_obj_set_scrollbar_mode(parent, LV_SCROLLBAR_MODE_AUTO);

    lv_obj_t * first = lv_obj_create(parent);
    lv_obj_t * second = lv_obj_create(parent);
    lv_obj_set_size(first, 20, 20);
    lv_obj_set_size(second, 20, 20);
    lv_obj_set_pos(first, 10, 10);
    lv_obj_set_pos(second, 50, 40);
    lv_obj_t * grandchild = lv_obj_create(first);
    lv_obj_set_size(grandchild, 5, 5);
    lv_refr_now(NULL);
    lv_area_t grandchild_before;
    lv_obj_get_coords(grandchild, &grandchild_before);

    lv_obj_set_y(first, 300);
    lv_obj_set_y(second, 400);
    lv_refr_now(NULL);
    lv_area_t grandchild_after;
    lv_obj_get_coords(grandchild, &grandchild_after);
    TEST_ASSERT_EQUAL_INT32(grandchild_before.y1 + 290, grandchild_after.y1);

    lv_area_t hor_area;
    lv_area_t ver_area;
    lv_obj_get_scrollbar_area(parent, &hor_area, &ver_area);
    TEST_ASSERT_GREATER_THAN_INT32(0, lv_area_get_size(&ver_area));
    int32_t x = (ver_area.x1 + ver_area.x2) / 2;
    int32_t y = (ver_area.y1 + ver_area.y2) / 2;
    lv_draw_buf_t * buf = lv_display_get_buf_active(lv_display_get_default());
    uint32_t partial = read_pixel_rgb(buf, x, y);

    lv_obj_invalidate(parent);
    lv_refr_now(NULL);
    uint32_t full = read_pixel_rgb(buf, x, y);
    TEST_ASSERT_EQUAL_HEX32(0xff0000, full);
    TEST_ASSERT_EQUAL_HEX32(full, partial);

    lv_obj_set_y(first, 10);
    lv_obj_set_y(second, 40);
    lv_refr_now(NULL);
    partial = read_pixel_rgb(buf, x, y);

    lv_obj_invalidate(parent);
    lv_refr_now(NULL);
    full = read_pixel_rgb(buf, x, y);
    TEST_ASSERT_EQUAL_HEX32(0xffffff, full);
    TEST_ASSERT_EQUAL_HEX32(full, partial);
    lv_obj_get_coords(grandchild, &grandchild_after);
    TEST_ASSERT_EQUAL_INT32(grandchild_before.y1, grandchild_after.y1);

    /*One sibling moves in while the other moves out in the same layout pass.*/
    lv_obj_set_y(first, 300);
    lv_refr_now(NULL);
    lv_obj_get_scrollbar_area(parent, &hor_area, &ver_area);
    x = (ver_area.x1 + ver_area.x2) / 2;
    y = ver_area.y2 - 1;
    TEST_ASSERT_EQUAL_HEX32(0xff0000, read_pixel_rgb(buf, x, y));
    lv_obj_set_y(first, 10);
    lv_obj_set_y(second, 400);
    lv_refr_now(NULL);
    partial = read_pixel_rgb(buf, x, y);
    lv_obj_invalidate(parent);
    lv_refr_now(NULL);
    full = read_pixel_rgb(buf, x, y);
    TEST_ASSERT_EQUAL_HEX32(0xffffff, full);
    TEST_ASSERT_EQUAL_HEX32(full, partial);

    /*Deleting a child schedules scroll readjustment after the alignment loop.*/
    lv_obj_set_y(first, 300);
    lv_obj_set_y(second, 400);
    lv_obj_update_layout(parent);
    lv_obj_scroll_to_y(parent, 200, LV_ANIM_OFF);
    TEST_ASSERT_GREATER_THAN_INT32(0, lv_obj_get_scroll_y(parent));
    lv_obj_delete(second);
    lv_obj_set_y(first, 10);
    lv_obj_update_layout(parent);
    TEST_ASSERT_EQUAL_INT32(0, lv_obj_get_scroll_y(parent));
}

void test_scrollbar_vertical(void)
{
    lv_obj_set_flex_flow(lv_screen_active(), LV_FLEX_FLOW_ROW);

    const int32_t inner_sizes[] = {100, 500, 1000, 5000, 100000, 500000, 1000000, 4000000};
    for(size_t i = 0; i < sizeof(inner_sizes) / sizeof(inner_sizes[0]); i++) {
        lv_obj_t * wrapper = lv_obj_create(lv_screen_active());
        lv_obj_set_flex_grow(wrapper, 1);
        lv_obj_set_height(wrapper, LV_PCT(100));

        lv_obj_t * inner = lv_obj_create(wrapper);
        lv_obj_set_size(inner, LV_PCT(100), inner_sizes[i]);
    }

    TEST_ASSERT_EQUAL_SCREENSHOT("scrollbar_vertical.png");
}

void test_scrollbar_horizontal(void)
{
    lv_obj_set_flex_flow(lv_screen_active(), LV_FLEX_FLOW_COLUMN);

    const int32_t inner_sizes[] = {100, 500, 1000, 5000, 100000, 500000, 1000000, 4000000};
    for(size_t i = 0; i < sizeof(inner_sizes) / sizeof(inner_sizes[0]); i++) {
        lv_obj_t * wrapper = lv_obj_create(lv_screen_active());
        lv_obj_set_flex_grow(wrapper, 1);
        lv_obj_set_width(wrapper, LV_PCT(100));

        lv_obj_t * inner = lv_obj_create(wrapper);
        lv_obj_set_size(inner, inner_sizes[i], LV_PCT(100));
    }

    TEST_ASSERT_EQUAL_SCREENSHOT("scrollbar_horizontal.png");
}

#endif
