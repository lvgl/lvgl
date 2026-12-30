#if LV_BUILD_TEST
#include "../lvgl.h"
#include "../../lvgl_private.h"
#include "unity/unity.h"
#include <string.h>

void setUp(void)
{
    /* Function run before every test */
    lv_translation_init();
}

void tearDown(void)
{
    /* Function run after every test */
    lv_obj_clean(lv_screen_active());

    /*Workaround the reset the translations across tests*/
    lv_translation_deinit();
}

void test_dropdown_create_delete(void)
{
    lv_dropdown_create(lv_screen_active());
    TEST_ASSERT_EQUAL(2, lv_obj_get_child_count(lv_screen_active()));

    lv_obj_t * dd2 = lv_dropdown_create(lv_screen_active());
    lv_obj_set_pos(dd2, 200, 0);
    TEST_ASSERT_EQUAL(4, lv_obj_get_child_count(lv_screen_active()));
    TEST_ASSERT_FALSE(lv_dropdown_is_open(dd2));
    lv_dropdown_open(dd2);
    TEST_ASSERT_EQUAL(4, lv_obj_get_child_count(lv_screen_active()));
    TEST_ASSERT_TRUE(lv_dropdown_is_open(dd2));
    lv_dropdown_open(dd2);    /*Try to open again*/
    TEST_ASSERT_EQUAL(4, lv_obj_get_child_count(lv_screen_active()));

    lv_obj_t * dd3 = lv_dropdown_create(lv_screen_active());
    lv_obj_set_pos(dd3, 400, 0);
    TEST_ASSERT_EQUAL(6, lv_obj_get_child_count(lv_screen_active()));
    lv_dropdown_open(dd3);
    TEST_ASSERT_EQUAL(6, lv_obj_get_child_count(lv_screen_active()));
    lv_dropdown_close(dd3);
    TEST_ASSERT_EQUAL(6, lv_obj_get_child_count(lv_screen_active()));
    lv_dropdown_close(dd3);   /*Try to close again*/
    TEST_ASSERT_EQUAL(6, lv_obj_get_child_count(lv_screen_active()));

    lv_obj_delete(dd2);
    TEST_ASSERT_EQUAL(4, lv_obj_get_child_count(lv_screen_active()));

    lv_obj_clean(lv_screen_active());
    TEST_ASSERT_EQUAL(0, lv_obj_get_child_count(lv_screen_active()));

}

void test_dropdown_set_options(void)
{

    lv_mem_monitor_t m1;
    lv_mem_monitor(&m1);

    lv_obj_t * dd1 = lv_dropdown_create(lv_screen_active());
    TEST_ASSERT_EQUAL_STRING("Option 1\nOption 2\nOption 3", lv_dropdown_get_options(dd1));
    TEST_ASSERT_EQUAL(3, lv_dropdown_get_option_count(dd1));

    lv_dropdown_set_options(dd1, "a1\nb2\nc3\nd4\ne5\nf6");
    TEST_ASSERT_EQUAL_STRING("a1\nb2\nc3\nd4\ne5\nf6", lv_dropdown_get_options(dd1));
    TEST_ASSERT_EQUAL(6, lv_dropdown_get_option_count(dd1));

    lv_obj_set_width(dd1, 200);
    lv_dropdown_open(dd1);
    lv_obj_update_layout(dd1);
    TEST_ASSERT_EQUAL(200, lv_obj_get_width(lv_dropdown_get_list(dd1)));

    lv_dropdown_close(dd1);

    lv_dropdown_add_option(dd1, "x0", 0);
    TEST_ASSERT_EQUAL_STRING("x0\na1\nb2\nc3\nd4\ne5\nf6", lv_dropdown_get_options(dd1));
    TEST_ASSERT_EQUAL(7, lv_dropdown_get_option_count(dd1));

    lv_dropdown_add_option(dd1, "y0", 3);
    TEST_ASSERT_EQUAL_STRING("x0\na1\nb2\ny0\nc3\nd4\ne5\nf6", lv_dropdown_get_options(dd1));
    TEST_ASSERT_EQUAL(8, lv_dropdown_get_option_count(dd1));

    lv_dropdown_add_option(dd1, "z0", LV_DROPDOWN_POS_LAST);
    TEST_ASSERT_EQUAL_STRING("x0\na1\nb2\ny0\nc3\nd4\ne5\nf6\nz0", lv_dropdown_get_options(dd1));
    TEST_ASSERT_EQUAL(9, lv_dropdown_get_option_count(dd1));

    lv_dropdown_clear_options(dd1);
    TEST_ASSERT_EQUAL_STRING("", lv_dropdown_get_options(dd1));
    TEST_ASSERT_EQUAL(0, lv_dropdown_get_option_count(dd1));

    lv_dropdown_set_options(dd1, "o1\no2"); /*Just to add some content before lv_dropdown_set_options_static*/

    lv_dropdown_set_options_static(dd1, "a1\nb2\nc3\nd4\ne5\nf6");
    TEST_ASSERT_EQUAL_STRING("a1\nb2\nc3\nd4\ne5\nf6", lv_dropdown_get_options(dd1));
    TEST_ASSERT_EQUAL(6, lv_dropdown_get_option_count(dd1));

    lv_dropdown_add_option(dd1, "x0", 0);
    TEST_ASSERT_EQUAL_STRING("x0\na1\nb2\nc3\nd4\ne5\nf6", lv_dropdown_get_options(dd1));
    TEST_ASSERT_EQUAL(7, lv_dropdown_get_option_count(dd1));

    lv_dropdown_add_option(dd1, "y0", 3);
    TEST_ASSERT_EQUAL_STRING("x0\na1\nb2\ny0\nc3\nd4\ne5\nf6", lv_dropdown_get_options(dd1));
    TEST_ASSERT_EQUAL(8, lv_dropdown_get_option_count(dd1));

    lv_dropdown_add_option(dd1, "z0", LV_DROPDOWN_POS_LAST);
    TEST_ASSERT_EQUAL_STRING("x0\na1\nb2\ny0\nc3\nd4\ne5\nf6\nz0", lv_dropdown_get_options(dd1));
    TEST_ASSERT_EQUAL(9, lv_dropdown_get_option_count(dd1));

    lv_dropdown_clear_options(dd1);
    TEST_ASSERT_EQUAL_STRING("", lv_dropdown_get_options(dd1));
    TEST_ASSERT_EQUAL(0, lv_dropdown_get_option_count(dd1));

    lv_obj_delete(dd1);

    lv_mem_monitor_t m2;
    lv_mem_monitor(&m2);
    TEST_ASSERT_UINT_WITHIN(48, m1.free_size, m2.free_size);
}

void test_dropdown_set_options_while_open(void)
{
    lv_obj_t * dd = lv_dropdown_create(lv_screen_active());
    lv_dropdown_set_options(dd, "a\nb");
    lv_dropdown_open(dd);

    lv_obj_t * list = lv_dropdown_get_list(dd);
    lv_obj_t * label = lv_obj_get_child(list, 0);

    /*The list label shows the options as static text: it must follow them when they are replaced or freed*/
    lv_dropdown_set_options(dd, "a much longer option\nthat needs a new buffer\nc");
    TEST_ASSERT_EQUAL_PTR(lv_dropdown_get_options(dd), lv_label_get_text(label));
    lv_refr_now(NULL);

    lv_dropdown_add_option(dd, "d", LV_DROPDOWN_POS_LAST);
    TEST_ASSERT_EQUAL_PTR(lv_dropdown_get_options(dd), lv_label_get_text(label));
    lv_refr_now(NULL);

    lv_dropdown_set_options_static(dd, "x\ny");
    TEST_ASSERT_EQUAL_STRING("x\ny", lv_label_get_text(label));
    lv_refr_now(NULL);

    lv_dropdown_clear_options(dd);
    TEST_ASSERT_EQUAL_STRING("", lv_label_get_text(label));
    lv_refr_now(NULL);

    lv_obj_delete(dd);
}

void test_dropdown_select_after_clearing_options(void)
{
    lv_obj_t * dd = lv_dropdown_create(lv_screen_active());
    lv_dropdown_set_options(dd, "One\nTwo\nThree");
    lv_dropdown_set_selected(dd, 2);
    lv_dropdown_clear_options(dd);

    /*The request equals the old selection, but there are no options left.*/
    lv_dropdown_set_selected(dd, 2);
    TEST_ASSERT_EQUAL_UINT32(0, lv_dropdown_get_selected(dd));
    lv_obj_delete(dd);
}

void test_dropdown_select_with_no_options(void)
{
    lv_obj_t * dd = lv_dropdown_create(lv_screen_active());
    lv_dropdown_clear_options(dd);

    lv_dropdown_set_selected(dd, UINT32_MAX);
    TEST_ASSERT_EQUAL_UINT32(0, lv_dropdown_get_selected(dd));
    lv_dropdown_set_selected(dd, 1);
    TEST_ASSERT_EQUAL_UINT32(0, lv_dropdown_get_selected(dd));
    lv_dropdown_set_selected(dd, 0);
    TEST_ASSERT_EQUAL_UINT32(0, lv_dropdown_get_selected(dd));

    /*An explicitly configured empty option is still a valid option.*/
    lv_dropdown_set_options(dd, "");
    TEST_ASSERT_EQUAL_UINT32(1, lv_dropdown_get_option_count(dd));
    lv_dropdown_set_selected(dd, UINT32_MAX);
    TEST_ASSERT_EQUAL_UINT32(0, lv_dropdown_get_selected(dd));

    lv_dropdown_set_options(dd, "a\nb\nc");
    lv_dropdown_set_selected(dd, 2);
    TEST_ASSERT_EQUAL_UINT32(2, lv_dropdown_get_selected(dd));
    lv_obj_delete(dd);
}

static void reflow_lifecycle_event_cb(lv_event_t * e)
{
    uint32_t * counts = lv_event_get_user_data(e);
    if(lv_event_get_code(e) == LV_EVENT_READY) counts[0]++;
    if(lv_event_get_code(e) == LV_EVENT_CANCEL) counts[1]++;
}

void test_dropdown_relayout_options_while_open(void)
{
    uint32_t counts[2] = {0, 0};
    lv_obj_t * dd = lv_dropdown_create(lv_screen_active());
    lv_obj_set_width(dd, 80);
    lv_obj_add_event_cb(dd, reflow_lifecycle_event_cb, LV_EVENT_ALL, counts);
    lv_dropdown_set_options(dd, "a\nb");
    lv_dropdown_open(dd);
    lv_obj_t * list = lv_dropdown_get_list(dd);
    int32_t original_w = lv_obj_get_width(list);
    int32_t original_h = lv_obj_get_height(list);

    lv_dropdown_set_options(dd, "a much longer option\nsecond option\nthird option");
    TEST_ASSERT_GREATER_THAN(original_w, lv_obj_get_width(list));
    TEST_ASSERT_GREATER_THAN(original_h, lv_obj_get_height(list));
    int32_t grown_h = lv_obj_get_height(list);

    lv_dropdown_set_selected(dd, 2);
    lv_dropdown_set_options_static(dd, "x");
    TEST_ASSERT_LESS_THAN(grown_h, lv_obj_get_height(list));
    TEST_ASSERT_EQUAL_UINT32(0, lv_dropdown_get_selected(dd));

    lv_dropdown_clear_options(dd);
    TEST_ASSERT_TRUE(lv_dropdown_is_open(dd));
    TEST_ASSERT_EQUAL_UINT32(0, lv_dropdown_get_option_count(dd));
    TEST_ASSERT_EQUAL_STRING("", lv_label_get_text(lv_obj_get_child(list, 0)));
    TEST_ASSERT_EQUAL_UINT32(1, counts[0]);
    TEST_ASSERT_EQUAL_UINT32(0, counts[1]);

    lv_dropdown_close(dd);
    lv_dropdown_open(dd);
    TEST_ASSERT_EQUAL_UINT32(2, counts[0]);
    TEST_ASSERT_EQUAL_UINT32(1, counts[1]);
    lv_dropdown_add_option(dd, "restored", LV_DROPDOWN_POS_LAST);
    TEST_ASSERT_EQUAL_STRING("restored", lv_label_get_text(lv_obj_get_child(list, 0)));
    TEST_ASSERT_EQUAL_UINT32(1, lv_dropdown_get_option_count(dd));
    TEST_ASSERT_EQUAL_UINT32(2, counts[0]);
    TEST_ASSERT_EQUAL_UINT32(1, counts[1]);
    lv_dropdown_close(dd);
    lv_obj_delete(dd);
}

void test_dropdown_select(void)
{
    lv_obj_t * dd1 = lv_dropdown_create(lv_screen_active());
    lv_dropdown_set_selected(dd1, 2);

    TEST_ASSERT_EQUAL(2, lv_dropdown_get_selected(dd1));

    char buf[32];
    memset(buf, 0x00, sizeof(buf));
    lv_dropdown_get_selected_str(dd1, buf, sizeof(buf));
    TEST_ASSERT_EQUAL_STRING("Option 3", buf);

    memset(buf, 0x00, sizeof(buf));
    lv_dropdown_get_selected_str(dd1, buf, 4);
    TEST_ASSERT_EQUAL_STRING("Opt", buf);

    /*Out of range*/
    lv_dropdown_set_selected(dd1, 3);
    TEST_ASSERT_EQUAL(2, lv_dropdown_get_selected(dd1));
}

void test_dropdown_click(void)
{
    lv_obj_clean(lv_screen_active());
    lv_obj_t * dd1 = lv_dropdown_create(lv_screen_active());
    lv_obj_update_layout(dd1);

    TEST_ASSERT_FALSE(lv_dropdown_is_open(dd1));
    lv_test_mouse_click_at(dd1->coords.x1 + 5, dd1->coords.y1 + 5);
    TEST_ASSERT_TRUE(lv_dropdown_is_open(dd1));

    lv_obj_t * list = lv_dropdown_get_list(dd1);
    TEST_ASSERT_EQUAL(0, lv_dropdown_get_selected(dd1));
    lv_test_mouse_click_at(list->coords.x1 + 5, list->coords.y2 - 25);
    TEST_ASSERT_EQUAL(2, lv_dropdown_get_selected(dd1));
    TEST_ASSERT_FALSE(lv_dropdown_is_open(dd1));
}

static uint32_t event_cnt;
static void dd_event(lv_event_t * e)
{
    LV_UNUSED(e);
    event_cnt++;
}

void test_dropdown_keypad(void)
{
    lv_obj_clean(lv_screen_active());

    lv_group_t * g = lv_group_create();
    lv_indev_set_group(lv_test_indev_get_indev(LV_INDEV_TYPE_KEYPAD), g);

    lv_obj_t * dd1 = lv_dropdown_create(lv_screen_active());
    lv_obj_set_pos(dd1, 20, 20);
    lv_dropdown_set_options(dd1, "1\n2\n3\n4\n5\n6\n7\n8");
    lv_group_add_obj(g, dd1);
    lv_obj_add_event_cb(dd1, dd_event, LV_EVENT_VALUE_CHANGED, NULL);

    lv_obj_t * dd2 = lv_dropdown_create(lv_screen_active());
    lv_obj_set_pos(dd2, 300, 20);
    lv_group_add_obj(g, dd2);

    event_cnt = 0;

    TEST_ASSERT_FALSE(lv_dropdown_is_open(dd1));
    TEST_ASSERT_FALSE(lv_dropdown_is_open(dd2));
    lv_test_key_hit(LV_KEY_ENTER);
    TEST_ASSERT_TRUE(lv_dropdown_is_open(dd1));
    TEST_ASSERT_FALSE(lv_dropdown_is_open(dd2));

    lv_test_key_hit(LV_KEY_DOWN);
    lv_test_key_hit(LV_KEY_RIGHT);  /*Same as down*/
    lv_test_key_hit(LV_KEY_ENTER);
    TEST_ASSERT_FALSE(lv_dropdown_is_open(dd1));
    TEST_ASSERT_EQUAL(2, lv_dropdown_get_selected(dd1));
    TEST_ASSERT_EQUAL(1, event_cnt);

    lv_test_key_hit(LV_KEY_DOWN); /*Open the list too*/
    TEST_ASSERT_NOT_NULL(lv_dropdown_get_list(dd1));
    lv_test_key_hit(LV_KEY_DOWN);
    lv_test_key_hit(LV_KEY_ENTER);
    TEST_ASSERT_FALSE(lv_dropdown_is_open(dd1));
    TEST_ASSERT_EQUAL(3, lv_dropdown_get_selected(dd1));
    TEST_ASSERT_EQUAL(2, event_cnt);

    lv_test_key_hit(LV_KEY_RIGHT); /*Open the list too*/
    TEST_ASSERT_NOT_NULL(lv_dropdown_get_list(dd1));
    lv_test_key_hit(LV_KEY_RIGHT);
    lv_test_key_hit(LV_KEY_ENTER);
    TEST_ASSERT_FALSE(lv_dropdown_is_open(dd1));
    TEST_ASSERT_EQUAL(4, lv_dropdown_get_selected(dd1));
    TEST_ASSERT_EQUAL(3, event_cnt);

    lv_test_key_hit(LV_KEY_LEFT); /*Open the list too*/
    TEST_ASSERT_TRUE(lv_dropdown_is_open(dd1));
    lv_test_key_hit(LV_KEY_LEFT);
    lv_test_key_hit(LV_KEY_ENTER);
    TEST_ASSERT_FALSE(lv_dropdown_is_open(dd1));
    TEST_ASSERT_EQUAL(3, lv_dropdown_get_selected(dd1));
    TEST_ASSERT_EQUAL(4, event_cnt);

    lv_test_key_hit(LV_KEY_UP); /*Open the list too*/
    TEST_ASSERT_NOT_NULL(lv_dropdown_get_list(dd1));
    lv_test_key_hit(LV_KEY_UP);
    lv_test_key_hit(LV_KEY_ENTER);
    TEST_ASSERT_FALSE(lv_dropdown_is_open(dd1));
    TEST_ASSERT_EQUAL(2, lv_dropdown_get_selected(dd1));
    TEST_ASSERT_EQUAL(5, event_cnt);

    lv_test_key_hit(LV_KEY_UP);
    lv_test_key_hit(LV_KEY_UP);
    lv_test_key_hit(LV_KEY_UP);
    lv_test_key_hit(LV_KEY_UP);
    lv_test_key_hit(LV_KEY_ENTER);
    TEST_ASSERT_FALSE(lv_dropdown_is_open(dd1));
    TEST_ASSERT_EQUAL(0, lv_dropdown_get_selected(dd1));
    TEST_ASSERT_EQUAL(6, event_cnt);

    lv_test_key_hit(LV_KEY_DOWN);
    lv_test_key_hit(LV_KEY_DOWN);
    lv_test_key_hit(LV_KEY_DOWN);
    lv_test_key_hit(LV_KEY_DOWN);
    lv_test_key_hit(LV_KEY_DOWN);
    lv_test_key_hit(LV_KEY_DOWN);
    lv_test_key_hit(LV_KEY_DOWN);
    lv_test_key_hit(LV_KEY_DOWN);
    lv_test_key_hit(LV_KEY_DOWN);
    lv_test_key_hit(LV_KEY_ENTER);
    TEST_ASSERT_FALSE(lv_dropdown_is_open(dd1));
    TEST_ASSERT_EQUAL(7, lv_dropdown_get_selected(dd1));
    TEST_ASSERT_EQUAL(7, event_cnt);

    lv_test_key_hit(LV_KEY_ENTER);
    TEST_ASSERT_TRUE(lv_dropdown_is_open(dd1));

    lv_test_key_hit(LV_KEY_NEXT);
    TEST_ASSERT_FALSE(lv_dropdown_is_open(dd1));
    TEST_ASSERT_FALSE(lv_dropdown_is_open(dd2));

    lv_test_key_hit(LV_KEY_ENTER);
    TEST_ASSERT_FALSE(lv_dropdown_is_open(dd1));
    TEST_ASSERT_NOT_NULL(lv_dropdown_get_list(dd2));

    lv_indev_set_group(lv_test_indev_get_indev(LV_INDEV_TYPE_KEYPAD), NULL);
    lv_group_delete(g);
}

void test_dropdown_encoder(void)
{
    lv_obj_clean(lv_screen_active());

    lv_group_t * g = lv_group_create();
    lv_indev_set_group(lv_test_indev_get_indev(LV_INDEV_TYPE_ENCODER), g);

    lv_obj_t * dd1 = lv_dropdown_create(lv_screen_active());
    lv_obj_set_pos(dd1, 20, 20);
    lv_dropdown_set_options(dd1, "1\n2\n3\n4\n5\n6\n7\n8");
    lv_group_add_obj(g, dd1);
    lv_obj_add_event_cb(dd1, dd_event, LV_EVENT_VALUE_CHANGED, NULL);

    lv_obj_t * dd2 = lv_dropdown_create(lv_screen_active());
    lv_obj_set_pos(dd2, 300, 20);
    lv_group_add_obj(g, dd2);

    event_cnt = 0;

    TEST_ASSERT_FALSE(lv_dropdown_is_open(dd1));
    TEST_ASSERT_FALSE(lv_dropdown_is_open(dd2));
    lv_test_encoder_click();
    TEST_ASSERT_TRUE(lv_dropdown_is_open(dd1));
    TEST_ASSERT_FALSE(lv_dropdown_is_open(dd2));

    lv_test_encoder_turn(5);
    lv_test_encoder_click();
    TEST_ASSERT_FALSE(lv_dropdown_is_open(dd1));
    TEST_ASSERT_EQUAL(5, lv_dropdown_get_selected(dd1));
    TEST_ASSERT_EQUAL(1, event_cnt);

    lv_test_encoder_click();
    lv_test_encoder_turn(-1);
    lv_test_encoder_click();
    TEST_ASSERT_EQUAL(4, lv_dropdown_get_selected(dd1));
    TEST_ASSERT_EQUAL(2, event_cnt);

    lv_test_encoder_click();
    lv_test_encoder_turn(2);
    lv_test_encoder_press();
    lv_test_wait(1000);  //Long press
    lv_test_encoder_release();
    lv_test_wait(50);
    TEST_ASSERT_FALSE(lv_dropdown_is_open(dd1));
    TEST_ASSERT_EQUAL(4, lv_dropdown_get_selected(dd1));
    TEST_ASSERT_EQUAL(2, event_cnt);

    lv_test_encoder_turn(1);
    lv_test_encoder_click();
    TEST_ASSERT_FALSE(lv_dropdown_is_open(dd1));
    TEST_ASSERT_TRUE(lv_dropdown_is_open(dd2));

    lv_indev_set_group(lv_test_indev_get_indev(LV_INDEV_TYPE_ENCODER), NULL);
    lv_group_delete(g);
}

void test_dropdown_render_1(void)
{
    lv_obj_clean(lv_screen_active());

    lv_obj_t * dd1 = lv_dropdown_create(lv_screen_active());
    lv_obj_set_pos(dd1, 10, 10);
    lv_dropdown_set_selected(dd1, 1);

    lv_obj_t * dd2 = lv_dropdown_create(lv_screen_active());
    lv_obj_set_pos(dd2, 200, 10);
    lv_obj_set_width(dd2, 200);
    lv_dropdown_set_selected(dd2, 2);
    lv_dropdown_open(dd2);
    TEST_ASSERT_TRUE(lv_dropdown_get_selected_highlight(dd2));
    lv_dropdown_set_selected_highlight(dd2, false);
    TEST_ASSERT_FALSE(lv_dropdown_get_selected_highlight(dd2));

    lv_obj_t * dd3 = lv_dropdown_create(lv_screen_active());
    lv_obj_set_style_pad_hor(dd3, 5, 0);
    lv_obj_set_style_pad_ver(dd3, 20, 0);
    lv_obj_set_pos(dd3, 500, 150);
    TEST_ASSERT_EQUAL_PTR(NULL, lv_dropdown_get_text(dd3));
    lv_dropdown_set_text(dd3, "A text");
    TEST_ASSERT_EQUAL_STRING("A text", lv_dropdown_get_text(dd3));

    lv_dropdown_set_selected(dd3, 2);

    TEST_ASSERT_EQUAL(LV_DIR_BOTTOM, lv_dropdown_get_dir(dd3));
    lv_dropdown_set_dir(dd3, LV_DIR_LEFT);
    TEST_ASSERT_EQUAL(LV_DIR_LEFT, lv_dropdown_get_dir(dd3));

    TEST_ASSERT_EQUAL_STRING(LV_SYMBOL_DOWN, lv_dropdown_get_symbol(dd3));
    lv_dropdown_set_symbol(dd3, LV_SYMBOL_LEFT);
    TEST_ASSERT_EQUAL_STRING(LV_SYMBOL_LEFT, lv_dropdown_get_symbol(dd3));

    lv_dropdown_set_options(dd3, "a0\na1\na2\na3\na4\na5\na6\na7\na8\na9\na10\na11\na12\na13\na14\na15\na16");
    lv_dropdown_open(dd3);
    lv_obj_t * list = lv_dropdown_get_list(dd3);
    lv_obj_set_style_text_line_space(list, 5, 0);
    lv_obj_set_style_bg_color(list, lv_color_hex3(0xf00), LV_PART_SELECTED | LV_STATE_CHECKED);
    lv_dropdown_set_selected(dd3, 3);

    TEST_ASSERT_EQUAL_SCREENSHOT("widgets/dropdown_1.png");
}

void test_dropdown_render_2(void)
{
    lv_obj_clean(lv_screen_active());
    LV_IMAGE_DECLARE(test_image_caret_down);
    lv_obj_t * dd1 = lv_dropdown_create(lv_screen_active());
    lv_dropdown_set_text(dd1, "Short");
    lv_dropdown_set_options(dd1, "1\n2");
    lv_dropdown_set_symbol(dd1, &test_image_caret_down);
    lv_dropdown_open(dd1);

    lv_obj_t * dd2 = lv_dropdown_create(lv_screen_active());
    lv_dropdown_set_text_static(dd2, "Go Up");
    lv_dropdown_set_options(dd2, "1\n2\n3\n4\n5\n6\n7\n8\n9\n10\n11\n12\n13\n14\n15");
    lv_dropdown_set_symbol(dd2, NULL);
    lv_obj_align(dd2, LV_ALIGN_LEFT_MID, 150, 50);
    lv_dropdown_open(dd2);

    lv_obj_t * dd3 = lv_dropdown_create(lv_screen_active());
    lv_obj_set_height(dd3, 70);
    lv_dropdown_set_text(dd3, "Limit Down");
    lv_dropdown_set_options(dd3, "1aaaaaaaaaaaaaaaa\n2\n3\n4\n5\n6\n7\n8\n9\n10\n11\n12\n13\n14\n15");
    lv_obj_align(dd3, LV_ALIGN_LEFT_MID, 300, -10);
    lv_dropdown_open(dd3);

    lv_obj_t * dd4 = lv_dropdown_create(lv_screen_active());
    lv_dropdown_set_text(dd4, "Limit Top");
    lv_dropdown_set_options(dd4, "1aaaaaaaaaaaaaaaa\n2\n3\n4\n5\n6\n7\n8\n9\n10\n11\n12\n13\n14\n15");
    lv_obj_align(dd4, LV_ALIGN_LEFT_MID, 450, 10);
    lv_dropdown_set_dir(dd4, LV_DIR_TOP);
    lv_dropdown_set_symbol(dd4, LV_SYMBOL_UP);
    lv_dropdown_open(dd4);

    lv_obj_t * dd5 = lv_dropdown_create(lv_screen_active());
    lv_dropdown_set_text(dd5, "Go Down");
    lv_dropdown_set_options(dd5, "1\n2\n3\n4\n5\n6\n7\n8\n9\n10\n11\n12\n13\n14\n15");
    lv_dropdown_set_dir(dd5, LV_DIR_TOP);
    lv_dropdown_set_symbol(dd5, LV_SYMBOL_UP);
    lv_obj_align(dd5, LV_ALIGN_LEFT_MID, 650, -200);
    lv_dropdown_open(dd5);

    lv_obj_t * dd6 = lv_dropdown_create(lv_screen_active());
    lv_dropdown_set_text_static(dd6, "Right");
    lv_dropdown_set_options(dd6, "1aaa\n2aa\n3aa");
    lv_dropdown_set_dir(dd6, LV_DIR_RIGHT);
    lv_dropdown_set_symbol(dd6, LV_SYMBOL_RIGHT);
    lv_obj_align(dd6, LV_ALIGN_BOTTOM_LEFT, 20, -20);
    lv_dropdown_open(dd6);
    lv_obj_set_style_text_align(lv_dropdown_get_list(dd6), LV_TEXT_ALIGN_RIGHT, 0);

    lv_obj_t * dd7 = lv_dropdown_create(lv_screen_active());
    lv_dropdown_set_text_static(dd7, "Left");
    lv_dropdown_set_options(dd7, "1aaa\n2\n3");
    lv_dropdown_set_dir(dd7, LV_DIR_LEFT);
    lv_dropdown_set_symbol(dd7, LV_SYMBOL_LEFT);
    lv_obj_align(dd7, LV_ALIGN_BOTTOM_RIGHT, -20, -20);
    lv_dropdown_open(dd7);

    TEST_ASSERT_EQUAL_SCREENSHOT("widgets/dropdown_2.png");
}

/* See #2893 */
void test_dropdown_should_list_on_top(void)
{
    lv_obj_t * cont1 = lv_obj_create(lv_screen_active());
    lv_obj_set_size(cont1, 200, 100);

    lv_obj_t * dd = lv_dropdown_create(cont1);

    lv_obj_t * cont2 = lv_obj_create(lv_screen_active());
    lv_obj_set_size(cont2, 200, 100);
    lv_obj_set_pos(cont2, 0, 100);

    lv_dropdown_open(dd);
    lv_obj_t * list = lv_dropdown_get_list(dd);
    TEST_ASSERT_EQUAL_PTR(lv_screen_active(), lv_obj_get_parent(list));
    TEST_ASSERT_EQUAL_INT(2, lv_obj_get_index(list));
}

/* See #4191 */
void test_dropdown_get_options_should_check_lengths(void)
{
    lv_obj_t * dd = lv_dropdown_create(lv_screen_active());
    lv_dropdown_set_options(dd, "abc\nab");
    TEST_ASSERT_EQUAL_INT(1, lv_dropdown_get_option_index(dd, "ab"));

    lv_dropdown_set_options(dd, "Option 1\nOption 2\nOption 3\nOption");
    TEST_ASSERT_EQUAL_INT(3, lv_dropdown_get_option_index(dd, "Option"));
    TEST_ASSERT_EQUAL_INT(-1, lv_dropdown_get_option_index(dd, "Option "));
}

void test_dropdown_empty_option_at_end(void)
{
    lv_obj_t * dd = lv_dropdown_create(lv_screen_active());
    lv_dropdown_set_options(dd, "Alpha\n");
    TEST_ASSERT_EQUAL_UINT32(2, lv_dropdown_get_option_count(dd));
    TEST_ASSERT_EQUAL_INT32(1, lv_dropdown_get_option_index(dd, ""));
    lv_obj_delete(dd);
}

void test_dropdown_empty_option_only(void)
{
    lv_obj_t * dd = lv_dropdown_create(lv_screen_active());
    lv_dropdown_set_options(dd, "");
    TEST_ASSERT_EQUAL_UINT32(1, lv_dropdown_get_option_count(dd));
    TEST_ASSERT_EQUAL_INT32(0, lv_dropdown_get_option_index(dd, ""));
    lv_obj_delete(dd);
}

void test_dropdown_empty_option_at_start(void)
{
    lv_obj_t * dd = lv_dropdown_create(lv_screen_active());
    lv_dropdown_set_options(dd, "\nAlpha");
    TEST_ASSERT_EQUAL_INT32(0, lv_dropdown_get_option_index(dd, ""));
    TEST_ASSERT_EQUAL_INT32(1, lv_dropdown_get_option_index(dd, "Alpha"));
    lv_obj_delete(dd);
}

void test_dropdown_empty_option_after_clear(void)
{
    lv_obj_t * dd = lv_dropdown_create(lv_screen_active());
    lv_dropdown_clear_options(dd);
    TEST_ASSERT_EQUAL_UINT32(0, lv_dropdown_get_option_count(dd));
    TEST_ASSERT_EQUAL_INT32(-1, lv_dropdown_get_option_index(dd, ""));
    lv_obj_delete(dd);
}

void test_dropdown_text_align(void)
{
    lv_obj_set_flex_flow(lv_screen_active(), LV_FLEX_FLOW_COLUMN_WRAP);
    lv_obj_t * dd;
    dd = lv_dropdown_create(lv_screen_active());
    lv_obj_set_style_text_align(dd, LV_TEXT_ALIGN_LEFT, LV_PART_MAIN);
    dd = lv_dropdown_create(lv_screen_active());
    lv_obj_set_style_text_align(dd, LV_TEXT_ALIGN_RIGHT, LV_PART_MAIN);
    dd = lv_dropdown_create(lv_screen_active());
    lv_obj_set_style_text_align(dd, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN);

    dd = lv_dropdown_create(lv_screen_active());
    lv_obj_set_style_text_align(dd, LV_TEXT_ALIGN_LEFT, LV_PART_MAIN);
    lv_obj_set_style_base_dir(dd, LV_BASE_DIR_RTL, 0);
    dd = lv_dropdown_create(lv_screen_active());
    lv_obj_set_style_text_align(dd, LV_TEXT_ALIGN_RIGHT, LV_PART_MAIN);
    lv_obj_set_style_base_dir(dd, LV_BASE_DIR_RTL, 0);
    dd = lv_dropdown_create(lv_screen_active());
    lv_obj_set_style_text_align(dd, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN);
    lv_obj_set_style_base_dir(dd, LV_BASE_DIR_RTL, 0);

    dd = lv_dropdown_create(lv_screen_active());
    lv_obj_set_style_text_align(dd, LV_TEXT_ALIGN_LEFT, LV_PART_MAIN);
    lv_dropdown_set_symbol(dd, NULL);
    dd = lv_dropdown_create(lv_screen_active());
    lv_obj_set_style_text_align(dd, LV_TEXT_ALIGN_RIGHT, LV_PART_MAIN);
    lv_dropdown_set_symbol(dd, NULL);
    dd = lv_dropdown_create(lv_screen_active());
    lv_obj_set_style_text_align(dd, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN);
    lv_dropdown_set_symbol(dd, NULL);

    TEST_ASSERT_EQUAL_SCREENSHOT("widgets/dropdown_3.png");
}

void test_dropdown_properties(void)
{
#if LV_USE_OBJ_PROPERTY
    lv_obj_t * obj = lv_dropdown_create(lv_screen_active());
    lv_property_t prop = { };

    prop.id = LV_PROPERTY_DROPDOWN_TEXT;
    prop.ptr = "Hello";
    TEST_ASSERT_TRUE(lv_obj_set_property(obj, &prop) == LV_RESULT_OK);
    TEST_ASSERT_EQUAL_STRING("Hello", lv_dropdown_get_text(obj));
    TEST_ASSERT_EQUAL_STRING("Hello", lv_obj_get_property(obj, LV_PROPERTY_DROPDOWN_TEXT).ptr);

    prop.id = LV_PROPERTY_DROPDOWN_OPTIONS;
    prop.ptr = "Option 1\nOption 2";
    TEST_ASSERT_TRUE(lv_obj_set_property(obj, &prop) == LV_RESULT_OK);
    TEST_ASSERT_EQUAL_STRING("Option 1\nOption 2", lv_dropdown_get_options(obj));
    TEST_ASSERT_EQUAL_STRING("Option 1\nOption 2", lv_obj_get_property(obj, LV_PROPERTY_DROPDOWN_OPTIONS).ptr);

    TEST_ASSERT_EQUAL(2, lv_dropdown_get_option_count(obj));
    TEST_ASSERT_EQUAL(2, lv_obj_get_property(obj, LV_PROPERTY_DROPDOWN_OPTION_COUNT).num);

    prop.id = LV_PROPERTY_DROPDOWN_SELECTED;
    prop.num = 1;
    TEST_ASSERT_TRUE(lv_obj_set_property(obj, &prop) == LV_RESULT_OK);
    TEST_ASSERT_EQUAL_INT(1, lv_dropdown_get_selected(obj));
    TEST_ASSERT_EQUAL_INT(1, lv_obj_get_property(obj, LV_PROPERTY_DROPDOWN_SELECTED).num);

    prop.id = LV_PROPERTY_DROPDOWN_DIR;
    prop.num = LV_DIR_LEFT;
    TEST_ASSERT_TRUE(lv_obj_set_property(obj, &prop) == LV_RESULT_OK);
    TEST_ASSERT_EQUAL_INT(LV_DIR_LEFT, lv_dropdown_get_dir(obj));
    TEST_ASSERT_EQUAL_INT(LV_DIR_LEFT, lv_obj_get_property(obj, LV_PROPERTY_DROPDOWN_DIR).num);

    prop.id = LV_PROPERTY_DROPDOWN_SYMBOL;
    prop.ptr = LV_SYMBOL_DOWN;
    TEST_ASSERT_TRUE(lv_obj_set_property(obj, &prop) == LV_RESULT_OK);
    TEST_ASSERT_EQUAL_STRING(LV_SYMBOL_DOWN, lv_dropdown_get_symbol(obj));
    TEST_ASSERT_EQUAL_STRING(LV_SYMBOL_DOWN, lv_obj_get_property(obj, LV_PROPERTY_DROPDOWN_SYMBOL).ptr);

    prop.id = LV_PROPERTY_DROPDOWN_SELECTED_HIGHLIGHT;
    prop.num = true;
    TEST_ASSERT_TRUE(lv_obj_set_property(obj, &prop) == LV_RESULT_OK);
    TEST_ASSERT_TRUE(lv_dropdown_get_selected_highlight(obj));
    TEST_ASSERT_TRUE(lv_obj_get_property(obj, LV_PROPERTY_DROPDOWN_SELECTED_HIGHLIGHT).num);

    lv_dropdown_open(obj);
    TEST_ASSERT_TRUE(lv_dropdown_is_open(obj));
    TEST_ASSERT_TRUE(lv_obj_get_property(obj, LV_PROPERTY_DROPDOWN_IS_OPEN).enable);
    lv_dropdown_close(obj);
    TEST_ASSERT_FALSE(lv_dropdown_is_open(obj));
    TEST_ASSERT_FALSE(lv_obj_get_property(obj, LV_PROPERTY_DROPDOWN_IS_OPEN).enable);
#endif
}

void test_dropdown_content_size()
{
    lv_obj_t * dd = lv_dropdown_create(lv_screen_active());
    lv_dropdown_set_options(dd, "Short\nA bit longer option\nThe longest option in the list");
    lv_obj_set_width(dd, LV_SIZE_CONTENT);
    TEST_ASSERT_EQUAL_SCREENSHOT("widgets/dropdown_content_size_1.png");

    lv_dropdown_open(dd);
    TEST_ASSERT_EQUAL_SCREENSHOT("widgets/dropdown_content_size_1_open.png");

    lv_dropdown_set_selected(dd, 1);
    lv_obj_refresh_self_size(lv_screen_active());
    lv_obj_invalidate(lv_screen_active());
    TEST_ASSERT_EQUAL_SCREENSHOT("widgets/dropdown_content_size_2.png");

    lv_dropdown_set_selected(dd, 2);
    TEST_ASSERT_EQUAL_SCREENSHOT("widgets/dropdown_content_size_3.png");
}
/* The open list has to touch the button, no matter the base direction of the screen
 * or whether it opens downwards or upwards.
 * See https://github.com/lvgl/lvgl/issues/10254 */
static void dropdown_list_position_test(lv_base_dir_t base_dir, int32_t x, int32_t y)
{
    lv_obj_t * screen = lv_screen_active();
    lv_obj_set_style_base_dir(screen, base_dir, LV_PART_MAIN);

    lv_obj_t * dd = lv_dropdown_create(screen);
    lv_dropdown_set_options(dd, "Option 1\nA considerably longer option");
    lv_obj_set_ignore_layout(dd, true);
    lv_obj_set_width(dd, 100);
    lv_obj_set_pos(dd, x, y);

    lv_dropdown_open(dd);
    lv_obj_update_layout(screen);

    lv_area_t dd_coords;
    lv_area_t list_coords;
    lv_obj_get_coords(dd, &dd_coords);
    lv_obj_get_coords(lv_dropdown_get_list(dd), &list_coords);

    /*The list is wider than the button, so the two aligned edges are the only matching ones*/
    TEST_ASSERT_GREATER_THAN_INT32(lv_area_get_width(&dd_coords), lv_area_get_width(&list_coords));

    if(base_dir == LV_BASE_DIR_RTL) {
        TEST_ASSERT_EQUAL_INT32(dd_coords.x2, list_coords.x2);
    }
    else {
        TEST_ASSERT_EQUAL_INT32(dd_coords.x1, list_coords.x1);
    }

    /*The list has to touch the button, no matter if it's opened downwards or upwards*/
    if(list_coords.y1 > dd_coords.y1) {
        TEST_ASSERT_EQUAL_INT32(dd_coords.y2 + 1, list_coords.y1);
    }
    else {
        TEST_ASSERT_EQUAL_INT32(dd_coords.y1 - 1, list_coords.y2);
    }
}

void test_dropdown_list_position_ltr(void)
{
    dropdown_list_position_test(LV_BASE_DIR_LTR, 300, 10);
    dropdown_list_position_test(LV_BASE_DIR_LTR, 300, 400);
    TEST_ASSERT_EQUAL_SCREENSHOT("widgets/dropdown_list_position_ltr.png")
}

void test_dropdown_list_position_rtl(void)
{
    dropdown_list_position_test(LV_BASE_DIR_RTL, 300, 10);
    dropdown_list_position_test(LV_BASE_DIR_RTL, 300, 400);
    TEST_ASSERT_EQUAL_SCREENSHOT("widgets/dropdown_list_position_rtl.png")
    lv_obj_set_style_base_dir(lv_screen_active(), LV_BASE_DIR_LTR, LV_PART_MAIN);
}

void test_dropdown_text_translation_tag(void)
{
    /* Arrays are defined `const` to place them in program space instead of RAM. */
    static const char * const tags[] = {"tiger", NULL};
    static const char * const languages[]    = {"en", "de", "es", NULL};
    static const char * const translations[] = { "The Tiger", "Der Tiger", "El Tigre (make it longer)" };
    lv_translation_add_static(languages, tags, translations);
    lv_translation_set_language("en");

    lv_obj_t * dd = lv_dropdown_create(lv_screen_active());
    lv_obj_set_width(dd, LV_SIZE_CONTENT);
    lv_dropdown_set_text_translation_tag(dd, "tiger");

    TEST_ASSERT_EQUAL_STRING("The Tiger", lv_dropdown_get_text(dd));

    lv_translation_set_language("de");
    TEST_ASSERT_EQUAL_STRING("Der Tiger", lv_dropdown_get_text(dd));

    TEST_ASSERT_EQUAL_SCREENSHOT("widgets/dropdown_text_translation_1.png");

    lv_translation_set_language("es");
    TEST_ASSERT_EQUAL_STRING("El Tigre (make it longer)", lv_dropdown_get_text(dd));

    /*Also check the layout is updated*/
    TEST_ASSERT_EQUAL_SCREENSHOT("widgets/dropdown_text_translation_2.png");

    /* Unknown language returns the tag*/
    lv_translation_set_language("fr");
    TEST_ASSERT_EQUAL_STRING("tiger", lv_dropdown_get_text(dd));
}

void test_dropdown_options_translation_tag(void)
{
    /* Arrays are defined `const` to place them in program space instead of RAM. */
    static const char * const tags[] = {"animals", NULL};
    static const char * const languages[]    = {"en", "de", NULL};
    static const char * const translations[] = { "Dog\nLion", "Hund\nLowe" };
    lv_translation_add_static(languages, tags, translations);
    lv_translation_set_language("en");

    char buf[256];

    lv_obj_t * dd = lv_dropdown_create(lv_screen_active());
    lv_dropdown_set_options_translation_tag(dd, "animals");

    TEST_ASSERT_EQUAL_STRING("Dog\nLion", lv_dropdown_get_options(dd));
    lv_dropdown_get_selected_str(dd, buf, sizeof(buf));
    TEST_ASSERT_EQUAL_STRING("Dog", buf);

    lv_dropdown_set_selected(dd, 1);

    lv_translation_set_language("de");
    TEST_ASSERT_EQUAL_STRING("Hund\nLowe", lv_dropdown_get_options(dd));
    lv_dropdown_get_selected_str(dd, buf, sizeof(buf));
    TEST_ASSERT_EQUAL_STRING("Lowe", buf);

    lv_dropdown_set_selected(dd, 0);
    lv_dropdown_get_selected_str(dd, buf, sizeof(buf));
    TEST_ASSERT_EQUAL_STRING("Hund", buf);

    lv_dropdown_open(dd);
    TEST_ASSERT_EQUAL_SCREENSHOT("widgets/dropdown_options_translation.png");

    /* Unknown language returns the tag*/
    lv_translation_set_language("fr");
    lv_dropdown_get_selected_str(dd, buf, sizeof(buf));
    TEST_ASSERT_EQUAL_STRING("animals", buf);
    TEST_ASSERT_EQUAL_STRING("animals", lv_dropdown_get_options(dd));
}

void test_dropdown_setting_text_disables_translation(void)
{
    /* Arrays are defined `const` to place them in program space instead of RAM. */
    static const char * const tags[] = {"tiger", NULL};
    static const char * const languages[]    = {"en", "de", "es", NULL};
    static const char * const translations[] = { "The Tiger", "Der Tiger", "El Tigre" };
    lv_translation_add_static(languages, tags, translations);
    lv_translation_set_language("de");

    lv_obj_t * dd = lv_dropdown_create(lv_screen_active());
    lv_dropdown_set_text_translation_tag(dd, "tiger");

    TEST_ASSERT_EQUAL_STRING("Der Tiger", lv_dropdown_get_text(dd));

    /* Using set text should unbind the translation tag*/
    lv_dropdown_set_text(dd, "Hello world");
    lv_translation_set_language("en");
    TEST_ASSERT_EQUAL_STRING("Hello world", lv_dropdown_get_text(dd));

    lv_dropdown_set_text_translation_tag(dd, "tiger");
    TEST_ASSERT_EQUAL_STRING("The Tiger", lv_dropdown_get_text(dd));

    /* Using set text static should unbind the translation tag*/
    lv_dropdown_set_text_static(dd, "Hello world");
    lv_translation_set_language("de");
    TEST_ASSERT_EQUAL_STRING("Hello world", lv_dropdown_get_text(dd));
}

void test_dropdown_setting_options_disables_translation(void)
{
    /* Arrays are defined `const` to place them in program space instead of RAM. */
    static const char * const tags[] = {"animals", NULL};
    static const char * const languages[]    = {"en", "de", NULL};
    static const char * const translations[] = { "Dog\nLion", "Hund\nLowe" };
    lv_translation_add_static(languages, tags, translations);
    lv_translation_set_language("de");

    lv_obj_t * dd = lv_dropdown_create(lv_screen_active());
    lv_dropdown_set_options_translation_tag(dd, "animals");

    TEST_ASSERT_EQUAL_STRING("Hund\nLowe", lv_dropdown_get_options(dd));

    /* Using set options should unbind the translation tag*/
    lv_dropdown_set_options(dd, "One\nTwo");
    lv_translation_set_language("en");
    TEST_ASSERT_EQUAL_STRING("One\nTwo", lv_dropdown_get_options(dd));

    lv_dropdown_set_options_translation_tag(dd, "animals");
    TEST_ASSERT_EQUAL_STRING("Dog\nLion", lv_dropdown_get_options(dd));

    /* Using set options static should unbind the translation tag*/
    lv_dropdown_set_options_static(dd, "One\nTwo");
    lv_translation_set_language("de");
    TEST_ASSERT_EQUAL_STRING("One\nTwo", lv_dropdown_get_options(dd));

    /* Adding/clearing options should unbind the translation tag*/
    lv_dropdown_set_options_translation_tag(dd, "animals");
    lv_dropdown_add_option(dd, "Bear", LV_DROPDOWN_POS_LAST);
    lv_translation_set_language("en");
    TEST_ASSERT_EQUAL_STRING("Hund\nLowe\nBear", lv_dropdown_get_options(dd));

    lv_dropdown_set_options_translation_tag(dd, "animals");
    lv_dropdown_clear_options(dd);
    lv_translation_set_language("de");
    TEST_ASSERT_EQUAL_STRING("", lv_dropdown_get_options(dd));
}

void test_dropdown_arabic_text_is_stored_unchanged(void)
{
#if LV_TYPESETTING_HAS_ARABIC
    lv_obj_t * dd = lv_dropdown_create(lv_screen_active());
    /* "سلا": the letters are connected only when the text is drawn */
    lv_dropdown_set_text(dd, "\xD8\xB3\xD9\x84\xD8\xA7");
    TEST_ASSERT_EQUAL_STRING("\xD8\xB3\xD9\x84\xD8\xA7", lv_dropdown_get_text(dd));

    lv_dropdown_set_text(dd, NULL);
    TEST_ASSERT_NULL(lv_dropdown_get_text(dd));
    lv_obj_delete(dd);
#endif
}

void test_dropdown_arabic_get_option_index(void)
{
#if LV_TYPESETTING_HAS_ARABIC
    lv_obj_t * dd = lv_dropdown_create(lv_screen_active());
    /* "بب", then "سلا" */
    lv_dropdown_set_options(dd, "\xD8\xA8\xD8\xA8\n\xD8\xB3\xD9\x84\xD8\xA7");
    TEST_ASSERT_EQUAL_INT32(0, lv_dropdown_get_option_index(dd, "\xD8\xA8\xD8\xA8"));
    TEST_ASSERT_EQUAL_INT32(1, lv_dropdown_get_option_index(dd, "\xD8\xB3\xD9\x84\xD8\xA7"));
    TEST_ASSERT_EQUAL_INT32(-1, lv_dropdown_get_option_index(dd, "\xD8\xA8"));

    lv_dropdown_set_selected(dd, 1);
    char buf[32];
    lv_dropdown_get_selected_str(dd, buf, sizeof(buf));
    TEST_ASSERT_EQUAL_INT32(1, lv_dropdown_get_option_index(dd, buf));

    lv_dropdown_set_options_static(dd, "\xD8\xA8\xD8\xA8\n\xD8\xB3\xD9\x84\xD8\xA7");
    TEST_ASSERT_EQUAL_INT32(1, lv_dropdown_get_option_index(dd, "\xD8\xB3\xD9\x84\xD8\xA7"));
    lv_obj_delete(dd);
#endif
}
#endif
