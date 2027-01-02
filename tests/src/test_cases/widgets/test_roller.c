#if LV_BUILD_TEST
#include "../lvgl.h"
#include "../../lvgl_private.h"

#include "unity/unity.h"
#include <string.h>

#define OPTION_BUFFER_SZ        (20U)
#define OPTION_SMALL_BUFFER_SZ  (3U)

static lv_obj_t * active_screen = NULL;
static lv_obj_t * roller = NULL;
static lv_obj_t * roller_infinite = NULL;
static lv_obj_t * roller_mouse = NULL;
static lv_group_t * g = NULL;
static lv_group_t * encoder_g = NULL;
static lv_group_t * mouse_g = NULL;

static const char * default_roller_options = "One\nTwo\nThree";
static const char * default_infinite_roller_options = "One\nTwo\nThree\nFour\nFive\nSix\nSeven\nEight\nNine\nTen";

void setUp(void)
{
    active_screen = lv_screen_active();
    roller = lv_roller_create(active_screen);
    roller_infinite = lv_roller_create(active_screen);
    roller_mouse = lv_roller_create(active_screen);

    lv_roller_set_options(roller, default_roller_options, LV_ROLLER_MODE_NORMAL);
    lv_roller_set_options(roller_infinite, default_infinite_roller_options, LV_ROLLER_MODE_INFINITE);
    lv_roller_set_options(roller_mouse, default_roller_options, LV_ROLLER_MODE_NORMAL);

    g = lv_group_create();
    lv_indev_set_group(lv_test_indev_get_indev(LV_INDEV_TYPE_KEYPAD), g);

    encoder_g = lv_group_create();
    lv_indev_set_group(lv_test_indev_get_indev(LV_INDEV_TYPE_ENCODER), encoder_g);

    mouse_g = lv_group_create();
    lv_indev_set_group(lv_test_indev_get_indev(LV_INDEV_TYPE_POINTER), mouse_g);

    lv_group_add_obj(g, roller);
    lv_group_add_obj(encoder_g, roller_infinite);
    lv_group_add_obj(mouse_g, roller_mouse);
}

void tearDown(void)
{
    lv_group_remove_obj(roller);
    lv_group_remove_obj(roller_infinite);
    lv_group_remove_obj(roller_mouse);
    lv_obj_clean(active_screen);
}

void test_roller_get_options(void)
{
    TEST_ASSERT_EQUAL_STRING(default_roller_options, lv_roller_get_options(roller));
}

void test_roller_get_option_str(void)
{
    lv_result_t res;
    char option_str[OPTION_BUFFER_SZ] = {0x00};
    char * expected_strs[] = {"One", "Two", "Three"};
    uint16_t expected_str_count = sizeof(expected_strs) / sizeof(expected_strs[0]);

    /* Select the last option, index starts at 0 */
    uint16_t option_count = lv_roller_get_option_count(roller);
    TEST_ASSERT_EQUAL(expected_str_count, option_count);

    for(uint16_t i = 0; i < option_count; ++i) {
        memset(option_str, 0x00, sizeof(option_str));
        res = lv_roller_get_option_str(roller, i, option_str, OPTION_BUFFER_SZ);
        TEST_ASSERT_EQUAL(res, LV_RESULT_OK);
        TEST_ASSERT_EQUAL_STRING(expected_strs[i], option_str);
    }

    memset(option_str, 0x00, sizeof(option_str));
    res = lv_roller_get_option_str(roller, option_count, option_str, OPTION_BUFFER_SZ);
    TEST_ASSERT_EQUAL(res, LV_RESULT_INVALID);

    memset(option_str, 0x00, sizeof(option_str));
    res = lv_roller_get_option_str(roller, -1, option_str, OPTION_BUFFER_SZ);
    TEST_ASSERT_EQUAL(res, LV_RESULT_INVALID);
}

void test_roller_selected_str_without_options(void)
{
    lv_obj_t * obj = lv_roller_create(lv_screen_active());
    lv_roller_set_options(obj, "", LV_ROLLER_MODE_NORMAL);
    /*Reproduce the constructor's state when default options are disabled.*/
    ((lv_roller_t *)obj)->option_cnt = 0;

    char buf[8] = "stale";
    lv_roller_get_selected_str(obj, buf, sizeof(buf));
    TEST_ASSERT_EQUAL_STRING("", buf);

    strcpy(buf, "stale");
    lv_roller_get_selected_str(obj, buf, 0);
    TEST_ASSERT_EQUAL_STRING("", buf);

    char small_buf[2] = {'x', 'y'};
    lv_roller_get_selected_str(obj, small_buf, 1);
    TEST_ASSERT_EQUAL_CHAR('\0', small_buf[0]);
    TEST_ASSERT_EQUAL_CHAR('y', small_buf[1]);

    lv_roller_set_options(obj, "", LV_ROLLER_MODE_NORMAL);
    strcpy(buf, "stale");
    lv_roller_get_selected_str(obj, buf, sizeof(buf));
    TEST_ASSERT_EQUAL_STRING("", buf);
    lv_obj_delete(obj);
}

void test_roller_get_selected_option(void)
{
    char actual_str[OPTION_BUFFER_SZ] = {0x00};
    int16_t expected_index = 2;
    int16_t actual_index = 0;
    char * expected_index_str = "Three";

    /* Select the last option, index starts at 0 */
    uint16_t option_count = lv_roller_get_option_count(roller);
    lv_roller_set_selected(roller, option_count - 1, LV_ANIM_OFF);

    actual_index = lv_roller_get_selected(roller);
    TEST_ASSERT_EQUAL(expected_index, actual_index);

    /* Get the index string */
    lv_roller_get_selected_str(roller, actual_str, OPTION_BUFFER_SZ);

    TEST_ASSERT_EQUAL_STRING(expected_index_str, actual_str);
}

void test_roller_get_selected_option_truncated_buffer(void)
{
    char actual_str[OPTION_SMALL_BUFFER_SZ] = {0x00};
    char * expected_index_str = "Th";

    /* Select the last option, index starts at 0 */
    uint16_t option_count = lv_roller_get_option_count(roller);
    lv_roller_set_selected(roller, option_count - 1, LV_ANIM_OFF);

    /* Get the index string */
    lv_roller_get_selected_str(roller, actual_str, OPTION_SMALL_BUFFER_SZ);

    TEST_ASSERT_EQUAL_STRING(expected_index_str, actual_str);
}

void test_roller_infinite_mode_get_selected_option(void)
{
    char actual_str[OPTION_BUFFER_SZ] = {0x00};
    int16_t expected_index = 9;
    int16_t actual_index = 0;

    /* Select the last option of page 2 */
    uint16_t option_count = lv_roller_get_option_count(roller_infinite);
    option_count = (option_count * 2) - 1;
    lv_roller_set_selected(roller_infinite, option_count, LV_ANIM_OFF);

    actual_index = lv_roller_get_selected(roller_infinite);
    TEST_ASSERT_EQUAL(expected_index, actual_index);

    /* Get the index string */
    lv_roller_get_selected_str(roller_infinite, actual_str, OPTION_BUFFER_SZ);

    TEST_ASSERT_EQUAL_STRING("Ten", actual_str);
    memset(actual_str, 0x00, OPTION_BUFFER_SZ);

    /* Select the second option of page */
    lv_roller_set_selected(roller_infinite, 1, LV_ANIM_OFF);

    actual_index = lv_roller_get_selected(roller_infinite);
    TEST_ASSERT_EQUAL(1, actual_index);

    /* Get the index string */
    lv_roller_get_selected_str(roller_infinite, actual_str, OPTION_BUFFER_SZ);

    TEST_ASSERT_EQUAL_STRING("Two", actual_str);
}

void test_roller_option_range_rejects_internal_pages(void)
{
    lv_obj_t * obj = lv_roller_create(lv_screen_active());
    lv_roller_set_options(obj, "One\nTwo\nThree", LV_ROLLER_MODE_INFINITE);
    char buf[16] = "unchanged";
    TEST_ASSERT_EQUAL_UINT32(3, lv_roller_get_option_count(obj));
    TEST_ASSERT_EQUAL(LV_RESULT_INVALID, lv_roller_get_option_str(obj, 3, buf, sizeof(buf)));
    TEST_ASSERT_EQUAL_STRING("unchanged", buf);
    lv_obj_delete(obj);
}

void test_roller_option_range_accepts_last_infinite_option(void)
{
    lv_obj_t * obj = lv_roller_create(lv_screen_active());
    lv_roller_set_options(obj, "One\nTwo\nThree", LV_ROLLER_MODE_INFINITE);
    char buf[16];
    TEST_ASSERT_EQUAL(LV_RESULT_OK, lv_roller_get_option_str(obj, 2, buf, sizeof(buf)));
    TEST_ASSERT_EQUAL_STRING("Three", buf);
    lv_obj_delete(obj);
}

void test_roller_option_range_preserves_empty_option(void)
{
    lv_obj_t * obj = lv_roller_create(lv_screen_active());
    lv_roller_set_options(obj, "One\n", LV_ROLLER_MODE_NORMAL);
    char buf[16] = "unchanged";
    TEST_ASSERT_EQUAL(LV_RESULT_OK, lv_roller_get_option_str(obj, 1, buf, sizeof(buf)));
    TEST_ASSERT_EQUAL_STRING("", buf);
    TEST_ASSERT_EQUAL(LV_RESULT_INVALID, lv_roller_get_option_str(obj, 2, buf, sizeof(buf)));
    lv_obj_delete(obj);
}

void test_roller_set_selected_option_str(void)
{
    bool selected;
    TEST_ASSERT_EQUAL(0, lv_roller_get_selected(roller));

    /* Test an item that exists in the roller */
    selected = lv_roller_set_selected_str(roller, "Two", LV_ANIM_OFF);
    TEST_ASSERT_TRUE(selected);

    TEST_ASSERT_EQUAL(1, lv_roller_get_selected(roller));

    /* Try to select an item that does not exist in the roller */
    selected = lv_roller_set_selected_str(roller, "No", LV_ANIM_OFF);
    TEST_ASSERT_FALSE(selected);

    /* Make sure that the selection did not change */
    TEST_ASSERT_EQUAL(1, lv_roller_get_selected(roller));
}

void test_roller_string_match_last_option(void)
{
    lv_obj_t * obj = lv_roller_create(lv_screen_active());
    lv_roller_set_options(obj, "One\nTwo\nThree", LV_ROLLER_MODE_NORMAL);
    TEST_ASSERT_TRUE(lv_roller_set_selected_str(obj, "Three", LV_ANIM_OFF));
    TEST_ASSERT_EQUAL_UINT32(2, lv_roller_get_selected(obj));
    lv_obj_delete(obj);
}

void test_roller_string_match_exact_length(void)
{
    lv_obj_t * obj = lv_roller_create(lv_screen_active());
    lv_roller_set_options(obj, "A\nAB\nABC", LV_ROLLER_MODE_NORMAL);
    TEST_ASSERT_TRUE(lv_roller_set_selected_str(obj, "AB", LV_ANIM_OFF));
    TEST_ASSERT_EQUAL_UINT32(1, lv_roller_get_selected(obj));
    TEST_ASSERT_FALSE(lv_roller_set_selected_str(obj, "ABCD", LV_ANIM_OFF));
    TEST_ASSERT_EQUAL_UINT32(1, lv_roller_get_selected(obj));
    lv_obj_delete(obj);
}

void test_roller_string_match_single_option(void)
{
    lv_obj_t * obj = lv_roller_create(lv_screen_active());
    lv_roller_set_options(obj, "Only", LV_ROLLER_MODE_NORMAL);
    TEST_ASSERT_TRUE(lv_roller_set_selected_str(obj, "Only", LV_ANIM_OFF));
    TEST_ASSERT_EQUAL_UINT32(0, lv_roller_get_selected(obj));
    lv_obj_delete(obj);
}

void test_roller_string_match_infinite_options(void)
{
    lv_obj_t * obj = lv_roller_create(lv_screen_active());
    lv_roller_set_options(obj, "A\nAB\nABC", LV_ROLLER_MODE_INFINITE);
    TEST_ASSERT_TRUE(lv_roller_set_selected_str(obj, "AB", LV_ANIM_OFF));
    TEST_ASSERT_EQUAL_UINT32(1, lv_roller_get_selected(obj));
    lv_obj_delete(obj);
}

void test_roller_string_match_empty_options(void)
{
    lv_obj_t * obj = lv_roller_create(lv_screen_active());
#if LV_WIDGETS_HAS_DEFAULT_VALUE
    /* Reproduce the constructor's state when default values are disabled. */
    lv_roller_set_options(obj, "", LV_ROLLER_MODE_NORMAL);
    ((lv_roller_t *)obj)->option_cnt = 0;
#endif
    TEST_ASSERT_EQUAL_UINT32(0, lv_roller_get_option_count(obj));
    TEST_ASSERT_FALSE(lv_roller_set_selected_str(obj, "", LV_ANIM_OFF));
    TEST_ASSERT_EQUAL_UINT32(0, lv_roller_get_selected(obj));

    lv_roller_set_options(obj, "", LV_ROLLER_MODE_NORMAL);
    TEST_ASSERT_EQUAL_UINT32(1, lv_roller_get_option_count(obj));
    TEST_ASSERT_TRUE(lv_roller_set_selected_str(obj, "", LV_ANIM_OFF));
    TEST_ASSERT_EQUAL_UINT32(0, lv_roller_get_selected(obj));
    lv_obj_delete(obj);
}

void test_roller_keypad_events(void)
{
    int16_t expected_index = 1;
    int16_t actual_index = 0;

    /* Select option index 1 with LV_KEY_RIGHT event */
    lv_roller_set_selected(roller, 0, LV_ANIM_OFF);
    lv_test_key_hit(LV_KEY_RIGHT);

    actual_index = lv_roller_get_selected(roller);
    TEST_ASSERT_EQUAL(expected_index, actual_index);

    /* Select next option with LV_KEY_DOWN */
    expected_index = 2;
    lv_test_key_hit(LV_KEY_DOWN);

    actual_index = lv_roller_get_selected(roller);
    TEST_ASSERT_EQUAL(expected_index, actual_index);

    /* Select previous option with LV_KEY_LEFT */
    expected_index = 1;
    lv_test_key_hit(LV_KEY_LEFT);

    actual_index = lv_roller_get_selected(roller);
    TEST_ASSERT_EQUAL(expected_index, actual_index);

    /* Select previous option with LV_KEY_UP */
    expected_index = 0;
    lv_test_key_hit(LV_KEY_UP);

    actual_index = lv_roller_get_selected(roller);
    TEST_ASSERT_EQUAL(expected_index, actual_index);
}

void test_roller_with_overlay_and_bubble_events_enabled(void)
{
    lv_obj_t * overlay = lv_obj_create(roller);
    lv_obj_set_event_bubble(overlay, true);

    lv_obj_send_event(overlay, LV_EVENT_PRESSED, NULL);
}

void test_roller_infinite_mode_first_option_gets_selected_after_last_option(void)
{
    char actual_str[OPTION_BUFFER_SZ] = {0x00};

    lv_group_remove_obj(roller);
    lv_group_add_obj(g, roller_infinite);

    /* Select the last option of page 2 */
    uint16_t option_count = lv_roller_get_option_count(roller_infinite);
    option_count = (option_count * 2) - 1;
    lv_roller_set_selected(roller_infinite, option_count, LV_ANIM_OFF);

    /* Get the index string */
    lv_roller_get_selected_str(roller_infinite, actual_str, OPTION_BUFFER_SZ);

    TEST_ASSERT_EQUAL_STRING("Ten", actual_str);
    memset(actual_str, 0x00, OPTION_BUFFER_SZ);

    lv_test_key_hit(LV_KEY_DOWN);

    /* Get the index string */
    lv_roller_get_selected_str(roller_infinite, actual_str, OPTION_BUFFER_SZ);
    TEST_ASSERT_EQUAL_STRING("One", actual_str);

    lv_group_remove_obj(roller_infinite);
}

void test_roller_rendering_test(void)
{
    static lv_style_t style_sel;
    lv_style_init(&style_sel);
    lv_style_set_text_font(&style_sel, &lv_font_montserrat_24);
    lv_style_set_bg_color(&style_sel, lv_color_hex3(0xf88));
    lv_style_set_border_width(&style_sel, 2);
    lv_style_set_border_color(&style_sel, lv_color_hex3(0xf00));

    lv_obj_add_style(roller, &style_sel, LV_PART_SELECTED);
    lv_obj_set_style_text_align(roller, LV_TEXT_ALIGN_RIGHT, 0);
    lv_roller_set_options(roller, "One\nTwo\nThree\nFour\nFive", LV_ROLLER_MODE_NORMAL);
    lv_roller_set_selected(roller, 1, LV_ANIM_OFF);
    lv_obj_center(roller);

    TEST_ASSERT_EQUAL_SCREENSHOT("widgets/roller_1.png");
}

void test_roller_select_option_with_click(void)
{
    char actual_str[OPTION_BUFFER_SZ] = {0x00};

    lv_test_encoder_click();
    lv_test_encoder_turn(1);

    /* Get the index string */
    lv_roller_get_selected_str(roller_infinite, actual_str, OPTION_BUFFER_SZ);

    TEST_ASSERT_EQUAL_STRING("Two", actual_str);
    memset(actual_str, 0x00, OPTION_BUFFER_SZ);
}

void test_roller_release_handler_pointer_indev(void)
{
    /* Click in the widget */
    lv_test_mouse_click_at(roller_mouse->coords.x1 + 5, roller_mouse->coords.y1 + 5);
    /* Check which is the selected option */
    TEST_ASSERT_EQUAL(0, lv_roller_get_selected(roller_mouse));

    /* Click further down the roller */
    lv_test_mouse_click_at(roller_mouse->coords.x1 + 5, roller_mouse->coords.y1 + 100);
    /* Check which is the selected option */
    TEST_ASSERT_NOT_EQUAL(0, lv_roller_get_selected(roller_mouse));
}

void test_roller_transformed_click(void)
{
    lv_obj_t * rotated = lv_obj_create(active_screen);
    lv_obj_center(rotated);
    lv_obj_set_size(rotated, 200, 200);
    lv_obj_set_style_transform_pivot_x(rotated, 100, 0);
    lv_obj_set_style_transform_pivot_y(rotated, 100, 0);
    lv_obj_set_style_transform_rotation(rotated, 900, 0);

    lv_obj_set_parent(roller_mouse, rotated);

    lv_obj_t * click_dot = lv_obj_create(active_screen);
    lv_obj_set_floating(click_dot, true);
    lv_obj_set_clickable(click_dot, false);
    lv_obj_set_size(click_dot, 10, 10);
    lv_obj_set_style_border_width(click_dot, 0, 0);
    lv_obj_set_style_radius(click_dot, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_color(click_dot, lv_color_hex3(0xf00), 0);
    lv_obj_set_pos(click_dot, 380 - 5, 205 - 5);

    TEST_ASSERT_EQUAL_SCREENSHOT("widgets/roller_4.png");

    lv_test_mouse_click_at(380, 205);
    TEST_ASSERT_EQUAL_UINT32(1, lv_roller_get_selected(roller_mouse));
}

void test_roller_appearance(void)
{
    /* use a number, a symbol, a high letter, a low letter */
    const char * opts =
        "0@Tg\n0@Tg\n0@Tg\n0@Tg\n0@Tg\n0@Tg\n0@Tg\n0@Tg\n0@Tg\n0@Tg\n0@Tg\n0@Tg\n0@Tg\n0@Tg\n0@Tg\n0@Tg\n0@Tg\n0@Tg\n0@Tg\n0@Tg\n0@Tg";

    lv_obj_set_hidden(roller_mouse, true);

    lv_obj_t * rollers[10] = {roller, roller_infinite};
    uint32_t i = 2;

    /* a normal and infinite roller with the same size font for the main and selected parts */
    lv_obj_set_pos(roller, 20, 20);
    lv_roller_set_options(roller, opts, LV_ROLLER_MODE_NORMAL);
    lv_obj_set_pos(roller_infinite, 20, 200);
    lv_roller_set_options(roller_infinite, opts, LV_ROLLER_MODE_INFINITE);

    /* a normal and infinite roller with slightly different size fonts for the main and selected parts */
    lv_obj_t * r = lv_roller_create(active_screen);
    lv_obj_set_pos(r, 130, 20);
    lv_roller_set_options(r, opts, LV_ROLLER_MODE_NORMAL);
    lv_obj_set_style_text_font(r, &lv_font_montserrat_16, LV_PART_MAIN);
    lv_obj_set_style_text_font(r, &lv_font_montserrat_24, LV_PART_SELECTED);
    rollers[i++] = r;
    r = lv_roller_create(active_screen);
    lv_obj_set_pos(r, 130, 200);
    lv_roller_set_options(r, opts, LV_ROLLER_MODE_INFINITE);
    lv_obj_set_style_text_font(r, &lv_font_montserrat_16, LV_PART_MAIN);
    lv_obj_set_style_text_font(r, &lv_font_montserrat_24, LV_PART_SELECTED);
    rollers[i++] = r;

    /* same as previous pair but the fonts are swapped for the main and selected parts */
    r = lv_roller_create(active_screen);
    lv_obj_set_pos(r, 270, 20);
    lv_roller_set_options(r, opts, LV_ROLLER_MODE_NORMAL);
    lv_obj_set_style_text_font(r, &lv_font_montserrat_24, LV_PART_MAIN);
    lv_obj_set_style_text_font(r, &lv_font_montserrat_16, LV_PART_SELECTED);
    rollers[i++] = r;
    r = lv_roller_create(active_screen);
    lv_obj_set_pos(r, 270, 200);
    lv_roller_set_options(r, opts, LV_ROLLER_MODE_INFINITE);
    lv_obj_set_style_text_font(r, &lv_font_montserrat_24, LV_PART_MAIN);
    lv_obj_set_style_text_font(r, &lv_font_montserrat_16, LV_PART_SELECTED);
    rollers[i++] = r;

    /* a normal and infinite roller with extremely different size fonts for the main and selected parts */
    r = lv_roller_create(active_screen);
    lv_obj_set_pos(r, 410, 20);
    lv_roller_set_options(r, opts, LV_ROLLER_MODE_NORMAL);
    lv_obj_set_style_text_font(r, &lv_font_montserrat_8, LV_PART_MAIN);
    lv_obj_set_style_text_font(r, &lv_font_montserrat_36, LV_PART_SELECTED);
    rollers[i++] = r;
    r = lv_roller_create(active_screen);
    lv_obj_set_pos(r, 410, 200);
    lv_roller_set_options(r, opts, LV_ROLLER_MODE_INFINITE);
    lv_obj_set_style_text_font(r, &lv_font_montserrat_8, LV_PART_MAIN);
    lv_obj_set_style_text_font(r, &lv_font_montserrat_36, LV_PART_SELECTED);
    rollers[i++] = r;

    /* same as previous pair but the fonts are swapped for the main and selected parts */
    r = lv_roller_create(active_screen);
    lv_obj_set_pos(r, 580, 20);
    lv_roller_set_options(r, opts, LV_ROLLER_MODE_NORMAL);
    lv_obj_set_style_text_font(r, &lv_font_montserrat_36, LV_PART_MAIN);
    lv_obj_set_style_text_font(r, &lv_font_montserrat_8, LV_PART_SELECTED);
    rollers[i++] = r;
    r = lv_roller_create(active_screen);
    lv_obj_set_pos(r, 580, 200);
    lv_roller_set_options(r, opts, LV_ROLLER_MODE_INFINITE);
    lv_obj_set_style_text_font(r, &lv_font_montserrat_36, LV_PART_MAIN);
    lv_obj_set_style_text_font(r, &lv_font_montserrat_8, LV_PART_SELECTED);
    rollers[i++] = r;

    TEST_ASSERT_EQUAL_SCREENSHOT("widgets/roller_2.png");

    /* test that the selected label stays in sync with the main label for scrolling */
    for(i = 0; i < 10; i++) {
        lv_roller_set_selected(rollers[i], lv_roller_get_option_count(rollers[i]) - 1, LV_ANIM_OFF);
    }

    TEST_ASSERT_EQUAL_SCREENSHOT("widgets/roller_3.png");
}

void test_roller_properties(void)
{
#if LV_USE_OBJ_PROPERTY
    lv_obj_t * obj = lv_roller_create(lv_screen_active());
    lv_property_t prop = { };

    prop.id = LV_PROPERTY_ROLLER_OPTIONS;
    prop.arg1.ptr = "One\nTwo\nThree";
    prop.arg2.num = LV_ROLLER_MODE_NORMAL;
    TEST_ASSERT_TRUE(lv_obj_set_property(obj, &prop) == LV_RESULT_OK);
    TEST_ASSERT_EQUAL_STRING("One\nTwo\nThree", lv_roller_get_options(obj));
    TEST_ASSERT_EQUAL_STRING("One\nTwo\nThree", lv_obj_get_property(obj, LV_PROPERTY_ROLLER_OPTIONS).ptr);

    prop.id = LV_PROPERTY_ROLLER_SELECTED;
    prop.arg1.num = 1;
    prop.arg2.enable = LV_ANIM_ON;
    TEST_ASSERT_TRUE(lv_obj_set_property(obj, &prop) == LV_RESULT_OK);
    TEST_ASSERT_EQUAL_INT(1, lv_roller_get_selected(obj));
    TEST_ASSERT_EQUAL_INT(1, lv_obj_get_property(obj, LV_PROPERTY_ROLLER_SELECTED).num);
#endif
}

static uint32_t roller_click_cnt;

static void roller_click_event_cb(lv_event_t * e)
{
    LV_UNUSED(e);
    roller_click_cnt++;
}

void test_roller_encoder_short_click_keeps_edit_mode(void)
{
    lv_obj_t * roller_obj = lv_roller_create(active_screen);
    lv_roller_set_options(roller_obj, default_roller_options, LV_ROLLER_MODE_NORMAL);
    lv_obj_add_event_cb(roller_obj, roller_click_event_cb, LV_EVENT_CLICKED, NULL);

    lv_group_t * temp_g = lv_group_create();
    lv_indev_set_group(lv_test_indev_get_indev(LV_INDEV_TYPE_ENCODER), temp_g);
    lv_group_add_obj(temp_g, roller_obj);

    /*A short click enters edit mode*/
    lv_test_encoder_click();
    TEST_ASSERT_TRUE(lv_group_get_editing(temp_g));
    TEST_ASSERT_EQUAL_UINT32(0, roller_click_cnt);

    /*While it's edited the encoder scrolls the roller*/
    lv_test_encoder_turn(1);
    TEST_ASSERT_EQUAL_INT(1, lv_roller_get_selected(roller_obj));

    /*A short click during editing must be forwarded to the roller and must not leave edit mode*/
    lv_test_encoder_click();
    TEST_ASSERT_TRUE(lv_group_get_editing(temp_g));
    TEST_ASSERT_EQUAL_INT(1, lv_roller_get_selected(roller_obj));
    TEST_ASSERT_EQUAL_UINT32(1, roller_click_cnt);

    lv_group_delete(temp_g);
}

void test_roller_encoder_long_press_leaves_edit_mode(void)
{
    lv_obj_t * roller_obj = lv_roller_create(active_screen);
    lv_roller_set_options(roller_obj, default_roller_options, LV_ROLLER_MODE_NORMAL);
    lv_obj_t * btn = lv_button_create(active_screen);

    lv_group_t * temp_g = lv_group_create();
    lv_indev_set_group(lv_test_indev_get_indev(LV_INDEV_TYPE_ENCODER), temp_g);
    lv_group_add_obj(temp_g, roller_obj);
    lv_group_add_obj(temp_g, btn);

    lv_test_encoder_click();
    TEST_ASSERT_TRUE(lv_group_get_editing(temp_g));

    lv_test_encoder_turn(1);
    TEST_ASSERT_EQUAL_INT(1, lv_roller_get_selected(roller_obj));

    lv_test_encoder_press();
    lv_test_wait(LV_INDEV_DEF_LONG_PRESS_TIME + 100);
    lv_test_encoder_release();
    lv_test_wait(50);

    /*A long press leaves edit mode and keeps the selected option*/
    TEST_ASSERT_FALSE(lv_group_get_editing(temp_g));
    TEST_ASSERT_EQUAL_INT(1, lv_roller_get_selected(roller_obj));

    /*The accepted option is kept when the focus is moved away and back*/
    lv_test_encoder_turn(1);
    TEST_ASSERT_TRUE(lv_obj_has_state(btn, LV_STATE_FOCUSED));
    lv_test_encoder_turn(-1);
    TEST_ASSERT_TRUE(lv_obj_has_state(roller_obj, LV_STATE_FOCUSED));
    TEST_ASSERT_EQUAL_INT(1, lv_roller_get_selected(roller_obj));

    lv_group_delete(temp_g);
}

void test_roller_single_option_encoder_can_leave_edit_mode(void)
{
    lv_obj_t * roller_one_opt = lv_roller_create(active_screen);
    lv_roller_set_options(roller_one_opt, "Single", LV_ROLLER_MODE_NORMAL);

    lv_group_t * temp_g = lv_group_create();
    lv_indev_set_group(lv_test_indev_get_indev(LV_INDEV_TYPE_ENCODER), temp_g);
    lv_group_add_obj(temp_g, roller_one_opt);

    lv_group_set_editing(temp_g, true);
    TEST_ASSERT_TRUE(lv_group_get_editing(temp_g));

    lv_test_encoder_click();
    TEST_ASSERT_TRUE(lv_group_get_editing(temp_g));

    /*A roller with a single option must still be able to leave edit mode,
     * even if it's the only object in the group.*/
    lv_test_encoder_press();
    lv_test_wait(LV_INDEV_DEF_LONG_PRESS_TIME + 100);
    lv_test_encoder_release();
    lv_test_wait(50);

    TEST_ASSERT_FALSE(lv_group_get_editing(temp_g));

    lv_group_delete(temp_g);
}

#if LV_USE_TRANSLATION
void test_roller_options_translation_tag(void)
{
    /* Arrays are defined `const` to place them in program space instead of RAM. */
    static const char * const tags[] = {"animals", NULL};
    static const char * const languages[]    = {"en", "de", NULL};
    static const char * const translations[] = { "Dog\nLion", "Hund\nLowe" };
    lv_translation_add_static(languages, tags, translations);
    lv_translation_set_language("en");

    lv_obj_t * obj = lv_roller_create(active_screen);
    lv_roller_set_options_translation_tag(obj, "animals", LV_ROLLER_MODE_NORMAL);

    TEST_ASSERT_EQUAL_STRING("Dog\nLion", lv_roller_get_options(obj));
    TEST_ASSERT_EQUAL(2, lv_roller_get_option_count(obj));

    lv_translation_set_language("de");
    TEST_ASSERT_EQUAL_STRING("Hund\nLowe", lv_roller_get_options(obj));

    /* Unknown language translates to the tag */
    lv_translation_set_language("fr");
    TEST_ASSERT_EQUAL_STRING("animals", lv_roller_get_options(obj));
}

void test_roller_setting_options_disables_translation(void)
{
    /* Arrays are defined `const` to place them in program space instead of RAM. */
    static const char * const tags[] = {"animals", NULL};
    static const char * const languages[]    = {"en", "de", NULL};
    static const char * const translations[] = { "Dog\nLion", "Hund\nLowe" };
    lv_translation_add_static(languages, tags, translations);
    lv_translation_set_language("de");

    lv_obj_t * obj = lv_roller_create(active_screen);
    lv_roller_set_options_translation_tag(obj, "animals", LV_ROLLER_MODE_NORMAL);

    TEST_ASSERT_EQUAL_STRING("Hund\nLowe", lv_roller_get_options(obj));

    /* Using set options should unbind the translation tag*/
    lv_roller_set_options(obj, "One\nTwo", LV_ROLLER_MODE_NORMAL);
    lv_translation_set_language("en");
    TEST_ASSERT_EQUAL_STRING("One\nTwo", lv_roller_get_options(obj));

    lv_roller_set_options_translation_tag(obj, "animals", LV_ROLLER_MODE_NORMAL);
    TEST_ASSERT_EQUAL_STRING("Dog\nLion", lv_roller_get_options(obj));
}
#endif /*LV_USE_TRANSLATION*/

/*A content sized roller is as wide as its wider part, so a larger selected font widens it*/
void test_roller_selected_font_change_updates_the_width(void)
{
    lv_obj_update_layout(roller);
    int32_t w_ori = lv_obj_get_width(roller);

    lv_obj_set_style_text_font(roller, &lv_font_montserrat_24, LV_PART_SELECTED);
    lv_obj_update_layout(roller);

    lv_obj_t * ref = lv_roller_create(active_screen);
    lv_roller_set_options(ref, default_roller_options, LV_ROLLER_MODE_NORMAL);
    lv_obj_set_style_text_font(ref, &lv_font_montserrat_24, LV_PART_SELECTED);
    lv_obj_update_layout(ref);

    TEST_ASSERT_GREATER_THAN(w_ori, lv_obj_get_width(ref));
    TEST_ASSERT_EQUAL_INT32(lv_obj_get_width(ref), lv_obj_get_width(roller));
}

/*The selected option has to stay centered when the main font changes after creation*/
void test_roller_main_font_change_keeps_the_selected_option_centered(void)
{
    lv_roller_set_selected(roller, 1, LV_ANIM_OFF);
    lv_obj_update_layout(roller);

    lv_obj_set_style_text_font(roller, &lv_font_montserrat_24, LV_PART_MAIN);
    lv_obj_set_style_text_line_space(roller, 20, LV_PART_MAIN);
    lv_obj_update_layout(roller);

    lv_obj_t * ref = lv_roller_create(active_screen);
    lv_roller_set_options(ref, default_roller_options, LV_ROLLER_MODE_NORMAL);
    lv_obj_set_style_text_font(ref, &lv_font_montserrat_24, LV_PART_MAIN);
    lv_obj_set_style_text_line_space(ref, 20, LV_PART_MAIN);
    lv_roller_set_selected(ref, 1, LV_ANIM_OFF);
    lv_obj_update_layout(ref);

    TEST_ASSERT_EQUAL_INT32(lv_obj_get_height(ref), lv_obj_get_height(roller));
    TEST_ASSERT_EQUAL_INT32(lv_label_get_offset_y(lv_obj_get_child(ref, 0)),
                            lv_label_get_offset_y(lv_obj_get_child(roller, 0)));
}

void test_roller_arabic_set_selected_str(void)
{
#if LV_USE_ARABIC_PERSIAN_CHARS
    lv_obj_t * obj = lv_roller_create(lv_screen_active());
    /* "بب", then "سلا" */
    lv_roller_set_options(obj, "\xD8\xA8\xD8\xA8\n\xD8\xB3\xD9\x84\xD8\xA7", LV_ROLLER_MODE_NORMAL);
    TEST_ASSERT_TRUE(lv_roller_set_selected_str(obj, "\xD8\xB3\xD9\x84\xD8\xA7", LV_ANIM_OFF));
    TEST_ASSERT_EQUAL_UINT32(1, lv_roller_get_selected(obj));
    TEST_ASSERT_FALSE(lv_roller_set_selected_str(obj, "\xD8\xA8", LV_ANIM_OFF));
    TEST_ASSERT_EQUAL_UINT32(1, lv_roller_get_selected(obj));

    char buf[32];
    lv_roller_get_selected_str(obj, buf, sizeof(buf));
    lv_roller_set_selected(obj, 0, LV_ANIM_OFF);
    TEST_ASSERT_TRUE(lv_roller_set_selected_str(obj, buf, LV_ANIM_OFF));
    TEST_ASSERT_EQUAL_UINT32(1, lv_roller_get_selected(obj));

    lv_roller_set_options(obj, "\xD8\xA8\xD8\xA8\n\xD8\xB3\xD9\x84\xD8\xA7", LV_ROLLER_MODE_INFINITE);
    TEST_ASSERT_TRUE(lv_roller_set_selected_str(obj, "\xD8\xB3\xD9\x84\xD8\xA7", LV_ANIM_OFF));
    TEST_ASSERT_EQUAL_UINT32(1, lv_roller_get_selected(obj));
    lv_obj_delete(obj);
#endif
}

#endif
