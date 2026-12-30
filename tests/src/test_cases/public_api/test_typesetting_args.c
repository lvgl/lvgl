#if LV_BUILD_TEST
#include "../lvgl.h"

#include "unity/unity.h"

static const char * text = "Hello world";
static const lv_font_t * font;
static lv_typesetting_attributes_t attributes;

void setUp(void)
{
    font = &lv_font_montserrat_14;
    lv_typesetting_attributes_init(&attributes);
}

void tearDown(void)
{
}

/** An invalid begin leaves a state which has no lines but can be used safely*/
static void check_no_lines(lv_typesetting_shape_state_t * ts)
{
    lv_typesetting_line_t line;
    TEST_ASSERT_FALSE(lv_typesetting_shape_line(ts, &line));
    lv_typesetting_shape_end(ts);
}

void test_typesetting_args_attributes_init(void)
{
    lv_typesetting_attributes_init(NULL);
}

void test_typesetting_args_begin(void)
{
    lv_typesetting_shape_state_t ts;
    lv_typesetting_shape_begin(NULL, text, font, &attributes);
    lv_typesetting_shape_begin(&ts, NULL, font, &attributes);
    check_no_lines(&ts);
    lv_typesetting_shape_begin(&ts, text, NULL, &attributes);
    check_no_lines(&ts);
    lv_typesetting_shape_begin(&ts, text, font, NULL);
    check_no_lines(&ts);
}

void test_typesetting_args_lines(void)
{
    lv_typesetting_shape_state_t ts;
    lv_typesetting_line_t line;
    lv_typesetting_shape_begin(&ts, text, font, &attributes);

    TEST_ASSERT_FALSE(lv_typesetting_shape_line(NULL, &line));
    TEST_ASSERT_FALSE(lv_typesetting_shape_line(&ts, NULL));
    lv_typesetting_shape_go_to(NULL, 0);
    lv_typesetting_shape_go_to(&ts, lv_strlen(text) + 1);

    /*It was not moved by the invalid calls*/
    TEST_ASSERT_TRUE(lv_typesetting_shape_line(&ts, &line));
    TEST_ASSERT_EQUAL(0, line.text_start);
    TEST_ASSERT_EQUAL(lv_strlen(text), line.text_len);

    lv_typesetting_shape_end(NULL);
    lv_typesetting_shape_end(&ts);
}

void test_typesetting_args_get_size(void)
{
    lv_point_t size = {5, 5};
    lv_typesetting_get_size(NULL, text, font, &attributes);
    lv_typesetting_get_size(&size, NULL, font, &attributes);
    TEST_ASSERT_EQUAL(0, size.x);
    TEST_ASSERT_EQUAL(0, size.y);
    size.x = 5;
    lv_typesetting_get_size(&size, text, NULL, &attributes);
    TEST_ASSERT_EQUAL(0, size.x);
    size.x = 5;
    lv_typesetting_get_size(&size, text, font, NULL);
    TEST_ASSERT_EQUAL(0, size.x);
}

void test_typesetting_args_positions(void)
{
    lv_area_t box;
    lv_typesetting_get_character_box(NULL, NULL, text, font, &attributes, 0);
    lv_typesetting_get_character_box(&box, NULL, NULL, font, &attributes, 0);
    lv_typesetting_get_character_box(&box, NULL, text, NULL, &attributes, 0);
    lv_typesetting_get_character_box(&box, NULL, text, font, NULL, 0);

    lv_point_t point = {20, 0};
    TEST_ASSERT_EQUAL(0, lv_typesetting_get_index_at(NULL, font, &attributes, &point, NULL));
    TEST_ASSERT_EQUAL(0, lv_typesetting_get_index_at(text, NULL, &attributes, &point, NULL));
    TEST_ASSERT_EQUAL(0, lv_typesetting_get_index_at(text, font, NULL, &point, NULL));
    TEST_ASSERT_EQUAL(0, lv_typesetting_get_index_at(text, font, &attributes, NULL, NULL));

    TEST_ASSERT_EQUAL(0, lv_typesetting_get_next_cursor_pos(NULL, 3));
    TEST_ASSERT_EQUAL(0, lv_typesetting_get_prev_cursor_pos(NULL, 3));
}

void test_typesetting_args_init_font(void)
{
    TEST_ASSERT_EQUAL(LV_RESULT_INVALID, lv_typesetting_engine_init_font(NULL, NULL));
    lv_typesetting_engine_deinit_font(NULL);
}

void test_typesetting_args_label_cache(void)
{
    lv_label_set_typesetting_cache(NULL, LV_LABEL_TYPESETTING_CACHE_ON);
    TEST_ASSERT_EQUAL(LV_LABEL_TYPESETTING_CACHE_AUTO, lv_label_get_typesetting_cache(NULL));

    lv_obj_t * label = lv_label_create(lv_screen_active());
    lv_label_set_typesetting_cache(label, LV_LABEL_TYPESETTING_CACHE_OFF);
    lv_label_set_typesetting_cache(label, (lv_label_typesetting_cache_t)100);
    TEST_ASSERT_EQUAL(LV_LABEL_TYPESETTING_CACHE_OFF, lv_label_get_typesetting_cache(label));
    lv_obj_delete(label);
}

#endif /*LV_BUILD_TEST*/
