#if LV_BUILD_TEST
#include "../lvgl.h"
#include "../../lvgl_private.h"
#include "../../src/typesetting/lv_typesetting_line_cache.h"

#include "unity/unity.h"

#define LINE_CNT    200

static lv_obj_t * cont;
static lv_obj_t * label;
static char long_text[LINE_CNT * 40];

void setUp(void)
{
    uint32_t len = 0;
    uint32_t i;
    for(i = 0; i < LINE_CNT; i++) {
        len += lv_snprintf(&long_text[len], sizeof(long_text) - len, "%d. some words which wrap%s",
                           (int)i, i % 3 ? " " : "\n");
    }

    cont = lv_obj_create(lv_screen_active());
    lv_obj_set_size(cont, 200, 150);
    label = lv_label_create(cont);
    lv_obj_set_width(label, 120);
    lv_label_set_text(label, long_text);
    lv_obj_update_layout(cont);
}

void tearDown(void)
{
    lv_obj_clean(lv_screen_active());
}

static void check_same_draw_buf(lv_draw_buf_t * expected, lv_draw_buf_t * actual)
{
    TEST_ASSERT_NOT_NULL(expected);
    TEST_ASSERT_NOT_NULL(actual);
    TEST_ASSERT_EQUAL(expected->header.w, actual->header.w);
    TEST_ASSERT_EQUAL(expected->header.h, actual->header.h);

    lv_draw_buf_mapping_t expected_map;
    lv_draw_buf_mapping_t actual_map;
    TEST_ASSERT_EQUAL(LV_RESULT_OK, lv_draw_buf_map(expected, NULL, LV_DRAW_BUF_ACCESS_READ, &expected_map));
    TEST_ASSERT_EQUAL(LV_RESULT_OK, lv_draw_buf_map(actual, NULL, LV_DRAW_BUF_ACCESS_READ, &actual_map));

    /*Compare row by row as the padding at the end of the rows is not initialized*/
    const uint32_t row_size = expected->header.w * 4;
    uint32_t y;
    for(y = 0; y < expected->header.h; y++) {
        TEST_ASSERT_EQUAL_MEMORY(&expected_map.data[y * expected_map.stride], &actual_map.data[y * actual_map.stride],
                                 row_size);
    }

    lv_draw_buf_unmap(&expected_map);
    lv_draw_buf_unmap(&actual_map);
}

/** Check that the label looks the same with and without the cache*/
static void check_same_image(void)
{
    lv_label_set_typesetting_cache(label, LV_LABEL_TYPESETTING_CACHE_OFF);
    lv_draw_buf_t * expected = lv_snapshot_take(cont, LV_COLOR_FORMAT_ARGB8888);

    lv_label_set_typesetting_cache(label, LV_LABEL_TYPESETTING_CACHE_ON);
    lv_draw_buf_t * first = lv_snapshot_take(cont, LV_COLOR_FORMAT_ARGB8888);
    /*By now the cache is surely filled*/
    lv_draw_buf_t * second = lv_snapshot_take(cont, LV_COLOR_FORMAT_ARGB8888);

    check_same_draw_buf(expected, first);
    check_same_draw_buf(expected, second);

    lv_draw_buf_destroy(expected);
    lv_draw_buf_destroy(first);
    lv_draw_buf_destroy(second);
}

static bool has_line_cache(void)
{
    return ((lv_label_t *)label)->line_cache != NULL;
}

static void set_text_with_len(uint32_t len)
{
    char text[LV_LABEL_TYPESETTING_CACHE_MIN_LEN + 1];
    TEST_ASSERT_LESS_THAN(sizeof(text), len);
    lv_memset(text, 'a', len);
    text[len] = '\0';
    lv_label_set_text(label, text);
}

void test_label_typesetting_cache_modes(void)
{
    TEST_ASSERT_EQUAL(LV_LABEL_TYPESETTING_CACHE_AUTO, lv_label_get_typesetting_cache(label));
    TEST_ASSERT_TRUE(has_line_cache());

    lv_label_set_typesetting_cache(label, LV_LABEL_TYPESETTING_CACHE_OFF);
    TEST_ASSERT_EQUAL(LV_LABEL_TYPESETTING_CACHE_OFF, lv_label_get_typesetting_cache(label));
    TEST_ASSERT_FALSE(has_line_cache());
    lv_label_set_text(label, long_text);
    TEST_ASSERT_FALSE(has_line_cache());

    lv_label_set_text(label, "short");
    lv_label_set_typesetting_cache(label, LV_LABEL_TYPESETTING_CACHE_ON);
    TEST_ASSERT_EQUAL(LV_LABEL_TYPESETTING_CACHE_ON, lv_label_get_typesetting_cache(label));
    TEST_ASSERT_TRUE(has_line_cache());

    lv_label_set_typesetting_cache(label, LV_LABEL_TYPESETTING_CACHE_AUTO);
    TEST_ASSERT_FALSE(has_line_cache());
}

void test_label_typesetting_cache_auto_depends_on_the_length(void)
{
    set_text_with_len(LV_LABEL_TYPESETTING_CACHE_MIN_LEN - 1);
    TEST_ASSERT_FALSE(has_line_cache());
    lv_label_ins_text(label, LV_LABEL_POS_LAST, "a");
    TEST_ASSERT_TRUE(has_line_cache());
    lv_label_cut_text(label, 0, 1);
    TEST_ASSERT_FALSE(has_line_cache());

    set_text_with_len(LV_LABEL_TYPESETTING_CACHE_MIN_LEN);
    TEST_ASSERT_TRUE(has_line_cache());
    lv_label_set_text_static(label, "short");
    TEST_ASSERT_FALSE(has_line_cache());
    lv_label_set_text_static(label, long_text);
    TEST_ASSERT_TRUE(has_line_cache());
    lv_label_set_text_fmt(label, "%d", 12);
    TEST_ASSERT_FALSE(has_line_cache());
}

void test_label_typesetting_cache_auto_is_kept_with_dots(void)
{
    /*The dots cut the text, but it's still a long text*/
    lv_label_set_long_mode(label, LV_LABEL_LONG_MODE_DOTS);
    lv_obj_set_size(label, 120, 60);
    lv_refr_now(NULL);
    TEST_ASSERT_LESS_THAN(LV_LABEL_TYPESETTING_CACHE_MIN_LEN, lv_strlen(lv_label_get_text(label)));

    lv_label_set_long_mode(label, LV_LABEL_LONG_MODE_WRAP);
    TEST_ASSERT_TRUE(has_line_cache());
}

void test_label_typesetting_cache_draws_the_same(void)
{
    static const int32_t scroll[] = {0, 7, 500, 3000, LV_COORD_MAX};
    uint32_t i;
    for(i = 0; i < sizeof(scroll) / sizeof(scroll[0]); i++) {
        lv_obj_scroll_to_y(cont, scroll[i], LV_ANIM_OFF);
        lv_obj_set_style_text_align(label, i % 2 ? LV_TEXT_ALIGN_CENTER : LV_TEXT_ALIGN_RIGHT, 0);
        check_same_image();
    }
}

void test_label_typesetting_cache_finds_the_same_letters(void)
{
    static const uint32_t ids[] = {0, 1, 333, 2500, LV_LABEL_POS_LAST};
    static const lv_point_t points[] = {{0, 0}, {50, 5}, {30, 1000}, {500, 2000}, {20, 100000}};
    lv_point_t pos[5];
    uint32_t letter[5];
    uint32_t i;
    lv_label_set_typesetting_cache(label, LV_LABEL_TYPESETTING_CACHE_OFF);
    for(i = 0; i < 5; i++) {
        lv_label_get_character_pos(label, ids[i], &pos[i]);
        lv_point_t p = points[i];
        letter[i] = lv_label_get_character_on(label, &p, true);
    }

    lv_label_set_typesetting_cache(label, LV_LABEL_TYPESETTING_CACHE_ON);
    for(i = 0; i < 5; i++) {
        lv_point_t act;
        lv_label_get_character_pos(label, ids[i], &act);
        TEST_ASSERT_EQUAL(pos[i].x, act.x);
        TEST_ASSERT_EQUAL(pos[i].y, act.y);
        lv_point_t p = points[i];
        TEST_ASSERT_EQUAL(letter[i], lv_label_get_character_on(label, &p, true));
    }
}

void test_label_typesetting_cache_is_updated(void)
{
    /*Drop the automatically created cache to start with an empty one*/
    lv_label_set_typesetting_cache(label, LV_LABEL_TYPESETTING_CACHE_OFF);
    lv_label_set_typesetting_cache(label, LV_LABEL_TYPESETTING_CACHE_ON);
    const lv_typesetting_line_cache_t * cache = ((lv_label_t *)label)->line_cache;
    const int32_t line_height = lv_font_get_line_height(&lv_font_montserrat_14);

    /*It is filled when it's first needed*/
    TEST_ASSERT_EQUAL(0, cache->line_cnt);
    lv_point_t pos;
    lv_label_get_character_pos(label, 100, &pos);
    TEST_ASSERT_GREATER_THAN(LINE_CNT, cache->line_cnt);
    TEST_ASSERT_EQUAL(cache->line_cnt * line_height, lv_obj_get_height(label));

    lv_label_set_text(label, "a\nb");
    lv_obj_update_layout(label);
    TEST_ASSERT_EQUAL(2, cache->line_cnt);
    TEST_ASSERT_EQUAL(2 * line_height, lv_obj_get_height(label));
    check_same_image();

    lv_label_set_text(label, "aaaa bbbb");
    lv_obj_set_width(label, 45);
    lv_obj_update_layout(label);
    TEST_ASSERT_EQUAL(2 * line_height, lv_obj_get_height(label));
    check_same_image();

    lv_obj_set_width(label, 200);
    lv_obj_update_layout(label);
    TEST_ASSERT_EQUAL(line_height, lv_obj_get_height(label));
    check_same_image();

    lv_obj_set_style_text_font(label, &lv_font_montserrat_24, 0);
    lv_obj_update_layout(label);
    TEST_ASSERT_EQUAL(lv_font_get_line_height(&lv_font_montserrat_24), lv_obj_get_height(label));
    check_same_image();
}

void test_label_typesetting_cache_with_dots(void)
{
    lv_label_set_long_mode(label, LV_LABEL_LONG_MODE_DOTS);
    lv_obj_set_size(label, 120, 60);
    check_same_image();
    lv_label_set_text(label, "Short");
    check_same_image();
}

void test_label_typesetting_cache_with_scroll(void)
{
    lv_label_set_text(label, "One long line which has to be scrolled");
    lv_label_set_long_mode(label, LV_LABEL_LONG_MODE_SCROLL_CIRCULAR);
    lv_test_wait(500);
    check_same_image();
}

void test_label_rtl_letter_pos(void)
{
#if LV_TYPESETTING_HAS_BIDI
    /*"אב גד"*/
    lv_obj_set_style_text_font(label, &lv_font_dejavu_16_persian_hebrew, 0);
    lv_obj_set_style_base_dir(label, LV_BASE_DIR_AUTO, 0);
    lv_label_set_text(label, "\xD7\x90\xD7\x91 \xD7\x92\xD7\x93");
    lv_obj_update_layout(label);

    /*The text starts on the right, and each letter is on the left of the previous one*/
    int32_t prev_x = lv_obj_get_width(label) + 1;
    uint32_t i;
    for(i = 0; i < 5; i++) {
        lv_area_t box;
        bool is_rtl;
        lv_label_get_character_box_internal(label, i, &box, &is_rtl);
        TEST_ASSERT_TRUE(is_rtl);
        TEST_ASSERT_LESS_THAN(prev_x, box.x1);
        prev_x = box.x1;

        /*On a right to left letter it is the index after the letter*/
        lv_point_t p = {(box.x1 + box.x2) / 2, 5};
        TEST_ASSERT_EQUAL(i + 1, lv_label_get_character_on(label, &p, true));
        TEST_ASSERT_TRUE(lv_label_is_character_under_pos_internal(label, &p));

        lv_point_t pos;
        lv_label_get_character_pos(label, i, &pos);
        TEST_ASSERT_EQUAL(box.x2 + 1, pos.x);
    }
#endif
}

void test_label_base_dir_is_detected_by_default(void)
{
    TEST_ASSERT_EQUAL(LV_BASE_DIR_AUTO, lv_obj_get_style_base_dir(label, 0));

    lv_obj_set_style_text_font(label, &lv_font_dejavu_16_persian_hebrew, 0);
    lv_obj_set_width(label, 200);
    lv_obj_update_layout(label);
    lv_point_t pos;

    lv_label_set_text(label, "ab");
    lv_label_get_character_pos(label, 0, &pos);
    TEST_ASSERT_EQUAL(0, pos.x);

#if LV_TYPESETTING_HAS_BIDI
    /*"אב"*/
    lv_label_set_text(label, "\xD7\x90\xD7\x91");
    lv_label_get_character_pos(label, 0, &pos);
    TEST_ASSERT_EQUAL(200, pos.x);

    /*The parent can still set it*/
    lv_obj_set_style_base_dir(lv_screen_active(), LV_BASE_DIR_LTR, 0);
    lv_label_get_character_pos(label, 1, &pos);
    TEST_ASSERT_LESS_THAN(100, pos.x);
    lv_obj_remove_local_style_prop(lv_screen_active(), LV_STYLE_BASE_DIR, 0);
#endif
}

void test_label_rtl_recolor_does_not_move_the_letters(void)
{
#if LV_TYPESETTING_HAS_BIDI
    /*The same text without and with recolor commands. "אב גד 12" and "ab אב גד"*/
    static const char * plain[] = {"\xd7\x90\xd7\x91 \xd7\x92\xd7\x93 12", "ab \xd7\x90\xd7\x91 \xd7\x92\xd7\x93"};
    static const char * recolored[] = {
        "#ff0000 \xd7\x90\xd7\x91# #00ff00 \xd7\x92\xd7\x93# 12",
        "ab #ff0000 \xd7\x90\xd7\x91# #00ff00 \xd7\x92\xd7\x93#"
    };

    lv_obj_set_width(label, 200);
    lv_obj_set_style_text_font(label, &lv_font_dejavu_16_persian_hebrew, 0);

    uint32_t i;
    for(i = 0; i < 2; i++) {
        lv_point_t plain_pos[8];
        lv_label_set_recolor(label, false);
        lv_label_set_text_static(label, plain[i]);
        lv_obj_update_layout(label);
        uint32_t c;
        for(c = 0; c < 8; c++) lv_label_get_character_pos(label, c, &plain_pos[c]);

        lv_label_set_recolor(label, true);
        lv_label_set_text_static(label, recolored[i]);
        lv_obj_update_layout(label);

        /*Skip the commands to find the same characters*/
        lv_text_cmd_state_t cmd_state = LV_TEXT_CMD_STATE_WAIT;
        uint32_t byte = 0;
        uint32_t recolored_index = 0;
        c = 0;
        while(recolored[i][byte] != '\0') {
            uint32_t letter = lv_text_encoded_next(recolored[i], &byte);
            if(!lv_text_is_cmd(&cmd_state, letter)) {
                lv_point_t pos;
                lv_label_get_character_pos(label, recolored_index, &pos);
                TEST_ASSERT_EQUAL_INT32_MESSAGE(plain_pos[c].x, pos.x, recolored[i]);
                c++;
            }
            recolored_index++;
        }
        TEST_ASSERT_EQUAL(8, c);
    }
#endif
}

void test_label_rtl_scroll_starts_with_the_first_letter(void)
{
#if LV_TYPESETTING_HAS_BIDI
    const lv_label_long_mode_t modes[] = {LV_LABEL_LONG_MODE_SCROLL, LV_LABEL_LONG_MODE_SCROLL_CIRCULAR};
    const lv_base_dir_t dirs[] = {LV_BASE_DIR_AUTO, LV_BASE_DIR_RTL};

    /*"אאאאאאאאאא בבבבבבבבבב": only the first letters are visible*/
    lv_obj_set_style_text_font(label, &lv_font_dejavu_16_persian_hebrew, 0);
    lv_obj_set_width(label, 60);
    lv_label_set_text(label, "\xD7\x90\xD7\x90\xD7\x90\xD7\x90\xD7\x90\xD7\x90\xD7\x90\xD7\x90\xD7\x90\xD7\x90 "
                      "\xD7\x91\xD7\x91\xD7\x91\xD7\x91\xD7\x91\xD7\x91\xD7\x91\xD7\x91\xD7\x91\xD7\x91");

    uint32_t i;
    for(i = 0; i < 4; i++) {
        lv_obj_set_style_base_dir(label, dirs[i / 2], 0);

        lv_label_set_long_mode(label, LV_LABEL_LONG_MODE_CLIP);
        lv_draw_buf_t * expected = lv_snapshot_take(label, LV_COLOR_FORMAT_ARGB8888);
        lv_label_set_long_mode(label, modes[i % 2]);
        lv_draw_buf_t * scrolled = lv_snapshot_take(label, LV_COLOR_FORMAT_ARGB8888);
        check_same_draw_buf(expected, scrolled);

        lv_draw_buf_destroy(expected);
        lv_draw_buf_destroy(scrolled);
    }
#endif
}

void test_textarea_cursor_skips_whole_units(void)
{
    /*"a", "กำ" + "กิ" (Thai: one unit is a consonant with its vowel), "b"*/
    lv_obj_t * ta = lv_textarea_create(lv_screen_active());
    lv_textarea_set_text(ta, "a\xE0\xB8\x81\xE0\xB8\xB4\xE0\xB8\x81\xE0\xB8\xB4" "b");

    static const uint32_t stops[] = {0, 1, 3, 5, 6};
    uint32_t i;
    lv_textarea_set_cursor_pos(ta, 0);
    for(i = 1; i < 5; i++) {
        lv_textarea_cursor_right(ta);
        TEST_ASSERT_EQUAL(stops[i], lv_textarea_get_cursor_pos(ta));
    }
    lv_textarea_cursor_right(ta);
    TEST_ASSERT_EQUAL(6, lv_textarea_get_cursor_pos(ta));

    for(i = 4; i > 0; i--) {
        lv_textarea_cursor_left(ta);
        TEST_ASSERT_EQUAL(stops[i - 1], lv_textarea_get_cursor_pos(ta));
    }
    lv_textarea_cursor_left(ta);
    TEST_ASSERT_EQUAL(0, lv_textarea_get_cursor_pos(ta));

    /*Backspace deletes only one character, so the vowel can be corrected*/
    lv_textarea_set_cursor_pos(ta, 3);
    lv_textarea_delete_char(ta);
    TEST_ASSERT_EQUAL_STRING("a\xE0\xB8\x81\xE0\xB8\x81\xE0\xB8\xB4" "b", lv_textarea_get_text(ta));
}

#endif /*LV_BUILD_TEST*/
