#if LV_BUILD_TEST
#include "../lvgl.h"
#include "../../lvgl_private.h"

#include "unity/unity.h"
#include <string.h>

static const char * long_text =
    "Lorem ipsum dolor sit amet, consectetur adipiscing elit. Cras malesuada ultrices magna in rutrum.";
static const char * long_text_multiline =
    "Lorem ipsum dolor sit amet,\nconsectetur adipiscing elit.\nCras malesuada ultrices magna in rutrum.\n";
static const char * empty_text = "";

static lv_obj_t * active_screen = NULL;
static lv_obj_t * label;
static lv_obj_t * long_label;
static lv_obj_t * long_label_multiline;
static lv_obj_t * empty_label;

void setUp(void)
{
    active_screen = lv_screen_active();
    label = lv_label_create(active_screen);
    long_label = lv_label_create(active_screen);
    long_label_multiline = lv_label_create(active_screen);
    empty_label = lv_label_create(active_screen);

    lv_label_set_text(long_label, long_text);
    lv_label_set_text(long_label_multiline, long_text_multiline);
    lv_label_set_text(empty_label, empty_text);
}

void tearDown(void)
{
    lv_obj_clean(lv_screen_active());
}

void test_label_creation(void)
{
    TEST_ASSERT_EQUAL_STRING(lv_label_get_text(label), LV_LABEL_DEFAULT_TEXT);
    TEST_ASSERT_EQUAL(lv_label_get_long_mode(label), LV_LABEL_LONG_MODE_WRAP);
}

void test_label_set_text(void)
{
    const char * new_text = "Hello world";

    /* Refresh with the current text. */
    lv_label_set_text(label, NULL);
    TEST_ASSERT_EQUAL_STRING(lv_label_get_text(label), LV_LABEL_DEFAULT_TEXT);

    /* '\0' terminated character string to set new text. */
    lv_label_set_text(label, new_text);
    TEST_ASSERT_EQUAL_STRING(lv_label_get_text(label), new_text);
}

void test_label_get_letter_pos_align_left(void)
{
    lv_obj_set_style_text_align(label, LV_TEXT_ALIGN_LEFT, 0);
    lv_point_t first_letter_point;
    lv_point_t last_letter_point;
    const lv_point_t expected_first_letter_point = {
        .x = 0,
        .y = 0
    };
    const lv_point_t expected_last_letter_point = {
        .x = 29,
        .y = 0
    };

    const uint32_t first_letter_idx = 0;
    const uint32_t last_letter_idx = strlen(lv_label_get_text(long_label_multiline)) - 1; /* char index starts at 0 */

    lv_label_get_letter_pos(label, first_letter_idx, &first_letter_point);

    TEST_ASSERT_EQUAL(expected_first_letter_point.x, first_letter_point.x);
    TEST_ASSERT_EQUAL(expected_first_letter_point.y, first_letter_point.y);

    lv_label_get_letter_pos(label, last_letter_idx, &last_letter_point);

    TEST_ASSERT_EQUAL(expected_last_letter_point.x, last_letter_point.x);
    TEST_ASSERT_EQUAL(expected_last_letter_point.y, last_letter_point.y);
}

void test_label_get_letter_pos_align_left_on_empty_text(void)
{
    lv_obj_set_style_text_align(empty_label, LV_TEXT_ALIGN_LEFT, 0);
    lv_point_t first_letter_point;
    lv_point_t last_letter_point;
    const lv_point_t expected_first_letter_point = {
        .x = 0,
        .y = 0
    };
    const lv_point_t expected_last_letter_point = {
        .x = 0,
        .y = 0
    };

    const uint32_t first_letter_idx = 0;
    const uint32_t last_letter_idx = strlen(lv_label_get_text(empty_label)) - 1;

    lv_label_get_letter_pos(empty_label, first_letter_idx, &first_letter_point);

    TEST_ASSERT_EQUAL(expected_first_letter_point.x, first_letter_point.x);
    TEST_ASSERT_EQUAL(expected_first_letter_point.y, first_letter_point.y);

    lv_label_get_letter_pos(empty_label, last_letter_idx, &last_letter_point);

    TEST_ASSERT_EQUAL(expected_last_letter_point.x, last_letter_point.x);
    TEST_ASSERT_EQUAL(expected_last_letter_point.y, last_letter_point.y);
}

void test_label_long_text_multiline_get_letter_pos_align_left(void)
{
    lv_obj_set_style_text_align(long_label_multiline, LV_TEXT_ALIGN_LEFT, 0);
    lv_point_t first_letter_point;
    lv_point_t last_letter_point;
    lv_point_t last_letter_after_new_line_point;
    const lv_point_t expected_first_letter_point = {
        .x = 0,
        .y = 0
    };
    const lv_point_t expected_last_letter_point = {
        .x = 305,
        .y = 32
    };
    const lv_point_t expected_last_letter_after_new_line_point = {
        .x = 0,
        .y = 48
    };

    const uint32_t first_letter_idx = 0;
    const uint32_t last_letter_idx = strlen(lv_label_get_text(long_label_multiline)) - 1; /* char index starts at 0 */
    const uint32_t last_letter_after_new_line = strlen(lv_label_get_text(long_label_multiline));

    lv_label_get_letter_pos(long_label_multiline, first_letter_idx, &first_letter_point);

    TEST_ASSERT_EQUAL(expected_first_letter_point.x, first_letter_point.x);
    TEST_ASSERT_EQUAL(expected_first_letter_point.y, first_letter_point.y);

    lv_label_get_letter_pos(long_label_multiline, last_letter_idx, &last_letter_point);

    TEST_ASSERT_EQUAL(expected_last_letter_point.x, last_letter_point.x);
    TEST_ASSERT_EQUAL(expected_last_letter_point.y, last_letter_point.y);

    lv_label_get_letter_pos(long_label_multiline, last_letter_after_new_line, &last_letter_after_new_line_point);

    TEST_ASSERT_EQUAL(expected_last_letter_after_new_line_point.x, last_letter_after_new_line_point.x);
    TEST_ASSERT_EQUAL(expected_last_letter_after_new_line_point.y, last_letter_after_new_line_point.y);
}

void test_label_long_text_get_letter_pos_align_left(void)
{
    lv_label_set_long_mode(long_label, LV_LABEL_LONG_MODE_WRAP);
    lv_obj_set_width(long_label, 150);
    lv_obj_set_height(long_label, 500);
    lv_obj_set_style_text_align(long_label, LV_TEXT_ALIGN_LEFT, 0);

    lv_point_t first_letter_point;
    lv_point_t last_letter_point;
    const lv_point_t expected_first_letter_point = {
        .x = 0,
        .y = 0
    };
    const lv_point_t expected_last_letter_point = {
        .x = 0,
        .y = 1328
    };

    const uint32_t first_letter_idx = 0;
    const uint32_t last_letter_idx = strlen(lv_label_get_text(long_label)) - 1; /* char index starts at 0 */

    lv_label_get_letter_pos(long_label, first_letter_idx, &first_letter_point);

    TEST_ASSERT_EQUAL(expected_first_letter_point.x, first_letter_point.x);
    TEST_ASSERT_EQUAL(expected_first_letter_point.y, first_letter_point.y);

    lv_label_get_letter_pos(long_label, last_letter_idx, &last_letter_point);

    TEST_ASSERT_EQUAL(expected_last_letter_point.x, last_letter_point.x);
    TEST_ASSERT_EQUAL(expected_last_letter_point.y, last_letter_point.y);
}

void test_label_get_letter_pos_align_right(void)
{
    lv_obj_set_style_text_align(label, LV_TEXT_ALIGN_RIGHT, 0);
    lv_point_t first_letter_point;
    lv_point_t last_letter_point;
    const lv_point_t expected_first_letter_point = {
        .x = -29,
        .y = 0
    };
    const lv_point_t expected_last_letter_point = {
        .x = 0,
        .y = 0
    };

    const uint32_t first_letter_idx = 0;
    const uint32_t last_letter_idx = strlen(lv_label_get_text(long_label_multiline)) - 1; /* char index starts at 0 */

    lv_label_get_letter_pos(label, first_letter_idx, &first_letter_point);

    TEST_ASSERT_EQUAL(expected_first_letter_point.x, first_letter_point.x);
    TEST_ASSERT_EQUAL(expected_first_letter_point.y, first_letter_point.y);

    lv_label_get_letter_pos(label, last_letter_idx, &last_letter_point);

    TEST_ASSERT_EQUAL(expected_last_letter_point.x, last_letter_point.x);
    TEST_ASSERT_EQUAL(expected_last_letter_point.y, last_letter_point.y);
}

void test_label_get_letter_pos_align_right_on_empty_text(void)
{
    lv_obj_set_style_text_align(empty_label, LV_TEXT_ALIGN_RIGHT, 0);
    lv_point_t first_letter_point;
    lv_point_t last_letter_point;
    const lv_point_t expected_first_letter_point = {
        .x = 0,
        .y = 0
    };
    const lv_point_t expected_last_letter_point = {
        .x = 0,
        .y = 0
    };

    const uint32_t first_letter_idx = 0;
    const uint32_t last_letter_idx = strlen(lv_label_get_text(empty_label)) - 1;

    lv_label_get_letter_pos(empty_label, first_letter_idx, &first_letter_point);

    TEST_ASSERT_EQUAL(expected_first_letter_point.x, first_letter_point.x);
    TEST_ASSERT_EQUAL(expected_first_letter_point.y, first_letter_point.y);

    lv_label_get_letter_pos(empty_label, last_letter_idx, &last_letter_point);

    TEST_ASSERT_EQUAL(expected_last_letter_point.x, last_letter_point.x);
    TEST_ASSERT_EQUAL(expected_last_letter_point.y, last_letter_point.y);
}

void test_label_long_text_multiline_get_letter_pos_align_right(void)
{
    lv_obj_set_style_text_align(long_label_multiline, LV_TEXT_ALIGN_RIGHT, 0);
    lv_point_t first_letter_point;
    lv_point_t last_letter_point;
    lv_point_t last_letter_after_new_line_point;
    const lv_point_t expected_first_letter_point = {
        .x = -205,
        .y = 0
    };
    const lv_point_t expected_last_letter_point = {
        .x = 0,
        .y = 32
    };
    const lv_point_t expected_last_letter_after_new_line_point = {
        .x = 0,
        .y = 48
    };

    const uint32_t first_letter_idx = 0;
    const uint32_t last_letter_idx = strlen(lv_label_get_text(long_label_multiline)) - 1; /* char index starts at 0 */
    const uint32_t last_letter_after_new_line = strlen(lv_label_get_text(long_label_multiline));

    lv_label_get_letter_pos(long_label_multiline, first_letter_idx, &first_letter_point);

    TEST_ASSERT_EQUAL(expected_first_letter_point.x, first_letter_point.x);
    TEST_ASSERT_EQUAL(expected_first_letter_point.y, first_letter_point.y);

    lv_label_get_letter_pos(long_label_multiline, last_letter_idx, &last_letter_point);

    TEST_ASSERT_EQUAL(expected_last_letter_point.x, last_letter_point.x);
    TEST_ASSERT_EQUAL(expected_last_letter_point.y, last_letter_point.y);

    lv_label_get_letter_pos(long_label_multiline, last_letter_after_new_line, &last_letter_after_new_line_point);

    TEST_ASSERT_EQUAL(expected_last_letter_after_new_line_point.x, last_letter_after_new_line_point.x);
    TEST_ASSERT_EQUAL(expected_last_letter_after_new_line_point.y, last_letter_after_new_line_point.y);
}

void test_label_long_text_get_letter_pos_align_right(void)
{
    lv_label_set_long_mode(long_label, LV_LABEL_LONG_MODE_WRAP);
    lv_obj_set_width(long_label, 150);
    lv_obj_set_height(long_label, 500);
    lv_obj_set_style_text_align(long_label, LV_TEXT_ALIGN_RIGHT, 0);

    lv_point_t first_letter_point;
    lv_point_t last_letter_point;
    const lv_point_t expected_first_letter_point = {
        .x = -8,
        .y = 0
    };
    const lv_point_t expected_last_letter_point = {
        .x = -3,
        .y = 1328
    };

    const uint32_t first_letter_idx = 0;
    const uint32_t last_letter_idx = strlen(lv_label_get_text(long_label)) - 1; /* char index starts at 0 */

    lv_label_get_letter_pos(long_label, first_letter_idx, &first_letter_point);

    TEST_ASSERT_EQUAL(expected_first_letter_point.x, first_letter_point.x);
    TEST_ASSERT_EQUAL(expected_first_letter_point.y, first_letter_point.y);

    lv_label_get_letter_pos(long_label, last_letter_idx, &last_letter_point);

    TEST_ASSERT_EQUAL(expected_last_letter_point.x, last_letter_point.x);
    TEST_ASSERT_EQUAL(expected_last_letter_point.y, last_letter_point.y);
}

void test_label_get_letter_pos_align_center(void)
{
    lv_obj_set_style_text_align(label, LV_TEXT_ALIGN_CENTER, 0);
    lv_point_t first_letter_point;
    lv_point_t last_letter_point;
    const lv_point_t expected_first_letter_point = {
        .x = -14,
        .y = 0
    };
    const lv_point_t expected_last_letter_point = {
        .x = 15,
        .y = 0
    };

    const uint32_t first_letter_idx = 0;
    const uint32_t last_letter_idx = strlen(lv_label_get_text(long_label_multiline)) - 1; /* char index starts at 0 */

    lv_label_get_letter_pos(label, first_letter_idx, &first_letter_point);

    TEST_ASSERT_EQUAL(expected_first_letter_point.x, first_letter_point.x);
    TEST_ASSERT_EQUAL(expected_first_letter_point.y, first_letter_point.y);

    lv_label_get_letter_pos(label, last_letter_idx, &last_letter_point);

    TEST_ASSERT_EQUAL(expected_last_letter_point.x, last_letter_point.x);
    TEST_ASSERT_EQUAL(expected_last_letter_point.y, last_letter_point.y);
}

void test_label_get_letter_pos_align_center_on_empty_text(void)
{
    lv_obj_set_style_text_align(empty_label, LV_TEXT_ALIGN_CENTER, 0);
    lv_point_t first_letter_point;
    lv_point_t last_letter_point;
    const lv_point_t expected_first_letter_point = {
        .x = 0,
        .y = 0
    };
    const lv_point_t expected_last_letter_point = {
        .x = 0,
        .y = 0
    };

    const uint32_t first_letter_idx = 0;
    const uint32_t last_letter_idx = strlen(lv_label_get_text(empty_label)) - 1;

    lv_label_get_letter_pos(empty_label, first_letter_idx, &first_letter_point);

    TEST_ASSERT_EQUAL(expected_first_letter_point.x, first_letter_point.x);
    TEST_ASSERT_EQUAL(expected_first_letter_point.y, first_letter_point.y);

    lv_label_get_letter_pos(empty_label, last_letter_idx, &last_letter_point);

    TEST_ASSERT_EQUAL(expected_last_letter_point.x, last_letter_point.x);
    TEST_ASSERT_EQUAL(expected_last_letter_point.y, last_letter_point.y);
}

void test_label_long_text_multiline_get_letter_pos_align_center(void)
{
    lv_obj_set_style_text_align(long_label_multiline, LV_TEXT_ALIGN_CENTER, 0);
    lv_point_t first_letter_point;
    lv_point_t last_letter_point;
    lv_point_t last_letter_after_new_line_point;
    const lv_point_t expected_first_letter_point = {
        .x = -102,
        .y = 0
    };
    const lv_point_t expected_last_letter_point = {
        .x = 153,
        .y = 32
    };
    const lv_point_t expected_last_letter_after_new_line_point = {
        .x = 0,
        .y = 48
    };

    const uint32_t first_letter_idx = 0;
    const uint32_t last_letter_idx = strlen(lv_label_get_text(long_label_multiline)) - 1; /* char index starts at 0 */
    const uint32_t last_letter_after_new_line = strlen(lv_label_get_text(long_label_multiline));

    lv_label_get_letter_pos(long_label_multiline, first_letter_idx, &first_letter_point);

    TEST_ASSERT_EQUAL(expected_first_letter_point.x, first_letter_point.x);
    TEST_ASSERT_EQUAL(expected_first_letter_point.y, first_letter_point.y);

    lv_label_get_letter_pos(long_label_multiline, last_letter_idx, &last_letter_point);

    TEST_ASSERT_EQUAL(expected_last_letter_point.x, last_letter_point.x);
    TEST_ASSERT_EQUAL(expected_last_letter_point.y, last_letter_point.y);

    lv_label_get_letter_pos(long_label_multiline, last_letter_after_new_line, &last_letter_after_new_line_point);

    TEST_ASSERT_EQUAL(expected_last_letter_after_new_line_point.x, last_letter_after_new_line_point.x);
    TEST_ASSERT_EQUAL(expected_last_letter_after_new_line_point.y, last_letter_after_new_line_point.y);
}

void test_label_long_text_get_letter_pos_align_center(void)
{
    lv_label_set_long_mode(long_label, LV_LABEL_LONG_MODE_WRAP);
    lv_obj_set_width(long_label, 150);
    lv_obj_set_height(long_label, 500);
    lv_obj_set_style_text_align(long_label, LV_TEXT_ALIGN_CENTER, 0);

    lv_point_t first_letter_point;
    lv_point_t last_letter_point;
    const lv_point_t expected_first_letter_point = {
        .x = -4,
        .y = 0
    };
    const lv_point_t expected_last_letter_point = {
        .x = -1,
        .y = 1328
    };

    const uint32_t first_letter_idx = 0;
    const uint32_t last_letter_idx = strlen(lv_label_get_text(long_label)) - 1; /* char index starts at 0 */

    lv_label_get_letter_pos(long_label, first_letter_idx, &first_letter_point);

    TEST_ASSERT_EQUAL(expected_first_letter_point.x, first_letter_point.x);
    TEST_ASSERT_EQUAL(expected_first_letter_point.y, first_letter_point.y);

    lv_label_get_letter_pos(long_label, last_letter_idx, &last_letter_point);

    TEST_ASSERT_EQUAL(expected_last_letter_point.x, last_letter_point.x);
    TEST_ASSERT_EQUAL(expected_last_letter_point.y, last_letter_point.y);
}

void test_label_is_char_under_pos_align_left(void)
{
    lv_obj_set_style_text_align(label, LV_TEXT_ALIGN_LEFT, 0);
    bool expected_result = true;
    bool result = false;
    lv_point_t last_letter_point;

    /* Getting the last letter point */
    const uint32_t last_letter_idx = strlen(lv_label_get_text(label)) - 1;
    lv_label_get_letter_pos(label, last_letter_idx, &last_letter_point);

    /* We should get true, since we know the last letter is in this coordinate */
    result = lv_label_is_char_under_pos(label, &last_letter_point);
    TEST_ASSERT_EQUAL(expected_result, result);

    /* If we test a move away from the last letter then we should get false */
    expected_result = false;
    last_letter_point.x += 50;

    result = lv_label_is_char_under_pos(label, &last_letter_point);
    TEST_ASSERT_EQUAL(expected_result, result);
}

void test_label_is_char_under_pos_align_right(void)
{
    lv_obj_set_style_text_align(label, LV_TEXT_ALIGN_RIGHT, 0);
    bool expected_result = true;
    bool result = false;
    lv_point_t last_letter_point;

    /* Getting the last letter point */
    const uint32_t last_letter_idx = strlen(lv_label_get_text(label)) - 1;
    lv_label_get_letter_pos(label, last_letter_idx, &last_letter_point);

    /* We should get true, since we know the last letter is in this coordinate */
    result = lv_label_is_char_under_pos(label, &last_letter_point);
    TEST_ASSERT_EQUAL(expected_result, result);

    /* If we test a move away from the last letter then we should get false */
    expected_result = false;
    last_letter_point.x -= 50;

    result = lv_label_is_char_under_pos(label, &last_letter_point);
    TEST_ASSERT_EQUAL(expected_result, result);
}

void test_label_is_char_under_pos_align_center(void)
{
    lv_obj_set_style_text_align(label, LV_TEXT_ALIGN_CENTER, 0);
    bool expected_result = true;
    bool result = false;
    lv_point_t last_letter_point;

    /* Getting the last letter point */
    const uint32_t last_letter_idx = strlen(lv_label_get_text(label)) - 1;
    lv_label_get_letter_pos(label, last_letter_idx, &last_letter_point);

    /* We should get true, since we know the last letter is in this coordinate */
    result = lv_label_is_char_under_pos(label, &last_letter_point);
    TEST_ASSERT_EQUAL(expected_result, result);

    /* If we test a move away from the last letter then we should get false */
    expected_result = false;
    last_letter_point.x -= 50;

    result = lv_label_is_char_under_pos(label, &last_letter_point);
    TEST_ASSERT_EQUAL(expected_result, result);
}

void test_label_cut_text(void)
{
    const char * expected_text = "Te";
    /* label has the default text which is "Text", let's remove "xt" from it */
    lv_label_cut_text(label, 2, 2);

    TEST_ASSERT_EQUAL_STRING(expected_text, lv_label_get_text(label));
}

void test_label_get_letter_on_left(void)
{
    lv_obj_set_style_text_align(label, LV_TEXT_ALIGN_LEFT, 0);
    lv_point_t last_letter_point;

    const uint32_t last_letter_idx = strlen(lv_label_get_text(label)) - 1;
    lv_label_get_letter_pos(label, last_letter_idx, &last_letter_point);

    uint32_t letter_idx_result = lv_label_get_letter_on(label, &last_letter_point, true);

    TEST_ASSERT_EQUAL(last_letter_idx, letter_idx_result);
}

void test_label_get_letter_on_center(void)
{
    lv_obj_set_style_text_align(label, LV_TEXT_ALIGN_CENTER, 0);
    lv_point_t last_letter_point;

    const uint32_t last_letter_idx = strlen(lv_label_get_text(label)) - 1;
    lv_label_get_letter_pos(label, last_letter_idx, &last_letter_point);

    uint32_t letter_idx_result = lv_label_get_letter_on(label, &last_letter_point, true);

    TEST_ASSERT_EQUAL(last_letter_idx, letter_idx_result);
}

void test_label_get_letter_on_right(void)
{
    lv_obj_set_style_text_align(label, LV_TEXT_ALIGN_RIGHT, 0);
    lv_point_t last_letter_point;

    const uint32_t last_letter_idx = strlen(lv_label_get_text(label)) - 1;
    lv_label_get_letter_pos(label, last_letter_idx, &last_letter_point);

    uint32_t letter_idx_result = lv_label_get_letter_on(label, &last_letter_point, true);

    TEST_ASSERT_EQUAL(last_letter_idx, letter_idx_result);
}

void test_label_get_letter_on_recolor(void)
{
    lv_label_set_text(label, "#ff0000 Hello#");
    lv_label_set_recolor(label, true);
    lv_obj_set_style_text_align(label, LV_TEXT_ALIGN_LEFT, 0);
    lv_obj_update_layout(label);

    /*The second glyph is 'e', index 9; the command characters must be skipped*/
    lv_point_t pos;
    pos.x = lv_font_get_glyph_width(lv_obj_get_style_text_font(label, LV_PART_MAIN), 'H', 'e') + 1;
    pos.y = 1;

    TEST_ASSERT_EQUAL_UINT32(9, lv_label_get_letter_on(label, &pos, false));
    TEST_ASSERT_TRUE(lv_label_is_char_under_pos(label, &pos));
}

void test_label_get_letter_on_recolor_last_line_ends_with_cmd(void)
{
    /*The last line starts and ends with a recolor command.
     *Clicking to the right of the text used to loop forever on the terminating '\0'.*/
    lv_label_set_text(label, "A\n#ff0000 C#");
    lv_label_set_recolor(label, true);
    lv_obj_set_width(label, 200);
    lv_obj_set_style_text_align(label, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_update_layout(label);

    const int32_t line_h = lv_font_get_line_height(lv_obj_get_style_text_font(label, LV_PART_MAIN));
    lv_point_t pos;
    pos.x = 190;
    pos.y = line_h + line_h / 2;

    const uint32_t letter_idx = lv_label_get_letter_on(label, &pos, false);
    TEST_ASSERT_LESS_OR_EQUAL_UINT32(lv_text_get_encoded_length(lv_label_get_text(label)), letter_idx);

    lv_label_is_char_under_pos(label, &pos);
}

static void get_letter_on_last_line_ends_in_color_param(const char * text)
{
    /*The last line ends inside the color parameter, so the recolor state machine is
     *still in the PAR state on the terminating '\0'. That used to loop forever.*/
    lv_label_set_text(label, text);
    lv_label_set_recolor(label, true);
    lv_obj_set_width(label, 200);
    lv_obj_set_style_text_align(label, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_update_layout(label);

    const int32_t line_h = lv_font_get_line_height(lv_obj_get_style_text_font(label, LV_PART_MAIN));
    lv_point_t pos;
    pos.x = 190;
    pos.y = line_h + line_h / 2;

    const uint32_t letter_idx = lv_label_get_letter_on(label, &pos, false);
    TEST_ASSERT_LESS_OR_EQUAL_UINT32(lv_text_get_encoded_length(lv_label_get_text(label)), letter_idx);

    lv_label_is_char_under_pos(label, &pos);
}

void test_label_get_letter_on_recolor_last_line_ends_in_color_param(void)
{
    get_letter_on_last_line_ends_in_color_param("A\n#ff0000");
    get_letter_on_last_line_ends_in_color_param("A\n##");
}

void test_label_text_selection(void)
{
    const uint32_t selection_start = 0;
    const uint32_t selection_end = strlen(lv_label_get_text(label)) - 1;

    lv_label_set_text_selection_start(label, selection_start);
    lv_label_set_text_selection_end(label, selection_end);

    uint32_t start = lv_label_get_text_selection_start(label);
    uint32_t end = lv_label_get_text_selection_end(label);

    TEST_ASSERT_EQUAL(selection_start, start);
    TEST_ASSERT_EQUAL(selection_end, end);
}

void test_label_rtl_dot_long_mode(void)
{
    const char * message =
        "מעבד, או בשמו המלא יחידת עיבוד מרכזית (באנגלית: CPU - Central Processing Unit).";

    lv_obj_t * screen = lv_obj_create(lv_screen_active());
    lv_obj_remove_style_all(screen);
    lv_obj_set_size(screen, 800, 480);
    lv_obj_center(screen);
    lv_obj_set_style_bg_color(screen, lv_color_white(), 0);
    lv_obj_set_style_bg_opa(screen, LV_OPA_100, 0);
    lv_obj_set_style_pad_all(screen, 0, 0);

    lv_obj_t * test_label = lv_label_create(screen);
    lv_obj_set_style_text_font(test_label, &lv_font_dejavu_16_persian_hebrew, 0);
    lv_label_set_long_mode(test_label, LV_LABEL_LONG_MODE_DOTS);
    lv_obj_set_style_base_dir(test_label, LV_BASE_DIR_RTL, 0);
    lv_obj_set_size(test_label, 300, lv_font_dejavu_16_persian_hebrew.line_height);
    lv_label_set_text(test_label, message);
    lv_obj_center(test_label);

    TEST_ASSERT_EQUAL_SCREENSHOT("widgets/label_rtl_dot_long_mode.png");
}

void test_label_max_width(void)
{
    lv_obj_clean(lv_screen_active());

    lv_obj_t * test_label1 = lv_label_create(lv_screen_active());
    lv_label_set_text(test_label1, long_text);
    lv_obj_set_width(test_label1, 600);
    lv_obj_set_style_max_width(test_label1, 200, LV_PART_MAIN);
    lv_obj_set_style_bg_color(test_label1, lv_palette_main(LV_PALETTE_GREY), LV_PART_MAIN);
    lv_obj_set_style_bg_opa(test_label1, LV_OPA_100, LV_PART_MAIN);

    lv_obj_t * test_label2 = lv_label_create(lv_screen_active());
    lv_label_set_text(test_label2, long_text);
    lv_obj_set_width(test_label2, 600);
    lv_obj_set_height(test_label2, 50);
    lv_obj_set_x(test_label2, 300);
    lv_obj_set_style_max_width(test_label2, 200, LV_PART_MAIN);
    lv_obj_set_style_bg_color(test_label2, lv_palette_main(LV_PALETTE_GREY), LV_PART_MAIN);
    lv_obj_set_style_bg_opa(test_label2, LV_OPA_100, LV_PART_MAIN);
    lv_label_set_long_mode(test_label2, LV_LABEL_LONG_MODE_DOTS);

    TEST_ASSERT_EQUAL_SCREENSHOT("widgets/label_max_width.png");
}

void test_label_dots(void)
{
    lv_obj_clean(lv_screen_active());

    lv_obj_t * cont = lv_obj_create(lv_screen_active());
    lv_obj_set_size(cont, LV_PCT(100), LV_PCT(100));
    lv_obj_set_flex_flow(cont, LV_FLEX_FLOW_COLUMN);

    lv_obj_t * label1 = lv_label_create(cont);
    lv_obj_t * label2 = lv_label_create(cont);
    lv_obj_t * label3 = lv_label_create(cont);
    lv_obj_t * label4 = lv_label_create(cont);

    lv_obj_set_size(label1, 150, 30);
    lv_obj_set_size(label2, 150, 30);
    lv_obj_set_size(label3, 150, 30);
    lv_obj_set_size(label4, 150, 30);

    const char * temp_text = "Some other text";

    lv_label_set_text(label1, long_text);
    lv_label_set_text(label2, temp_text);

    lv_label_set_text_fmt(label3, "%.*s", (int)strlen(long_text), long_text);
    lv_label_set_text_fmt(label4, "%.*s", (int)strlen(temp_text), temp_text);

    lv_label_set_long_mode(label1, LV_LABEL_LONG_MODE_DOTS);
    lv_label_set_long_mode(label2, LV_LABEL_LONG_MODE_DOTS);
    lv_label_set_long_mode(label3, LV_LABEL_LONG_MODE_DOTS);
    lv_label_set_long_mode(label4, LV_LABEL_LONG_MODE_DOTS);

    /* Setting the text with _fmt when long mode was dots would cause the incorrect text to be displayed */
    lv_label_set_text(label2, long_text);
    lv_label_set_text_fmt(label4, "%.*s", (int)strlen(long_text), long_text);

    TEST_ASSERT_EQUAL_SCREENSHOT("widgets/label_dots.png");
}

void test_label_with_recolor_cmd(void)
{
    lv_obj_clean(lv_screen_active());

    lv_obj_t * label_recolor = lv_label_create(lv_screen_active());
    lv_label_set_text(label_recolor, "Write a #ff0000 red# word");
    lv_label_set_recolor(label_recolor, true);

    TEST_ASSERT_EQUAL_SCREENSHOT("widgets/label_recolor.png");
}

void test_label_recolor_with_text_wrap(void)
{
    lv_obj_clean(lv_screen_active());

    /* Create a label with recolor enabled and text wrapping */
    lv_obj_t * label_recolor_wrap = lv_label_create(lv_screen_active());

    /* Configure the label similar to the bug report */
    lv_obj_set_style_text_font(label_recolor_wrap, &lv_font_montserrat_22, 0);
    lv_obj_set_style_text_color(label_recolor_wrap, lv_color_hex(0x8199f7), 0);
    lv_obj_set_width(label_recolor_wrap, 300); /* Fixed width to force wrapping */
    lv_obj_set_style_text_align(label_recolor_wrap, LV_TEXT_ALIGN_CENTER, 0);
    lv_label_set_long_mode(label_recolor_wrap, LV_LABEL_LONG_MODE_WRAP);
    lv_label_set_recolor(label_recolor_wrap, true);

    /* Test text with recolor commands that should wrap across multiple lines */
    const char * test_text_with_recolor =
        "Before color. #ff0000 This is a very long red colored text that should maintain its red color even when it wraps across multiple lines due to the label width being too narrow to contain the entire text on a single line# After color.";

    lv_label_set_text(label_recolor_wrap, test_text_with_recolor);
    lv_obj_align(label_recolor_wrap, LV_ALIGN_TOP_MID, 0, 20);

    /* Create a reference label without recolor for comparison */
    lv_obj_t * label_no_recolor = lv_label_create(lv_screen_active());
    lv_obj_set_style_text_font(label_no_recolor, &lv_font_montserrat_22, 0);
    lv_obj_set_style_text_color(label_no_recolor, lv_color_hex(0x8199f7), 0);
    lv_obj_set_width(label_no_recolor, 300);
    lv_obj_set_style_text_align(label_no_recolor, LV_TEXT_ALIGN_CENTER, 0);
    lv_label_set_long_mode(label_no_recolor, LV_LABEL_LONG_MODE_WRAP);
    lv_label_set_recolor(label_no_recolor, false); /* Disabled for comparison */

    /* Same text but without recolor commands */
    const char * test_text_without_recolor =
        "Before color. This is a very long red colored text that should maintain its red color even when it wraps across multiple lines due to the label width being too narrow to contain the entire text on a single line After color.";

    lv_label_set_text(label_no_recolor, test_text_without_recolor);
    lv_obj_align(label_no_recolor, LV_ALIGN_BOTTOM_MID, 0, -20);

    /* The bug would manifest as improper recolor handling when text wraps */
    /* This test verifies that recolor commands work correctly with text wrapping */
    /* No assertion needed - the test passes if no crashes occur during rendering */
    TEST_ASSERT_EQUAL_SCREENSHOT("widgets/label_recolor_2.png");
}

static void scroll_next_step(lv_obj_t * label1, lv_obj_t * label2, const char * text1, const char * text2, uint32_t idx)
{
    lv_label_set_text(label1, (idx % 2) == 0 ? text1 : text2);
    lv_label_set_text(label2, (idx % 2) == 0 ? text1 : text2);

    char buf[128];
    lv_snprintf(buf, sizeof(buf), "widgets/label_scroll_%d.png", idx);
    TEST_ASSERT_EQUAL_SCREENSHOT(buf);

    lv_test_wait(783); /*Use an odd delay*/
}

void test_label_scroll_mid_update(void)
{
    lv_obj_clean(lv_screen_active());

    const char * text1 = "This is a long text that we will update while scrolling";
    const char * text2 = "THIS IS A LONG TEXT THAT WE WILL UPDATE WHILE SCROLLING";

    lv_obj_t * label1 = lv_label_create(lv_screen_active());
    lv_label_set_long_mode(label1, LV_LABEL_LONG_MODE_SCROLL);
    lv_label_set_text(label1, text1);
    lv_obj_set_width(label1, 150);
    lv_obj_set_pos(label1, 10, 10);

    lv_obj_t * label2 = lv_label_create(lv_screen_active());
    lv_label_set_long_mode(label2, LV_LABEL_LONG_MODE_SCROLL_CIRCULAR);
    lv_label_set_text(label2, text1);
    lv_obj_set_width(label2, 150);
    lv_obj_set_pos(label2, 10, 80);

    /*Limit the scroll time to 10 seconds, so that the two texts scroll with different speeds*/
    uint32_t scroll_speed = lv_anim_speed_clamped(40, 300, 10000);
    lv_obj_set_style_anim_duration(label1, scroll_speed, LV_PART_MAIN);
    lv_obj_set_style_anim_duration(label2, scroll_speed, LV_PART_MAIN);

    uint32_t i;
    for(i = 0; i < 20; i++) {
        scroll_next_step(label1, label2, text1, text2, i);
    }
}

static uint32_t get_default_scroll_time(lv_label_long_mode_t long_mode, const char * text, int32_t * distance)
{
    lv_obj_t * scroll_label = lv_label_create(lv_screen_active());
    lv_obj_set_width(scroll_label, 100);
    lv_label_set_long_mode(scroll_label, long_mode);
    lv_label_set_text(scroll_label, text);
    lv_test_wait(100);

    lv_anim_t * a = lv_anim_get(scroll_label, NULL);
    TEST_ASSERT_NOT_NULL(a);
    *distance = LV_ABS(a->end_value - a->start_value);
    uint32_t time = a->duration;
    if(long_mode == LV_LABEL_LONG_MODE_SCROLL) TEST_ASSERT_EQUAL_UINT32(time, a->reverse_duration);

    lv_obj_delete(scroll_label);
    return time;
}

void test_label_default_scroll_speed_is_independent_of_length(void)
{
    const char * text_under_limit = "This text is a bit longer than the label";
    const char * text_over_limit = "This text is so long that scrolling through it takes much more than ten seconds, "
                                   "and it still needs to be scrolled slowly enough to be readable for the user";
    const lv_label_long_mode_t modes[] = {LV_LABEL_LONG_MODE_SCROLL, LV_LABEL_LONG_MODE_SCROLL_CIRCULAR};

    for(uint32_t i = 0; i < 2; i++) {
        int32_t distance;
        uint32_t time = get_default_scroll_time(modes[i], text_under_limit, &distance);
        TEST_ASSERT_LESS_THAN_INT32(400, distance);
        TEST_ASSERT_EQUAL_UINT32(distance * 1000 / 40, time);

        time = get_default_scroll_time(modes[i], text_over_limit, &distance);
        TEST_ASSERT_GREATER_THAN_INT32(400, distance);
        TEST_ASSERT_EQUAL_UINT32(distance * 1000 / 40, time);
    }
}

void test_label_vertical_scroll_mid_update(void)
{
    lv_obj_t * scroll_label = lv_label_create(lv_screen_active());
    lv_obj_set_size(scroll_label, 100, 20);
    lv_label_set_long_mode(scroll_label, LV_LABEL_LONG_MODE_SCROLL);
    lv_label_set_text(scroll_label, "1\n2\n3\n4\n5\n6\n7\n8\n9\n10");
    lv_test_wait(3000);

    /*The scrolling should continue from the same position when the text is updated*/
    int32_t act_time = lv_anim_get(scroll_label, NULL)->act_time;
    TEST_ASSERT_GREATER_THAN_INT32(2000, act_time);
    lv_label_set_text(scroll_label, "a\nb\nc\nd\ne\nf\ng\nh\ni\nj");
    lv_test_wait(100);
    TEST_ASSERT_GREATER_THAN_INT32(act_time, lv_anim_get(scroll_label, NULL)->act_time);

    lv_obj_delete(scroll_label);
}

/*
 * For the LONG_MODE_CLIP mode, just re-use the screenshot from the initial
 * screen of the long mode scroll
 */

void test_label_long_mode_clip(void)
{
    lv_obj_clean(lv_screen_active());

    const char * text1 = "This is a long text that we will update while scrolling";

    lv_obj_t * label1 = lv_label_create(lv_screen_active());
    lv_label_set_long_mode(label1, LV_LABEL_LONG_MODE_CLIP);
    lv_label_set_text(label1, text1);
    lv_obj_set_width(label1, 150);
    lv_obj_set_pos(label1, 10, 10);

    lv_obj_t * label2 = lv_label_create(lv_screen_active());
    lv_label_set_long_mode(label2, LV_LABEL_LONG_MODE_CLIP);
    lv_label_set_text(label2, text1);
    lv_obj_set_width(label2, 150);
    lv_obj_set_pos(label2, 10, 80);

    char buf[128];
    lv_snprintf(buf, sizeof(buf), "widgets/label_scroll_0.png");
    TEST_ASSERT_EQUAL_SCREENSHOT(buf);
}

void test_label_max_lines(void)
{
    lv_obj_clean(lv_screen_active());
    lv_obj_t * parent = lv_obj_create(lv_screen_active());
    lv_obj_set_size(parent, LV_PCT(100), LV_PCT(100));
    lv_obj_set_flex_flow(parent, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(parent, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_text_line_space(parent, 10, LV_PART_MAIN);

    const char * texts[] = {
        "Fits in single line",
        "Length such that exactly three lines will be needed for this text",
        "Text\nwith line breaks\nwhere display will need more than three lines",
    };

    for(int i = 0; i < 3; i++) {
        lv_obj_t * test_label = lv_label_create(parent);
        lv_obj_set_width(test_label, 200);
        lv_obj_set_style_bg_color(test_label, lv_palette_main(LV_PALETTE_GREY), LV_PART_MAIN);
        lv_obj_set_style_bg_opa(test_label, LV_OPA_100, LV_PART_MAIN);
        lv_label_set_long_mode(test_label, LV_LABEL_LONG_MODE_DOTS);
        lv_label_set_text(test_label, texts[i]);
        lv_label_set_max_lines(test_label, 3);
    }

    TEST_ASSERT_EQUAL_SCREENSHOT("widgets/label_max_lines.png");
}

void test_label_wrap_mode_clip(void)
{
    lv_obj_clean(lv_screen_active());

    lv_obj_t * label1 = lv_label_create(lv_screen_active());
    lv_label_set_long_mode(label1, LV_LABEL_LONG_MODE_WRAP);
    lv_label_set_text(label1, "This is a long text that should be clipped vertically");
    lv_obj_set_size(label1, 150, 25);
    lv_obj_set_pos(label1, 10, 10);
    lv_obj_set_style_border_width(label1, 1, LV_PART_MAIN);
    lv_obj_set_style_border_color(label1, lv_palette_main(LV_PALETTE_RED), LV_PART_MAIN);

    char buf[128];
    lv_snprintf(buf, sizeof(buf), "widgets/label_wrap_clip.png");
    TEST_ASSERT_EQUAL_SCREENSHOT(buf);
}
void test_label_translation_tag(void)
{
    /* Arrays are defined `const` to place them in program space instead of RAM. */
    static const char * const tags[] = {"tiger", NULL};
    static const char * const languages[]    = {"en", "de", "es", NULL};
    static const char * const translations[] = { "The Tiger", "Der Tiger", "El Tigre" };
    lv_translation_add_static(languages, tags, translations);
    label = lv_label_create(NULL);
    lv_label_set_translation_tag(label, "tiger");

    lv_translation_set_language("en");
    TEST_ASSERT_EQUAL_STRING(lv_label_get_text(label), "The Tiger");

    lv_translation_set_language("de");
    TEST_ASSERT_EQUAL_STRING(lv_label_get_text(label), "Der Tiger");

    lv_translation_set_language("es");
    TEST_ASSERT_EQUAL_STRING(lv_label_get_text(label), "El Tigre");

    /* Unknown language translates to the tag */
    lv_translation_set_language("fr");
    TEST_ASSERT_EQUAL_STRING(lv_label_get_text(label), "tiger");
}

void test_label_setting_text_disables_translation(void)
{
    /* Arrays are defined `const` to place them in program space instead of RAM. */
    static const char * const tags[] = {"tiger", NULL};
    static const char * const languages[]    = {"en", "de", "es", NULL};
    static const char * const translations[] = { "The Tiger", "Der Tiger", "El Tigre" };
    lv_translation_add_static(languages, tags, translations);
    label = lv_label_create(NULL);
    lv_label_set_translation_tag(label, "tiger");

    lv_translation_set_language("en");
    TEST_ASSERT_EQUAL_STRING(lv_label_get_text(label), "The Tiger");

    lv_translation_set_language("de");
    TEST_ASSERT_EQUAL_STRING(lv_label_get_text(label), "Der Tiger");

    /* Using set text should unbind the translation tag*/
    lv_label_set_text(label, "Hello world");
    lv_translation_set_language("de");
    TEST_ASSERT_EQUAL_STRING(lv_label_get_text(label), "Hello world");

    lv_label_set_translation_tag(label, "tiger");
    TEST_ASSERT_EQUAL_STRING(lv_label_get_text(label), "Der Tiger");

    /* Using set text static should unbind the translation tag*/
    lv_label_set_text_static(label, "Hello world");
    lv_translation_set_language("en");
    TEST_ASSERT_EQUAL_STRING(lv_label_get_text(label), "Hello world");
    lv_label_set_translation_tag(label, "tiger");
    TEST_ASSERT_EQUAL_STRING(lv_label_get_text(label), "The Tiger");

    /* Using set text fmt should unbind the translation tag*/
    lv_label_set_text_fmt(label, "Hello world %d", 1);
    lv_translation_set_language("de");
    TEST_ASSERT_EQUAL_STRING(lv_label_get_text(label), "Hello world 1");
    lv_label_set_translation_tag(label, "tiger");
    TEST_ASSERT_EQUAL_STRING(lv_label_get_text(label), "Der Tiger");
}

static void display_invalidate_area_cb(lv_event_t * e)
{
    int * i = lv_event_get_user_data(e);
    *i += 1;
}

void test_label_invalidate_area(void)
{
    int i = 0;
    label = lv_label_create(lv_screen_active());

    /* In FULL render mode lv_inv_area() requests a whole-screen redraw via
     * LV_EVENT_REFR_REQUEST and never emits LV_EVENT_INVALIDATE_AREA, so listen
     * for whichever event signals "something got invalidated" for this display. */
    lv_display_t * disp = lv_display_get_default();
    lv_event_code_t inv_event = (lv_display_get_render_mode(disp) == LV_DISPLAY_RENDER_MODE_FULL)
                                ? LV_EVENT_REFR_REQUEST : LV_EVENT_INVALIDATE_AREA;
    lv_display_add_event_cb(disp, display_invalidate_area_cb, inv_event, &i);

    lv_refr_now(NULL);
    i = 0;
    lv_label_set_text_static(label, "Hello world");
    TEST_ASSERT(i > 0);

    lv_refr_now(NULL);
    i = 0;
    lv_label_set_text(label, "Hello world");
    TEST_ASSERT(i > 0);

    lv_refr_now(NULL);
    i = 0;
    lv_label_set_text_fmt(label, "%s", "Hello world");
    TEST_ASSERT(i > 0);

    lv_refr_now(NULL);
    i = 0;
    lv_label_set_long_mode(label, LV_LABEL_LONG_MODE_SCROLL);
    TEST_ASSERT(i > 0);

#if LV_LABEL_TEXT_SELECTION
    lv_refr_now(NULL);
    i = 0;
    lv_label_set_text_selection_start(label, 1);
    TEST_ASSERT(i > 0);

    lv_refr_now(NULL);
    i = 0;
    lv_label_set_text_selection_end(label, 1);
    TEST_ASSERT(i > 0);
#endif

    lv_refr_now(NULL);
    i = 0;
    lv_label_set_recolor(label, true);
    TEST_ASSERT(i > 0);

    lv_refr_now(NULL);
    i = 0;
    lv_label_ins_text(label, 5, " world");
    TEST_ASSERT(i > 0);

    lv_refr_now(NULL);
    i = 0;
    lv_label_cut_text(label, 5, 5);
    TEST_ASSERT(i > 0);

    lv_refr_now(NULL);
    i = 0;
    lv_obj_set_style_align(label, LV_ALIGN_CENTER, 0);
    TEST_ASSERT(i > 0);

    lv_display_remove_event_cb_with_user_data(lv_display_get_default(), display_invalidate_area_cb, &i);
}

void test_label_no_leading_space_after_line_wrap(void)
{
    /*
     * Test for issue #9629: Leading space after line wrap in labels
     * When text wraps at a space character, the next line should not
     * start with that space.
     */
    lv_obj_clean(lv_screen_active());

    lv_obj_t * test_label = lv_label_create(lv_screen_active());
    lv_label_set_text(test_label, "LongWord not!");
    lv_obj_set_size(test_label, 80, 100);
    lv_obj_set_style_bg_color(test_label, lv_palette_main(LV_PALETTE_GREEN), 0);
    lv_obj_set_style_bg_opa(test_label, LV_OPA_COVER, 0);

    TEST_ASSERT_EQUAL_SCREENSHOT("widgets/label_no_leading_space.png");
}

void test_label_preserve_spaces_after_explicit_newline(void)
{
    /*
     * Spaces after explicit \n should be preserved as intentional indentation,
     * while spaces after automatic word-wrap should still be removed.
     */
    lv_obj_clean(lv_screen_active());

    lv_obj_t * test_label = lv_label_create(lv_screen_active());
    lv_label_set_text(test_label, "Hello\n   World\n\n   Indent");
    lv_obj_set_size(test_label, 200, 120);
    lv_obj_set_style_bg_color(test_label, lv_palette_main(LV_PALETTE_GREEN), 0);
    lv_obj_set_style_bg_opa(test_label, LV_OPA_COVER, 0);

    TEST_ASSERT_EQUAL_SCREENSHOT("widgets/label_preserve_indent_after_newline.png");
}

void test_label_text_trim(void)
{
    lv_obj_t * parent = lv_screen_active();
    lv_obj_clean(parent);
    lv_obj_set_flex_flow(parent, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(parent, 32, 0);
    lv_obj_set_style_pad_all(parent, 32, 0);
    lv_obj_set_style_text_font(parent, &lv_font_montserrat_40, 0);

    lv_obj_t * label1 = lv_label_create(parent);
    lv_label_set_text(label1, "Text Leading Trim None");
    lv_obj_set_style_bg_color(label1, lv_color_hex(0xFFCCCC), 0);
    lv_obj_set_style_bg_opa(label1, LV_OPA_50, 0);

    lv_obj_t * label2 = lv_label_create(parent);
    lv_label_set_text(label2, "Text Leading Trim Capital");
    lv_obj_set_style_bg_color(label2, lv_color_hex(0xFFCCCC), 0);
    lv_obj_set_style_bg_opa(label2, LV_OPA_50, 0);
    lv_obj_set_style_text_leading_trim(label2, LV_TEXT_LEADING_TRIM_CAPITAL,
                                       LV_PART_MAIN);

    lv_obj_t * label3 = lv_label_create(parent);
    lv_label_set_text(label3, "Text Leading Trim Lower");
    lv_obj_set_style_bg_color(label3, lv_color_hex(0xFFCCCC), 0);
    lv_obj_set_style_bg_opa(label3, LV_OPA_50, 0);
    lv_obj_set_style_text_leading_trim(label3, LV_TEXT_LEADING_TRIM_LOWER,
                                       LV_PART_MAIN);

    lv_obj_t * label4 = lv_label_create(parent);
    lv_label_set_text(label4, "Text Leading Trim Capital Baseline");
    lv_obj_set_style_bg_color(label4, lv_color_hex(0xFFCCCC), 0);
    lv_obj_set_style_bg_opa(label4, LV_OPA_50, 0);
    lv_obj_set_style_text_leading_trim(
        label4, LV_TEXT_LEADING_TRIM_CAPITAL_BASELINE, LV_PART_MAIN);

    lv_obj_t * label5 = lv_label_create(parent);
    lv_label_set_text(label5, "Text Leading Trim Lower Baseline");
    lv_obj_set_style_bg_color(label5, lv_color_hex(0xFFCCCC), 0);
    lv_obj_set_style_bg_opa(label5, LV_OPA_50, 0);
    lv_obj_set_style_text_leading_trim(label5, LV_TEXT_LEADING_TRIM_LOWER_BASELINE,
                                       LV_PART_MAIN);

    TEST_ASSERT_EQUAL_SCREENSHOT("widgets/label_text_trim.png");
}

/**
 * Two labels which show the same text, side by side under identical styles.
 * Built on their own container so that styles left on the screen by other
 * tests cannot change the result.
 */
static void create_wrap_pair(const char * text_a, const char * text_b,
                             lv_obj_t ** label_a, lv_obj_t ** label_b)
{
    lv_obj_clean(lv_screen_active());

    lv_obj_t * cont = lv_obj_create(lv_screen_active());
    lv_obj_remove_style_all(cont);
    lv_obj_set_size(cont, 400, 200);
    lv_obj_set_style_text_font(cont, LV_FONT_DEFAULT, LV_PART_MAIN);

    const char * texts[2] = {text_a, text_b};
    lv_obj_t ** out[2] = {label_a, label_b};

    for(uint32_t i = 0; i < 2; i++) {
        lv_obj_t * wrap_label = lv_label_create(cont);
        lv_label_set_long_mode(wrap_label, LV_LABEL_LONG_MODE_WRAP);
        /*Wide enough for "hello world" but not for another word after it*/
        lv_obj_set_style_max_width(wrap_label, 100, LV_PART_MAIN);
        lv_obj_set_width(wrap_label, LV_SIZE_CONTENT);
        lv_label_set_text(wrap_label, texts[i]);
        *out[i] = wrap_label;
    }

    lv_obj_update_layout(cont);
}

/**
 * Issue #10493: a space which ends an automatically wrapped line is never
 * drawn, so it must not be charged to the line. Otherwise the same visible
 * text lays out differently depending on whether the break was automatic or
 * written as a '\n'.
 */
void test_label_wrap_at_space_measures_like_explicit_newline(void)
{
    lv_obj_t * wrapped;
    lv_obj_t * hard_break;
    create_wrap_pair("hello world hello world", "hello world\nhello world", &wrapped, &hard_break);

    /*Both show the same two lines, so both must measure the same*/
    TEST_ASSERT_EQUAL(lv_obj_get_width(hard_break), lv_obj_get_width(wrapped));
    TEST_ASSERT_EQUAL(lv_obj_get_height(hard_break), lv_obj_get_height(wrapped));
}

/**
 * Issue #10493: trailing spaces must not widen a line either. With enough of
 * them the centring offset used to go negative and the text was drawn outside
 * the label, which WRAP mode does not clip horizontally.
 */
void test_label_trailing_spaces_do_not_widen_the_label(void)
{
    lv_obj_t * plain;
    lv_obj_t * padded;
    create_wrap_pair("hello world", "hello world              ", &plain, &padded);

    TEST_ASSERT_EQUAL(lv_obj_get_width(plain), lv_obj_get_width(padded));
}

/*NULL means "refresh with the current text", it must not drop the text*/
void test_label_set_text_null_keeps_the_text(void)
{
    lv_label_set_text(label, "dynamic");
    lv_label_set_text_static(label, NULL);
    TEST_ASSERT_EQUAL_STRING("dynamic", lv_label_get_text(label));

    lv_label_set_text(label, NULL);
    TEST_ASSERT_EQUAL_STRING("dynamic", lv_label_get_text(label));

    static const char static_text[] = "static";
    lv_label_set_text_static(label, static_text);
    lv_label_set_text_static(label, NULL);
    TEST_ASSERT_EQUAL_PTR(static_text, lv_label_get_text(label));
}

/*A screen has no parent to take a percentage of, the limit is dropped*/
void test_label_pct_max_width_on_a_screen(void)
{
    lv_obj_t * scr_label = lv_label_create(NULL);
    lv_obj_set_style_max_width(scr_label, LV_PCT(50), 0);
    lv_label_set_text(scr_label, "some text");

    TEST_ASSERT_GREATER_THAN(0, lv_obj_get_self_width(scr_label));

    lv_obj_delete(scr_label);
}

#endif
