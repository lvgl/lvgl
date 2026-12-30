/**
 * @file test_typesetting_builtin.c
 *
 * Tests of the built-in typesetting engine: Arabic forms and right to left text
 */

#if LV_BUILD_TEST
#include "../lvgl.h"
#include "../../lvgl_private.h"

#include "unity/unity.h"

#define FONT        (&lv_font_dejavu_16_persian_hebrew)
#define GLYPH_MAX   128

static lv_typesetting_attributes_t attributes;

void setUp(void)
{
    lv_typesetting_attributes_init(&attributes);
}

void tearDown(void)
{
}

#if LV_TYPESETTING_BUILTIN_BIDI && LV_TYPESETTING_BUILTIN_ARABIC

static int compare_x(const void * a, const void * b)
{
    const lv_typesetting_glyph_t * glyph_a = a;
    const lv_typesetting_glyph_t * glyph_b = b;
    return (glyph_a->x_64 > glyph_b->x_64) - (glyph_a->x_64 < glyph_b->x_64);
}

/*Get the visible glyphs of a line from left to right*/
static uint32_t get_visual_glyphs(const lv_typesetting_line_t * line, lv_typesetting_glyph_t * out)
{
    uint32_t cnt = 0;
    for(uint32_t i = 0; i < line->glyph_cnt; i++) {
        if(line->glyphs[i].adv_w_64 == 0) continue;
        TEST_ASSERT_LESS_THAN(GLYPH_MAX, cnt);
        out[cnt++] = line->glyphs[i];
    }
    qsort(out, cnt, sizeof(out[0]), compare_x);
    return cnt;
}

/*Check that the glyphs of a one line text are the letters of `visual_text`, next to each other from left to right*/
static void check_visual_text(const char * text, lv_base_dir_t base_dir, const char * visual_text)
{
    attributes.base_dir = base_dir;

    lv_typesetting_shape_state_t ts;
    lv_typesetting_line_t line;
    lv_typesetting_glyph_t glyphs[GLYPH_MAX];
    lv_typesetting_shape_begin(&ts, text, FONT, &attributes);
    TEST_ASSERT_TRUE(lv_typesetting_shape_line(&ts, &line));
    uint32_t glyph_cnt = get_visual_glyphs(&line, glyphs);
    lv_typesetting_shape_end(&ts);

    uint32_t i = 0;
    uint32_t glyph_index = 0;
    int32_t x_64 = glyph_cnt ? glyphs[0].x_64 : 0;
    while(visual_text[i] != '\0') {
        lv_font_character_glyph_t expected;
        uint32_t letter = lv_text_encoded_next(visual_text, &i);
        lv_font_get_character_glyph(FONT, &expected, letter, 0);
        if(expected.adv_w == 0 || lv_text_is_marker(letter)) continue;

        TEST_ASSERT_LESS_THAN_MESSAGE(glyph_cnt, glyph_index, text);
        TEST_ASSERT_EQUAL_MESSAGE(expected.glyph_id, glyphs[glyph_index].glyph_id, text);
        TEST_ASSERT_EQUAL_MESSAGE(x_64, glyphs[glyph_index].x_64, text);
        x_64 += glyphs[glyph_index].adv_w_64;
        glyph_index++;
    }
    TEST_ASSERT_EQUAL_MESSAGE(glyph_cnt, glyph_index, text);
}

#endif

void test_typesetting_builtin_same_order_as_bidi_process(void)
{
#if LV_TYPESETTING_BUILTIN_BIDI && LV_TYPESETTING_BUILTIN_ARABIC
    static const char * texts[] = {
        "abc",
        "abc (def) 12",
        "שלום",
        "שלום עולם",
        "abc שלום def",
        "שלום abc (עולם) 12.5%",
        "(שלום) [abc] {עולם}",
        "abc (שלום) def",
        "מחיר: 12,345.67$ היום",
        "סלאם 10:45 - 2024/05/15",
        "السلام عليكم",
        "لا إله",
        "abc لا def الأ",
        "این یک متن فارسی است ۱۲۳",
        "می‌خواهم",
        "مُحَمَّد",
        "...שלום...",
        "12 שלום 34",
        " leading שלום",
    };
    static const lv_base_dir_t dirs[] = {LV_BASE_DIR_LTR, LV_BASE_DIR_RTL};

    for(uint32_t t = 0; t < sizeof(texts) / sizeof(texts[0]); t++) {
        char shaped[256];
        char visual[256];
        lv_text_ap_proc(texts[t], shaped);
        for(uint32_t d = 0; d < 2; d++) {
            lv_bidi_process(shaped, visual, dirs[d]);
            check_visual_text(texts[t], dirs[d], visual);
        }
    }
#endif
}

void test_typesetting_builtin_lam_alef(void)
{
#if LV_TYPESETTING_BUILTIN_BIDI && LV_TYPESETTING_BUILTIN_ARABIC
    /*Seen + lam + alef: the last two have a common glyph*/
    static const char * text = "سلا";

    lv_typesetting_shape_state_t ts;
    lv_typesetting_line_t line;
    lv_typesetting_shape_begin(&ts, text, FONT, &attributes);
    TEST_ASSERT_TRUE(lv_typesetting_shape_line(&ts, &line));
    TEST_ASSERT_EQUAL(2, line.glyph_cnt);
    TEST_ASSERT_EQUAL(2, line.glyphs[0].text_index);
    TEST_ASSERT_EQUAL(0, line.glyphs[1].text_index);
    const int32_t ligature_width = lv_typesetting_64_to_px(line.glyphs[0].adv_w_64);
    lv_typesetting_shape_end(&ts);

    /*But the cursor can stop between them*/
    lv_area_t lam;
    lv_area_t alef;
    bool is_rtl = false;
    lv_typesetting_get_character_box(&lam, &is_rtl, text, FONT, &attributes, 2);
    TEST_ASSERT_TRUE(is_rtl);
    lv_typesetting_get_character_box(&alef, &is_rtl, text, FONT, &attributes, 4);
    TEST_ASSERT_TRUE(is_rtl);
    TEST_ASSERT_EQUAL(ligature_width, lv_area_get_width(&lam) + lv_area_get_width(&alef));
    TEST_ASSERT_EQUAL(alef.x2 + 1, lam.x1);

    lv_point_t point = {lam.x1 + 1, 5};
    TEST_ASSERT_EQUAL(2, lv_typesetting_get_index_at(text, FONT, &attributes, &point, &is_rtl));
    TEST_ASSERT_TRUE(is_rtl);
    point.x = alef.x1 + 1;
    TEST_ASSERT_EQUAL(4, lv_typesetting_get_index_at(text, FONT, &attributes, &point, &is_rtl));
#endif
}

void test_typesetting_builtin_lam_alef_is_not_duplicated_in_the_next_line(void)
{
#if LV_TYPESETTING_BUILTIN_BIDI && LV_TYPESETTING_BUILTIN_ARABIC
    /*Lam + alef, but only one letter fits into a line*/
    static const char * text = "لا";
    lv_font_character_glyph_t lam_initial;
    lv_font_character_glyph_t alef_final;
    lv_font_get_character_glyph(FONT, &lam_initial, 0xFEDF, 0);
    lv_font_get_character_glyph(FONT, &alef_final, 0xFE8E, 0);
    attributes.max_width = 1;

    lv_typesetting_shape_state_t ts;
    lv_typesetting_line_t line;
    lv_typesetting_shape_begin(&ts, text, FONT, &attributes);
    TEST_ASSERT_TRUE(lv_typesetting_shape_line(&ts, &line));
    TEST_ASSERT_EQUAL(2, line.text_len);
    TEST_ASSERT_EQUAL(1, line.glyph_cnt);
    TEST_ASSERT_EQUAL(lam_initial.glyph_id, line.glyphs[0].glyph_id);
    TEST_ASSERT_TRUE(lv_typesetting_shape_line(&ts, &line));
    TEST_ASSERT_EQUAL(1, line.glyph_cnt);
    TEST_ASSERT_EQUAL(alef_final.glyph_id, line.glyphs[0].glyph_id);
    TEST_ASSERT_FALSE(lv_typesetting_shape_line(&ts, &line));
    lv_typesetting_shape_end(&ts);
#endif
}

void test_typesetting_builtin_letters_join_across_lines_and_parts(void)
{
#if LV_TYPESETTING_BUILTIN_BIDI && LV_TYPESETTING_BUILTIN_ARABIC
    /*Four beh letters broken after the second one: their forms don't change*/
    static const char * text = "بببب";
    lv_font_character_glyph_t initial;
    lv_font_character_glyph_t medial;
    lv_font_get_character_glyph(FONT, &initial, 0xFE91, 0);
    lv_font_get_character_glyph(FONT, &medial, 0xFE92, 0);
    attributes.max_width = initial.adv_w + medial.adv_w;

    lv_typesetting_shape_state_t ts;
    lv_typesetting_line_t line;
    lv_typesetting_shape_begin(&ts, text, FONT, &attributes);
    TEST_ASSERT_TRUE(lv_typesetting_shape_line(&ts, &line));
    TEST_ASSERT_EQUAL(4, line.text_len);
    TEST_ASSERT_EQUAL(medial.glyph_id, line.glyphs[0].glyph_id);
    TEST_ASSERT_EQUAL(initial.glyph_id, line.glyphs[1].glyph_id);
    TEST_ASSERT_TRUE(lv_typesetting_shape_line(&ts, &line));
    TEST_ASSERT_EQUAL(medial.glyph_id, line.glyphs[line.glyph_cnt - 1].glyph_id);
    lv_typesetting_shape_end(&ts);
#endif
}

void test_typesetting_builtin_rtl_line(void)
{
#if LV_TYPESETTING_BUILTIN_BIDI && LV_TYPESETTING_BUILTIN_ARABIC
    static const char * text = "שלום עולם";
    lv_point_t size;
    lv_typesetting_get_size(&size, "שלום", FONT, &attributes);
    attributes.max_width = size.x + 3;

    /*The space at the end hangs out on the left*/
    lv_typesetting_shape_state_t ts;
    lv_typesetting_line_t line;
    lv_typesetting_glyph_t glyphs[GLYPH_MAX];
    lv_typesetting_shape_begin(&ts, text, FONT, &attributes);
    TEST_ASSERT_TRUE(lv_typesetting_shape_line(&ts, &line));
    TEST_ASSERT_EQUAL(9, line.text_len);
    TEST_ASSERT_EQUAL(size.x, line.width);
    TEST_ASSERT_EQUAL(5, get_visual_glyphs(&line, glyphs));
    TEST_ASSERT_EQUAL(8, glyphs[0].text_index);
    TEST_ASSERT_EQUAL(-glyphs[0].adv_w_64, glyphs[0].x_64);
    TEST_ASSERT_EQUAL(0, glyphs[1].x_64);
    TEST_ASSERT_EQUAL(0, glyphs[4].text_index);
    lv_typesetting_shape_end(&ts);

    /*The lines are aligned to the right by default*/
    bool is_rtl = false;
    lv_area_t box;
    lv_typesetting_get_character_box(&box, &is_rtl, text, FONT, &attributes, 0);
    TEST_ASSERT_TRUE(is_rtl);
    TEST_ASSERT_EQUAL(attributes.max_width, box.x2 + 1);

    /*The text ends on the left*/
    lv_typesetting_get_character_box(&box, &is_rtl, "שלום", FONT, &attributes, 8);
    TEST_ASSERT_TRUE(is_rtl);
    TEST_ASSERT_EQUAL(3, box.x1);
    TEST_ASSERT_EQUAL(0, lv_area_get_width(&box));
#endif
}

void test_typesetting_builtin_mixed_directions(void)
{
#if LV_TYPESETTING_BUILTIN_BIDI && LV_TYPESETTING_BUILTIN_ARABIC
    static const char * text = "ab שלום (12)";
    attributes.max_width = 300;

    /*Each character can be found at its box in both directions*/
    static const lv_base_dir_t dirs[] = {LV_BASE_DIR_LTR, LV_BASE_DIR_RTL};
    for(uint32_t d = 0; d < 2; d++) {
        attributes.base_dir = dirs[d];
        uint32_t i = 0;
        while(text[i] != '\0') {
            lv_area_t box;
            bool is_rtl;
            bool is_rtl_at;
            lv_typesetting_get_character_box(&box, &is_rtl, text, FONT, &attributes, i);
            lv_point_t point = {(box.x1 + box.x2) / 2, 5};
            TEST_ASSERT_EQUAL(i, lv_typesetting_get_index_at(text, FONT, &attributes, &point, &is_rtl_at));
            TEST_ASSERT_EQUAL(is_rtl, is_rtl_at);
            i = lv_typesetting_get_next_cursor_pos(text, i);
        }
    }
#endif
}

void test_typesetting_builtin_text_order_to_x(void)
{
#if LV_TYPESETTING_BUILTIN_BIDI
    static const char * text = "ab שלום (12)";
    static const lv_base_dir_t dirs[] = {LV_BASE_DIR_LTR, LV_BASE_DIR_RTL};
    for(uint32_t d = 0; d < 2; d++) {
        attributes.base_dir = dirs[d];
        lv_typesetting_shape_state_t ts;
        lv_typesetting_line_t line;
        lv_typesetting_shape_begin(&ts, text, FONT, &attributes);
        TEST_ASSERT_TRUE(lv_typesetting_shape_line(&ts, &line));

        /*Add the widths in the order of the text to always get the next character*/
        int32_t width_sum = 0;
        uint32_t i = 0;
        while(text[i] != '\0') {
            lv_typesetting_character_pos_t pos;
            lv_typesetting_line_get_character_pos(&ts, &line, i, &pos);
            int32_t x = lv_typesetting_line_text_order_to_x(&ts, width_sum + pos.width / 2);
            TEST_ASSERT_EQUAL(i, lv_typesetting_line_get_index_at(&ts, &line, x, NULL));
            width_sum += pos.width;
            i = lv_typesetting_get_next_cursor_pos(text, i);
        }

        int32_t x = lv_typesetting_line_text_order_to_x(&ts, width_sum);
        TEST_ASSERT_EQUAL(lv_strlen(text), lv_typesetting_line_get_index_at(&ts, &line, x, NULL));
        x = lv_typesetting_line_text_order_to_x(&ts, -1);
        TEST_ASSERT_EQUAL(0, lv_typesetting_line_get_index_at(&ts, &line, x, NULL));
        lv_typesetting_shape_end(&ts);
    }
#endif
}

void test_typesetting_builtin_recolor_in_rtl(void)
{
#if LV_TYPESETTING_BUILTIN_BIDI && LV_TYPESETTING_BUILTIN_ARABIC
    /*The recolor command must not be visible and must not change the order*/
    attributes.flags = LV_TEXT_FLAG_RECOLOR;
    char visual[64];
    lv_bidi_process("של ום", visual, LV_BASE_DIR_RTL);
    check_visual_text("של #ff0000 ום#", LV_BASE_DIR_RTL, visual);
#endif
}

#endif
