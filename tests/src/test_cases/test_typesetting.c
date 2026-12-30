/**
 * @file test_typesetting.c
 *
 * Tests of what is common in all typesetting engines: line breaking, size and positions.
 */

#if LV_BUILD_TEST
#include "../lvgl.h"
#include "../../lvgl_private.h"

#include "unity/unity.h"

#define FONT        (&lv_font_montserrat_14)
#define FONT_CJK    (&lv_font_source_han_sans_sc_16_cjk)
#define ZWSP        "\xE2\x80\x8B"

static lv_typesetting_attributes_t attributes;

void setUp(void)
{
    lv_typesetting_attributes_init(&attributes);
}

void tearDown(void)
{
}

/*Write the lines separated with '|' into a static buffer*/
static const char * get_lines(const char * text, const lv_font_t * font)
{
    static char buf[1024];
    uint32_t len = 0;
    uint32_t next_start = 0;

    lv_typesetting_shape_state_t ts;
    lv_typesetting_line_t line;
    lv_typesetting_shape_begin(&ts, text, font, &attributes);
    while(lv_typesetting_shape_line(&ts, &line)) {
        TEST_ASSERT_EQUAL(next_start, line.text_start);
        next_start = line.text_start + line.text_len;
        TEST_ASSERT_LESS_THAN(sizeof(buf), len + line.text_len + 2);

        if(line.text_start > 0) buf[len++] = '|';
        lv_memcpy(&buf[len], &text[line.text_start], line.text_len);
        len += line.text_len;
    }
    buf[len] = '\0';
    TEST_ASSERT_FALSE(lv_typesetting_shape_line(&ts, &line));
    lv_typesetting_shape_end(&ts);
    TEST_ASSERT_EQUAL(lv_strlen(text), next_start);

    return buf;
}

static int32_t get_width(const char * text, const lv_font_t * font)
{
    lv_point_t size;
    lv_typesetting_attributes_t attr;
    lv_typesetting_attributes_init(&attr);
    attr.letter_space = attributes.letter_space;
    lv_typesetting_get_size(&size, text, font, &attr);
    return size.x;
}

void test_typesetting_empty_text(void)
{
    lv_typesetting_shape_state_t ts;
    lv_typesetting_line_t line;
    lv_typesetting_shape_begin(&ts, "", FONT, &attributes);
    TEST_ASSERT_TRUE(lv_typesetting_shape_line(&ts, &line));
    TEST_ASSERT_EQUAL(0, line.text_len);
    TEST_ASSERT_EQUAL(0, line.width);
    TEST_ASSERT_EQUAL(0, line.glyph_cnt);
    TEST_ASSERT_FALSE(lv_typesetting_shape_line(&ts, &line));
    lv_typesetting_shape_end(&ts);

    lv_point_t size;
    lv_typesetting_get_size(&size, "", FONT, &attributes);
    TEST_ASSERT_EQUAL(0, size.x);
    TEST_ASSERT_EQUAL(lv_font_get_line_height(FONT), size.y);
}

void test_typesetting_glyphs(void)
{
    attributes.letter_space = 3;

    lv_typesetting_shape_state_t ts;
    lv_typesetting_line_t line;
    lv_typesetting_shape_begin(&ts, "AVA", FONT, &attributes);
    TEST_ASSERT_TRUE(lv_typesetting_shape_line(&ts, &line));
    TEST_ASSERT_EQUAL(3, line.glyph_cnt);

    lv_font_character_glyph_t a_glyph;
    lv_font_get_character_glyph(FONT, &a_glyph, 'A', 'V');
    TEST_ASSERT_EQUAL_PTR(FONT, line.glyphs[0].font);
    TEST_ASSERT_EQUAL(a_glyph.glyph_id, line.glyphs[0].glyph_id);
    TEST_ASSERT_EQUAL(a_glyph.glyph_id, line.glyphs[2].glyph_id);
    TEST_ASSERT_NOT_EQUAL(a_glyph.glyph_id, line.glyphs[1].glyph_id);

    /*The positions are in 1/64 pixels*/
    TEST_ASSERT_EQUAL(a_glyph.adv_w * 64, line.glyphs[0].adv_w_64);
    TEST_ASSERT_EQUAL(0, line.glyphs[0].x_64);
    TEST_ASSERT_EQUAL(line.glyphs[0].adv_w_64 + 3 * 64, line.glyphs[1].x_64);
    TEST_ASSERT_EQUAL(line.glyphs[1].x_64 + line.glyphs[1].adv_w_64 + 3 * 64, line.glyphs[2].x_64);
    TEST_ASSERT_EQUAL(line.glyphs[2].x_64 + line.glyphs[2].adv_w_64, line.width * 64);
    for(uint32_t i = 0; i < 3; i++) TEST_ASSERT_EQUAL(i, line.glyphs[i].text_index);
    lv_typesetting_shape_end(&ts);
}

void test_typesetting_64_to_px(void)
{
    TEST_ASSERT_EQUAL(0, lv_typesetting_64_to_px(0));
    TEST_ASSERT_EQUAL(0, lv_typesetting_64_to_px(31));
    TEST_ASSERT_EQUAL(1, lv_typesetting_64_to_px(32));
    TEST_ASSERT_EQUAL(5, lv_typesetting_64_to_px(5 * 64));
    TEST_ASSERT_EQUAL(0, lv_typesetting_64_to_px(-32));
    TEST_ASSERT_EQUAL(-1, lv_typesetting_64_to_px(-33));
    TEST_ASSERT_EQUAL(-5, lv_typesetting_64_to_px(-5 * 64));
}

void test_typesetting_missing_glyph(void)
{
    lv_typesetting_shape_state_t ts;
    lv_typesetting_line_t line;
    lv_typesetting_shape_begin(&ts, "a中\t", FONT, &attributes);
    TEST_ASSERT_TRUE(lv_typesetting_shape_line(&ts, &line));
    TEST_ASSERT_EQUAL(3, line.glyph_cnt);
    TEST_ASSERT_EQUAL_PTR(FONT, line.glyphs[0].font);

    /*Drawn as a placeholder*/
    TEST_ASSERT_NULL(line.glyphs[1].font);
    TEST_ASSERT_GREATER_THAN(0, line.glyphs[1].adv_w_64);

    /*Not drawn at all*/
    TEST_ASSERT_EQUAL_PTR(FONT, line.glyphs[2].font);
    TEST_ASSERT_EQUAL(LV_FONT_GLYPH_ID_NONE, line.glyphs[2].glyph_id);
    TEST_ASSERT_EQUAL(0, line.glyphs[2].adv_w_64);
    lv_typesetting_shape_end(&ts);
}

void test_typesetting_new_lines(void)
{
    TEST_ASSERT_EQUAL_STRING("one\n|two\n|", get_lines("one\ntwo\n", FONT));
    TEST_ASSERT_EQUAL_STRING("\n|\n|a", get_lines("\n\na", FONT));
    TEST_ASSERT_EQUAL_STRING("one\r\n|\r\n|two\r|a", get_lines("one\r\n\r\ntwo\ra", FONT));

    lv_point_t size;
    const int32_t line_height = lv_font_get_line_height(FONT);
    attributes.line_space = 5;
    lv_typesetting_get_size(&size, "one\ntwo\n", FONT, &attributes);
    TEST_ASSERT_EQUAL(3 * line_height + 2 * 5, size.y);

    /*The line space counts even if the height is not positive*/
    attributes.line_space = -2 * line_height;
    lv_typesetting_get_size(&size, "one\ntwo\n", FONT, &attributes);
    TEST_ASSERT_EQUAL(-1 * line_height, size.y);
}

void test_typesetting_invalid_text_is_not_overlapped(void)
{
    /*0xff is not a valid UTF-8 byte*/
    static const char * texts[] = {"\xff", "\xff" "abc", "abc \xff שלום def", "שלום \xff abc"};
    static const lv_base_dir_t dirs[] = {LV_BASE_DIR_LTR, LV_BASE_DIR_RTL};

    for(uint32_t t = 0; t < sizeof(texts) / sizeof(texts[0]); t++) {
        for(uint32_t d = 0; d < 2; d++) {
            attributes.base_dir = dirs[d];
            lv_typesetting_shape_state_t ts;
            lv_typesetting_line_t line;
            lv_typesetting_shape_begin(&ts, texts[t], FONT, &attributes);
            TEST_ASSERT_TRUE(lv_typesetting_shape_line(&ts, &line));
            for(uint32_t i = 0; i < line.glyph_cnt; i++) {
                for(uint32_t j = 0; j < i; j++) {
                    const lv_typesetting_glyph_t * a = &line.glyphs[i];
                    const lv_typesetting_glyph_t * b = &line.glyphs[j];
                    TEST_ASSERT_TRUE(a->x_64 + a->adv_w_64 <= b->x_64 || b->x_64 + b->adv_w_64 <= a->x_64);
                }
            }
            lv_typesetting_shape_end(&ts);
        }
    }
}

void test_typesetting_wrap(void)
{
    attributes.max_width = get_width("Hello big", FONT);
    TEST_ASSERT_EQUAL_STRING("Hello big |world", get_lines("Hello big world", FONT));

    /*The spaces can hang out, and they are not part of the width*/
    TEST_ASSERT_EQUAL_STRING("Hello big    |world", get_lines("Hello big    world", FONT));
    lv_point_t size;
    lv_typesetting_get_size(&size, "Hello big    world", FONT, &attributes);
    TEST_ASSERT_EQUAL(attributes.max_width, size.x);

    attributes.max_width--;
    TEST_ASSERT_EQUAL_STRING("Hello |big |world", get_lines("Hello big world", FONT));

    attributes.flags = LV_TEXT_FLAG_EXPAND;
    TEST_ASSERT_EQUAL_STRING("Hello big world", get_lines("Hello big world", FONT));

    attributes.flags = LV_TEXT_FLAG_BREAK_ALL;
    TEST_ASSERT_EQUAL_STRING("Hello bi|g world", get_lines("Hello big world", FONT));
}

void test_typesetting_punctuation_stays_with_the_word(void)
{
    attributes.max_width = get_width("Hello big", FONT);
    TEST_ASSERT_EQUAL_STRING("Hello |big, a", get_lines("Hello big, a", FONT));
}

void test_typesetting_long_word_is_cut(void)
{
    attributes.max_width = get_width("abcd", FONT);
    TEST_ASSERT_EQUAL_STRING("abcd|efgh", get_lines("abcdefgh", FONT));

    /*There is at least one letter in each line*/
    attributes.max_width = 0;
    TEST_ASSERT_EQUAL_STRING("á|b|c", get_lines("ábc", FONT));
    attributes.max_width = -10;
    TEST_ASSERT_EQUAL_STRING("a|b", get_lines("ab", FONT));
}

void test_typesetting_no_kerning_with_the_next_line(void)
{
    const lv_font_t * font = &lv_font_montserrat_24;
    const int32_t width_a = lv_font_get_glyph_width(font, 'A', 0);
    TEST_ASSERT_LESS_THAN(width_a, lv_font_get_glyph_width(font, 'A', 'V'));

    /*Only one letter fits in a line*/
    lv_typesetting_attributes_init(&attributes);
    attributes.max_width = width_a + 1;
    lv_typesetting_shape_state_t ts;
    lv_typesetting_line_t line;
    lv_typesetting_shape_begin(&ts, "AVAVAV", font, &attributes);
    TEST_ASSERT_TRUE(lv_typesetting_shape_line(&ts, &line));
    TEST_ASSERT_EQUAL(1, line.glyph_cnt);
    TEST_ASSERT_EQUAL(1, line.text_len);
    TEST_ASSERT_EQUAL(width_a, lv_typesetting_64_to_px(line.glyphs[0].adv_w_64));
    /*The measured width still has the kerning, as it always had*/
    TEST_ASSERT_EQUAL(lv_font_get_glyph_width(font, 'A', 'V'), line.width);
    lv_typesetting_shape_end(&ts);
}

void test_typesetting_zero_width_space_is_a_break(void)
{
    attributes.max_width = get_width("abcdef", FONT);
    TEST_ASSERT_EQUAL_STRING("abc" ZWSP "|defg", get_lines("abc" ZWSP "defg", FONT));
    TEST_ASSERT_EQUAL_STRING("abc" ZWSP "def", get_lines("abc" ZWSP "def", FONT));
}

void test_typesetting_cjk_wrap(void)
{
    attributes.max_width = get_width("中中中", FONT_CJK);
    TEST_ASSERT_EQUAL_STRING("中中中|中中", get_lines("中中中中中", FONT_CJK));

    /*A line can't start with a full stop and can't end with an opening bracket*/
    TEST_ASSERT_EQUAL_STRING("中中|中。中", get_lines("中中中。中", FONT_CJK));
    TEST_ASSERT_EQUAL_STRING("中中|（中|中）", get_lines("中中（中中）", FONT_CJK));

    /*Extension A and B*/
    attributes.max_width = get_width("㐀", FONT_CJK);
    TEST_ASSERT_EQUAL_STRING("㐀|㐀", get_lines("㐀㐀", FONT_CJK));
    TEST_ASSERT_EQUAL_STRING("𠀀|𠀀", get_lines("𠀀𠀀", FONT_CJK));
    TEST_ASSERT_TRUE(lv_text_is_a_word(0x3400));
    TEST_ASSERT_TRUE(lv_text_is_a_word(0x20000));
}

void test_typesetting_text_length(void)
{
    attributes.text_length = 5;

    lv_typesetting_shape_state_t ts;
    lv_typesetting_line_t line;
    lv_typesetting_shape_begin(&ts, "Hello world", FONT, &attributes);
    TEST_ASSERT_TRUE(lv_typesetting_shape_line(&ts, &line));
    TEST_ASSERT_EQUAL(5, line.text_len);
    TEST_ASSERT_EQUAL(5, line.glyph_cnt);
    TEST_ASSERT_FALSE(lv_typesetting_shape_line(&ts, &line));
    lv_typesetting_shape_end(&ts);
}

void test_typesetting_recolor(void)
{
    attributes.flags = LV_TEXT_FLAG_RECOLOR;

    lv_typesetting_shape_state_t ts;
    lv_typesetting_line_t line;
    lv_typesetting_shape_begin(&ts, "a#ff0000 b\nc#d", FONT, &attributes);
    TEST_ASSERT_TRUE(lv_typesetting_shape_line(&ts, &line));
    TEST_ASSERT_EQUAL(2, line.glyph_cnt);
    TEST_ASSERT_EQUAL(0, line.glyphs[0].text_index);
    TEST_ASSERT_EQUAL(9, line.glyphs[1].text_index);

    /*The command continues in the next line*/
    TEST_ASSERT_TRUE(lv_typesetting_shape_line(&ts, &line));
    TEST_ASSERT_EQUAL(2, line.glyph_cnt);
    TEST_ASSERT_EQUAL(11, line.glyphs[0].text_index);
    TEST_ASSERT_EQUAL(13, line.glyphs[1].text_index);

    /*Also if the lines before it are skipped*/
    lv_typesetting_shape_go_to(&ts, 11);
    TEST_ASSERT_TRUE(lv_typesetting_shape_line(&ts, &line));
    TEST_ASSERT_EQUAL(11, line.text_start);
    TEST_ASSERT_EQUAL(2, line.glyph_cnt);
    TEST_ASSERT_FALSE(lv_typesetting_shape_line(&ts, &line));
    lv_typesetting_shape_end(&ts);
}

void test_typesetting_char_box(void)
{
    const int32_t line_height = lv_font_get_line_height(FONT);
    lv_area_t box;
    bool is_rtl = true;
    attributes.line_space = 4;
    attributes.letter_space = 2;

    lv_typesetting_get_character_box(&box, &is_rtl, "ab\ncd", FONT, &attributes, 4);
    TEST_ASSERT_FALSE(is_rtl);
    TEST_ASSERT_EQUAL(get_width("c", FONT) + 2, box.x1);
    TEST_ASSERT_EQUAL(get_width("cd", FONT), box.x2 + 1);
    TEST_ASSERT_EQUAL(line_height + 4, box.y1);
    TEST_ASSERT_EQUAL(line_height, lv_area_get_height(&box));

    /*The new line character and the end of the text have no width*/
    lv_typesetting_get_character_box(&box, NULL, "ab\ncd", FONT, &attributes, 2);
    TEST_ASSERT_EQUAL(get_width("ab", FONT) + 2, box.x1);
    TEST_ASSERT_EQUAL(0, lv_area_get_width(&box));
    TEST_ASSERT_EQUAL(0, box.y1);
    lv_typesetting_get_character_box(&box, NULL, "ab\ncd", FONT, &attributes, 5);
    TEST_ASSERT_EQUAL(get_width("cd", FONT) + 2, box.x1);
    TEST_ASSERT_EQUAL(0, lv_area_get_width(&box));
    TEST_ASSERT_EQUAL(line_height + 4, box.y1);
    lv_typesetting_get_character_box(&box, NULL, "ab\n", FONT, &attributes, 3);
    TEST_ASSERT_EQUAL(0, box.x1);
    TEST_ASSERT_EQUAL(line_height + 4, box.y1);

    attributes.max_width = 200;
    attributes.align = LV_TEXT_ALIGN_RIGHT;
    lv_typesetting_get_character_box(&box, NULL, "ab", FONT, &attributes, 1);
    TEST_ASSERT_EQUAL(200, box.x2 + 1);
}

void test_typesetting_index_at(void)
{
    static const char * text = "Hello big\nworld";
    attributes.max_width = 200;
    attributes.letter_space = 1;

    static const lv_text_align_t aligns[] = {LV_TEXT_ALIGN_LEFT, LV_TEXT_ALIGN_CENTER, LV_TEXT_ALIGN_RIGHT};
    for(uint32_t a = 0; a < 3; a++) {
        attributes.align = aligns[a];
        for(uint32_t i = 0; text[i] != '\0'; i++) {
            if(text[i] == '\n') continue;
            lv_area_t box;
            lv_typesetting_get_character_box(&box, NULL, text, FONT, &attributes, i);
            lv_point_t point = {(box.x1 + box.x2) / 2, (box.y1 + box.y2) / 2};
            TEST_ASSERT_EQUAL(i, lv_typesetting_get_index_at(text, FONT, &attributes, &point, NULL));
        }
    }

    /*Outside of the text*/
    attributes.align = LV_TEXT_ALIGN_LEFT;
    lv_point_t point = {-5, -5};
    TEST_ASSERT_EQUAL(0, lv_typesetting_get_index_at(text, FONT, &attributes, &point, NULL));
    point.x = 190;
    TEST_ASSERT_EQUAL(9, lv_typesetting_get_index_at(text, FONT, &attributes, &point, NULL));
    point.y = 500;
    TEST_ASSERT_EQUAL(15, lv_typesetting_get_index_at(text, FONT, &attributes, &point, NULL));
}

void test_typesetting_cursor_pos(void)
{
    /*Latin with a combining accent*/
    static const char * latin = "ae\xCC\x81z";
    TEST_ASSERT_EQUAL(1, lv_typesetting_get_next_cursor_pos(latin, 0));
    TEST_ASSERT_EQUAL(4, lv_typesetting_get_next_cursor_pos(latin, 1));
    TEST_ASSERT_EQUAL(5, lv_typesetting_get_next_cursor_pos(latin, 4));
    TEST_ASSERT_EQUAL(5, lv_typesetting_get_next_cursor_pos(latin, 5));
    TEST_ASSERT_EQUAL(4, lv_typesetting_get_prev_cursor_pos(latin, 5));
    TEST_ASSERT_EQUAL(1, lv_typesetting_get_prev_cursor_pos(latin, 4));
    TEST_ASSERT_EQUAL(0, lv_typesetting_get_prev_cursor_pos(latin, 0));

    /*Thai: consonant + vowel + tone mark, consonant + sara am*/
    static const char * thai = "ที่น้ำ";
    TEST_ASSERT_EQUAL(9, lv_typesetting_get_next_cursor_pos(thai, 0));
    TEST_ASSERT_EQUAL(18, lv_typesetting_get_next_cursor_pos(thai, 9));
    TEST_ASSERT_EQUAL(9, lv_typesetting_get_prev_cursor_pos(thai, 18));

    /*Devanagari: na, ma, sa + virama + ta + vowel sign*/
    static const char * hindi = "नमस्ते";
    TEST_ASSERT_EQUAL(3, lv_typesetting_get_next_cursor_pos(hindi, 0));
    TEST_ASSERT_EQUAL(6, lv_typesetting_get_next_cursor_pos(hindi, 3));
    TEST_ASSERT_EQUAL(18, lv_typesetting_get_next_cursor_pos(hindi, 6));
    TEST_ASSERT_EQUAL(6, lv_typesetting_get_prev_cursor_pos(hindi, 18));
}

void test_typesetting_words_are_joined(void)
{
    static const char * text = "one two, three (four) five six seven eight nine ten";

    /*Only a few runs are needed, but the positions have to be the same as without joining*/
    lv_typesetting_shape_state_t ts;
    lv_typesetting_line_t line;
    lv_typesetting_shape_begin(&ts, text, FONT, &attributes);
    TEST_ASSERT_TRUE(lv_typesetting_shape_line(&ts, &line));
    TEST_ASSERT_LESS_OR_EQUAL(2, ts.run_cnt);
    TEST_ASSERT_EQUAL(lv_strlen(text), line.glyph_cnt);

    int32_t x = 0;
    uint32_t i;
    for(i = 0; i < line.glyph_cnt; i++) {
        TEST_ASSERT_EQUAL(i, line.glyphs[i].text_index);
        TEST_ASSERT_EQUAL(x * 64, line.glyphs[i].x_64);

        lv_typesetting_character_pos_t pos;
        lv_typesetting_line_get_character_pos(&ts, &line, i, &pos);
        TEST_ASSERT_EQUAL(x, pos.x);
        TEST_ASSERT_EQUAL(i, lv_typesetting_line_get_index_at(&ts, &line, x, NULL));
        x += lv_typesetting_64_to_px(line.glyphs[i].adv_w_64);
    }
    TEST_ASSERT_EQUAL(x, line.width);
    lv_typesetting_shape_end(&ts);
}

void test_typesetting_fallback_font(void)
{
    lv_font_t font = *FONT;
    font.fallback = FONT_CJK;

    lv_typesetting_shape_state_t ts;
    lv_typesetting_line_t line;
    lv_typesetting_shape_begin(&ts, "a中b", &font, &attributes);
    TEST_ASSERT_TRUE(lv_typesetting_shape_line(&ts, &line));
    TEST_ASSERT_EQUAL(3, line.glyph_cnt);
    TEST_ASSERT_EQUAL_PTR(&font, line.glyphs[0].font);
    TEST_ASSERT_EQUAL_PTR(FONT_CJK, line.glyphs[1].font);
    TEST_ASSERT_EQUAL_PTR(&font, line.glyphs[2].font);
    lv_typesetting_shape_end(&ts);
}

#endif
