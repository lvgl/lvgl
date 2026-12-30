#if LV_BUILD_TEST
#include "../lvgl.h"
#include "../../lvgl_private.h"

#include "unity/unity.h"

static lv_obj_t * spangroup = NULL;
static lv_obj_t * active_screen = NULL;

void setUp(void)
{
    spangroup = lv_spangroup_create(NULL);
}

void tearDown(void)
{
    lv_obj_delete(spangroup);

    if(active_screen) {
        lv_obj_clean(active_screen);
    }

    spangroup = NULL;
    active_screen = NULL;
}

void test_spangroup_create_returns_not_null_object(void)
{
    lv_obj_t * obj = lv_spangroup_create(NULL);

    TEST_ASSERT(NULL != obj);
}

void test_spangroup_new_span_with_valid_parameter_returns_not_null_object(void)
{
    lv_span_t * span = lv_spangroup_add_span(spangroup);

    TEST_ASSERT(NULL != span);
    TEST_ASSERT_EQUAL_INT(1, lv_spangroup_get_span_count(spangroup));
}

void test_spangroup_delete_span_span_is_null(void)
{
    lv_span_t * span = lv_spangroup_add_span(spangroup);

    lv_spangroup_delete_span(spangroup, span);

    TEST_ASSERT_EQUAL_INT(0, lv_spangroup_get_span_count(spangroup));
}

void test_span_set_text(void)
{
    const char * test_text = "Test Text";
    lv_span_t * span = lv_spangroup_add_span(spangroup);

    lv_span_set_text(span, test_text);

    TEST_ASSERT_EQUAL_STRING(span->txt, test_text);
}

void test_span_set_text_with_previous_test_overwrites(void)
{
    const char * old_test_text = "Old Test Text";
    const char * new_test_text = "New Test Text and it is longer";
    lv_span_t * span = lv_spangroup_add_span(spangroup);

    lv_span_set_text(span, old_test_text);
    lv_span_set_text(span, new_test_text);

    TEST_ASSERT_EQUAL_STRING(span->txt, new_test_text);
}

void test_span_set_text_static(void)
{
    const char * test_text = "Test Text";
    lv_span_t * span = lv_spangroup_add_span(spangroup);

    lv_span_set_text_static(span, test_text);

    TEST_ASSERT_EQUAL_STRING(span->txt, test_text);
}

void test_span_set_text_static_with_previous_text_overwrites(void)
{
    const char * old_test_text = "Old Test Text";
    const char * new_test_text = "New Test Text and it is longer";
    lv_span_t * span = lv_spangroup_add_span(spangroup);
    lv_span_set_text_static(span, old_test_text);
    lv_span_set_text_static(span, new_test_text);

    TEST_ASSERT_EQUAL_STRING(span->txt, new_test_text);
}

void test_spangroup_get_align(void)
{
    const lv_text_align_t align = LV_TEXT_ALIGN_CENTER;
    lv_obj_set_style_text_align(spangroup, align, LV_PART_MAIN);

    TEST_ASSERT_EQUAL(align, lv_spangroup_get_align(spangroup));
}

void test_spangroup_set_overflow(void)
{
    const lv_span_overflow_t overflow = LV_SPAN_OVERFLOW_ELLIPSIS;
    lv_spangroup_set_overflow(spangroup, overflow);

    TEST_ASSERT_EQUAL(overflow, lv_spangroup_get_overflow(spangroup));
}

void test_spangroup_set_overflow_invalid_parameters_overflow_not_changed(void)
{
    lv_spangroup_set_overflow(spangroup, LV_SPAN_OVERFLOW_ELLIPSIS);
    lv_spangroup_set_overflow(spangroup, LV_SPAN_OVERFLOW_LAST);

    TEST_ASSERT_EQUAL(LV_SPAN_OVERFLOW_ELLIPSIS, lv_spangroup_get_overflow(spangroup));
}

void test_spangroup_set_indent(void)
{
    const int32_t indent = 100;

    lv_spangroup_set_indent(spangroup, indent);

    TEST_ASSERT_EQUAL(indent, lv_spangroup_get_indent(spangroup));
}

void test_spangroup_get_mode(void)
{
    /* The mode is derived from the width/height being LV_SIZE_CONTENT or fixed */
    lv_obj_set_size(spangroup, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
    TEST_ASSERT_EQUAL(LV_SPAN_MODE_EXPAND, lv_spangroup_get_mode(spangroup));

    lv_obj_set_size(spangroup, 100, LV_SIZE_CONTENT);
    TEST_ASSERT_EQUAL(LV_SPAN_MODE_BREAK, lv_spangroup_get_mode(spangroup));

    lv_obj_set_size(spangroup, 100, 100);
    TEST_ASSERT_EQUAL(LV_SPAN_MODE_FIXED, lv_spangroup_get_mode(spangroup));
}

void test_spangroup_set_max_lines(void)
{
    const int32_t lines = 100;

    lv_spangroup_set_max_lines(spangroup, lines);

    TEST_ASSERT_EQUAL_INT32(lines, lv_spangroup_get_max_lines(spangroup));
}

void test_spangroup_get_max_lines_for_new_span_group(void)
{
    int32_t lines;

    lines = lv_spangroup_get_max_lines(spangroup);

    TEST_ASSERT_EQUAL_INT32(-1, lines);

    lines = 3;
    lv_spangroup_set_max_lines(spangroup, lines);
    lines = lv_spangroup_get_max_lines(spangroup);

    TEST_ASSERT_EQUAL_INT32(3, lines);
}

void test_spangroup_get_max_line_h(void)
{
    int32_t max_line;

    max_line = lv_spangroup_get_max_line_height(spangroup);

    TEST_ASSERT_EQUAL(0, (uint32_t)max_line);

    (void)lv_spangroup_add_span(spangroup);
    max_line = lv_spangroup_get_max_line_height(spangroup);

    // TODO: find out why this magic numberdd
    TEST_ASSERT_EQUAL(16, (uint32_t)max_line);
}

void test_spangroup_draw(void)
{
    active_screen = lv_screen_active();
    spangroup = lv_spangroup_create(active_screen);
    lv_obj_set_height(spangroup, LV_SIZE_CONTENT);
    lv_obj_set_width(spangroup, 100);
    lv_span_t * span_1 = lv_spangroup_add_span(spangroup);
    lv_span_set_text(span_1, "This text is over 100 pixels width");

    TEST_ASSERT_EQUAL_SCREENSHOT("widgets/span_01.png");

    lv_span_t * span_2 = lv_spangroup_add_span(spangroup);
    lv_span_set_text(span_2, "This text is also over 100 pixels width");
    lv_style_set_text_decor(&span_2->style, LV_TEXT_DECOR_STRIKETHROUGH);

    TEST_ASSERT_EQUAL_SCREENSHOT("widgets/span_02.png");

    lv_obj_set_style_text_align(spangroup, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN);

    TEST_ASSERT_EQUAL_SCREENSHOT("widgets/span_03.png");

    lv_obj_set_size(spangroup, LV_SIZE_CONTENT, LV_SIZE_CONTENT);

    TEST_ASSERT_EQUAL_SCREENSHOT("widgets/span_04.png");

    lv_obj_set_width(spangroup, 100);
    lv_obj_set_content_height(spangroup, 100);

    TEST_ASSERT_EQUAL_SCREENSHOT("widgets/span_05.png");
}

void test_spangroup_get_child(void)
{
    const int32_t span_1_idx = 0;
    const int32_t span_2_idx = 1;
    lv_span_t * span_1 = lv_spangroup_add_span(spangroup);
    lv_span_t * span_2 = lv_spangroup_add_span(spangroup);

    TEST_ASSERT_EQUAL_PTR(span_2, lv_spangroup_get_child(spangroup, span_2_idx));
    TEST_ASSERT_EQUAL_PTR(span_1, lv_spangroup_get_child(spangroup, span_1_idx));
}

void test_spangroup_get_child_count(void)
{
    (void)lv_spangroup_add_span(spangroup);
    (void)lv_spangroup_add_span(spangroup);

    const uint32_t cnt = lv_spangroup_get_span_count(spangroup);

    TEST_ASSERT_EQUAL(2, cnt);
}

void test_spangroup_get_expand_width(void)
{
    const uint32_t experimental_size = 232;
    const uint32_t constrained_size = 232;
    active_screen = lv_screen_active();

    spangroup = lv_spangroup_create(active_screen);
    lv_span_t * span = lv_spangroup_add_span(spangroup);
    lv_span_set_text(span, "This text is over 100 pixels width");

    TEST_ASSERT_EQUAL_INT(experimental_size,
                          lv_spangroup_get_expand_width(spangroup, UINT32_MAX));

    TEST_ASSERT_EQUAL_INT(constrained_size,
                          lv_spangroup_get_expand_width(spangroup, experimental_size));
}

void test_spangroup_newlines(void)
{
    active_screen = lv_screen_active();
    spangroup = lv_spangroup_create(active_screen);
    lv_obj_set_size(spangroup, LV_PCT(100), LV_PCT(100));

    lv_span_set_text(lv_spangroup_add_span(spangroup), "Lorem\n");
    lv_span_set_text(lv_spangroup_add_span(spangroup), "ipsum");

    lv_span_set_text(lv_spangroup_add_span(spangroup), "\n\n");

    lv_span_set_text(lv_spangroup_add_span(spangroup), "dolor");
    lv_span_set_text(lv_spangroup_add_span(spangroup), "");
    lv_span_set_text(lv_spangroup_add_span(spangroup), "\nsit");

    /* carriage return is treated as equivalent to line feed */
    lv_span_set_text(lv_spangroup_add_span(spangroup), "\r");

    lv_span_set_text(lv_spangroup_add_span(spangroup), "amet,\n consectetur");
    lv_span_set_text(lv_spangroup_add_span(spangroup), " adipiscing");

    lv_span_set_text(lv_spangroup_add_span(spangroup), "\n");
    lv_span_set_text(lv_spangroup_add_span(spangroup), "");

    lv_span_set_text(lv_spangroup_add_span(spangroup), "\relit, sed\n");
    lv_span_set_text(lv_spangroup_add_span(spangroup), "do eiusmod");

    TEST_ASSERT_EQUAL_SCREENSHOT("widgets/span_06.png");
}

#if LV_USE_FREETYPE && __WORDSIZE == 64

void test_spangroup_chinese_break_line(void)
{
    lv_font_t * font = lv_freetype_font_create("src/test_files/fonts/noto/NotoSansSC-Regular.ttf",
                                               LV_FREETYPE_FONT_RENDER_MODE_BITMAP, 24, LV_FREETYPE_FONT_STYLE_NORMAL);

    if(!font) {
        LV_LOG_ERROR("freetype font create failed.");
        TEST_FAIL();
    }

    active_screen = lv_screen_active();
    spangroup = lv_spangroup_create(active_screen);
    lv_obj_set_size(spangroup, LV_PCT(100), LV_SIZE_CONTENT);

    lv_obj_set_style_text_font(spangroup, font, 0);
    lv_obj_set_style_border_width(spangroup, 2, 0);
    lv_obj_set_width(spangroup, 250);

    lv_span_t * span1 = lv_spangroup_add_span(spangroup);
    lv_span_set_text(span1, "八百标兵奔北坡");
    lv_span_t * span2 = lv_spangroup_add_span(spangroup);
    lv_span_set_text(span2, "炮兵并排北边跑");
    lv_style_set_text_color(&span2->style, lv_palette_main(LV_PALETTE_RED));
    lv_span_t * span3 = lv_spangroup_add_span(spangroup);
    lv_span_set_text(span3, "中英文测试。The quick brown fox jumps over a lazy dog. ");
    lv_style_set_text_color(&span3->style, lv_palette_main(LV_PALETTE_BLUE));
    lv_span_t * span4 = lv_spangroup_add_span(spangroup);
    lv_span_set_text(span4, "abcdefghijklmn中英文测试");
    lv_style_set_text_color(&span4->style, lv_palette_main(LV_PALETTE_GREEN));

#if LV_USE_TYPESETTING == LV_TYPESETTING_HARFBUZZ
    /* HarfBuzz doesn't use the hinted width of the glyphs */
    TEST_ASSERT_EQUAL_SCREENSHOT("widgets/span_07.hb.png");
#else
    TEST_ASSERT_EQUAL_SCREENSHOT("widgets/span_07.png");
#endif

    lv_obj_set_style_text_font(spangroup, LV_FONT_DEFAULT, 0);
    lv_freetype_font_delete(font);
}

#else

void test_spangroup_chinese_break_line(void)
{
}

#endif

void test_spangroup_style_text_letter_space(void)
{
    active_screen = lv_screen_active();
    spangroup = lv_spangroup_create(active_screen);

    lv_obj_set_style_outline_width(spangroup, 1, 0);
    lv_obj_set_style_text_letter_space(spangroup, 20, 0);

    lv_span_set_text(lv_spangroup_add_span(spangroup), "A");
    lv_span_set_text(lv_spangroup_add_span(spangroup), "B");
    lv_span_set_text(lv_spangroup_add_span(spangroup), "C");
    lv_span_set_text(lv_spangroup_add_span(spangroup), "D");
    lv_span_set_text(lv_spangroup_add_span(spangroup), "E");
    lv_span_set_text(lv_spangroup_add_span(spangroup), "F");

    TEST_ASSERT_EQUAL_SCREENSHOT("widgets/span_08.png");
}

#if LV_FONT_MONTSERRAT_24 && LV_FONT_MONTSERRAT_20
void test_spangroup_get_span_coords(void)
{
    /* Initialize the active screen and create a new span group */
    active_screen = lv_screen_active();
    spangroup = lv_spangroup_create(active_screen);

    lv_span_t * spans[5];
    const uint32_t span_count = sizeof(spans) / sizeof(spans[0]);

    /* Set styles and properties for the span group */
    lv_obj_set_style_outline_width(spangroup, 1, 0);
    lv_spangroup_set_indent(spangroup, 20);
    lv_obj_set_height(spangroup, LV_SIZE_CONTENT);
    lv_obj_set_width(spangroup, 300);
    lv_obj_set_style_pad_all(spangroup, 20, LV_PART_MAIN);

    /* Create spans and set their properties */
    spans[0] = lv_spangroup_add_span(spangroup);
    lv_span_set_text(spans[0], "China is a beautiful country.");
    lv_style_set_text_color(lv_span_get_style(spans[0]), lv_palette_main(LV_PALETTE_RED));
    lv_style_set_text_decor(lv_span_get_style(spans[0]), LV_TEXT_DECOR_UNDERLINE);
    lv_style_set_text_opa(lv_span_get_style(spans[0]), LV_OPA_50);

    spans[1] = lv_spangroup_add_span(spangroup);
    lv_span_set_text_static(spans[1], "good good study, day day up.");
    lv_style_set_text_font(lv_span_get_style(spans[1]), &lv_font_montserrat_24);
    lv_style_set_text_color(lv_span_get_style(spans[1]), lv_palette_main(LV_PALETTE_GREEN));

    spans[2] = lv_spangroup_add_span(spangroup);
    lv_span_set_text_static(spans[2], "LVGL is an open-source graphics library.");
    lv_style_set_text_color(lv_span_get_style(spans[2]), lv_palette_main(LV_PALETTE_BLUE));

    spans[3] = lv_spangroup_add_span(spangroup);
    lv_span_set_text_static(spans[3], "the boy no name.");
    lv_style_set_text_color(lv_span_get_style(spans[3]), lv_palette_main(LV_PALETTE_GREEN));
    lv_style_set_text_font(lv_span_get_style(spans[3]), &lv_font_montserrat_20);
    lv_style_set_text_decor(lv_span_get_style(spans[3]), LV_TEXT_DECOR_UNDERLINE);

    spans[4] = lv_spangroup_add_span(spangroup);
    lv_span_set_text(spans[4], "I have a dream that hope to come true.");
    lv_style_set_text_decor(lv_span_get_style(spans[4]), LV_TEXT_DECOR_STRIKETHROUGH);

    /* Refresh the span group mode and update layout */
    lv_spangroup_refresh(spangroup);
    lv_obj_update_layout(spangroup);

    /* Define expected coordinates for testing */
    const lv_span_coords_t test_coords[] = {
        {.heading = {.x1 = 40, .y1 = 20, .x2 = 280, .y2 = 20}, .middle = {.x1 = 40, .y1 = 20, .x2 = 241, .y2 = 36}, .trailing = {.x1 = 0, .y1 = 0, .x2 = 0, .y2 = 0}},
        {.heading = {.x1 = 241, .y1 = 20, .x2 = 280, .y2 = 36}, .middle = {.x1 = 20, .y1 = 36, .x2 = 280, .y2 = 63}, .trailing = {.x1 = 20, .y1 = 63, .x2 = 106, .y2 = 90}},
        {.heading = {.x1 = 106, .y1 = 63, .x2 = 280, .y2 = 90}, .middle = {.x1 = 20, .y1 = 90, .x2 = 280, .y2 = 90}, .trailing = {.x1 = 20, .y1 = 90, .x2 = 135, .y2 = 112}},
        {.heading = {.x1 = 135, .y1 = 90, .x2 = 280, .y2 = 112}, .middle = {.x1 = 20, .y1 = 112, .x2 = 280, .y2 = 112}, .trailing = {.x1 = 20, .y1 = 112, .x2 = 84, .y2 = 134}},
        {.heading = {.x1 = 84, .y1 = 112, .x2 = 280, .y2 = 134}, .middle = {.x1 = 20, .y1 = 134, .x2 = 280, .y2 = 134}, .trailing = {.x1 = 20, .y1 = 134, .x2 = 118, .y2 = 150}}
    };

    /* Define colors for visual testing */
    const lv_color_t colors[] = {
        lv_palette_main(LV_PALETTE_RED), lv_palette_main(LV_PALETTE_GREEN), lv_palette_main(LV_PALETTE_BLUE),
        lv_palette_main(LV_PALETTE_YELLOW), lv_palette_main(LV_PALETTE_PURPLE), lv_palette_main(LV_PALETTE_ORANGE),
        lv_palette_main(LV_PALETTE_INDIGO), lv_palette_main(LV_PALETTE_BROWN), lv_palette_main(LV_PALETTE_GREY),
        lv_palette_main(LV_PALETTE_PINK)
    };
    const uint32_t color_count = sizeof(colors) / sizeof(colors[0]);
    const lv_area_t area = spangroup->coords;

    /* Iterate through spans and validate coordinates */
    for(uint32_t i = 0; i < span_count; i++) {
        lv_span_coords_t coords = lv_spangroup_get_span_coords(spangroup, spans[i]);
        TEST_ASSERT_EQUAL_MEMORY(&coords.heading, &test_coords[i].heading, sizeof(lv_span_coords_t));

        /* Visual testing */
        const lv_color_t color = colors[i % color_count];

        /* Create and style heading object */
        lv_obj_t * obj_head = lv_obj_create(active_screen);
        lv_obj_remove_style_all(obj_head);
        lv_obj_set_pos(obj_head, coords.heading.x1 + area.x1, coords.heading.y1 + area.y1);
        lv_obj_set_size(obj_head, coords.heading.x2 - coords.heading.x1, coords.heading.y2 - coords.heading.y1);
        lv_obj_set_style_bg_color(obj_head, color, LV_PART_MAIN);
        lv_obj_set_style_bg_opa(obj_head, LV_OPA_50, LV_PART_MAIN);

        /* Create and style middle object */
        lv_obj_t * obj_middle = lv_obj_create(active_screen);
        lv_obj_remove_style_all(obj_middle);
        lv_obj_set_pos(obj_middle, coords.middle.x1 + area.x1, coords.middle.y1 + area.y1);
        lv_obj_set_size(obj_middle, coords.middle.x2 - coords.middle.x1, coords.middle.y2 - coords.middle.y1);
        lv_obj_set_style_bg_color(obj_middle, color, LV_PART_MAIN);
        lv_obj_set_style_bg_opa(obj_middle, LV_OPA_50, LV_PART_MAIN);

        /* Create and style trailing object */
        lv_obj_t * obj_trailing = lv_obj_create(active_screen);
        lv_obj_remove_style_all(obj_trailing);
        lv_obj_set_pos(obj_trailing, coords.trailing.x1 + area.x1, coords.trailing.y1 + area.y1);
        lv_obj_set_size(obj_trailing, coords.trailing.x2 - coords.trailing.x1, coords.trailing.y2 - coords.trailing.y1);
        lv_obj_set_style_bg_color(obj_trailing, color, LV_PART_MAIN);
        lv_obj_set_style_bg_opa(obj_trailing, LV_OPA_50, LV_PART_MAIN);
    }

    /* Validate the final screenshot */
    TEST_ASSERT_EQUAL_SCREENSHOT("widgets/span_09.png");
}
#endif

void test_spangroup_set_right_align_on_overflow(void)
{
    active_screen = lv_screen_active();
    spangroup = lv_spangroup_create(active_screen);

    lv_obj_set_style_outline_width(spangroup, 1, 0);

    lv_obj_set_width(spangroup, 180);
    lv_obj_set_height(spangroup, 30);

    lv_obj_set_style_text_align(spangroup, LV_TEXT_ALIGN_RIGHT, LV_PART_MAIN);

    lv_span_t * span = lv_spangroup_add_span(spangroup);
    lv_span_set_text_static(span, "China is a beautiful country.");
    lv_spangroup_set_overflow(spangroup, LV_SPAN_OVERFLOW_ELLIPSIS);

    TEST_ASSERT_EQUAL_SCREENSHOT("widgets/span_10.png");
}

void test_spangroup_rtl_mode_set_default_align(void)
{
    const char * message = "مرحبا بكم في LVGL.";

    active_screen = lv_screen_active();
    spangroup = lv_spangroup_create(active_screen);

    lv_obj_set_style_outline_width(spangroup, 1, 0);
    lv_obj_set_style_text_font(spangroup, &lv_font_dejavu_16_persian_hebrew, 0);
    lv_obj_set_style_base_dir(spangroup, LV_BASE_DIR_RTL, 0);
    lv_obj_set_size(spangroup, 300, lv_font_dejavu_16_persian_hebrew.line_height);

    lv_span_t * span = lv_spangroup_add_span(spangroup);
    lv_span_set_text_static(span, message);

    TEST_ASSERT_EQUAL_SCREENSHOT("widgets/span_11.png");
}

void test_spangroup_rtl_mode_set_left_align(void)
{
    const char * message = "مرحبا بكم في LVGL.";

    active_screen = lv_screen_active();
    spangroup = lv_spangroup_create(active_screen);

    lv_obj_set_style_outline_width(spangroup, 1, 0);
    lv_obj_set_style_text_font(spangroup, &lv_font_dejavu_16_persian_hebrew, 0);
    lv_obj_set_style_base_dir(spangroup, LV_BASE_DIR_RTL, 0);
    lv_obj_set_size(spangroup, 300, lv_font_dejavu_16_persian_hebrew.line_height);
    lv_obj_set_style_text_align(spangroup, LV_TEXT_ALIGN_LEFT, LV_PART_MAIN);

    lv_span_t * span = lv_spangroup_add_span(spangroup);
    lv_span_set_text_static(span, message);

    TEST_ASSERT_EQUAL_SCREENSHOT("widgets/span_12.png");
}

void test_spangroup_rtl_mode_set_center_align(void)
{
    const char * message = "مرحبا بكم في LVGL.";

    active_screen = lv_screen_active();
    spangroup = lv_spangroup_create(active_screen);

    lv_obj_set_style_outline_width(spangroup, 1, 0);
    lv_obj_set_style_text_font(spangroup, &lv_font_dejavu_16_persian_hebrew, 0);
    lv_obj_set_style_base_dir(spangroup, LV_BASE_DIR_RTL, 0);
    lv_obj_set_size(spangroup, 300, lv_font_dejavu_16_persian_hebrew.line_height);
    lv_obj_set_style_text_align(spangroup, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN);

    lv_span_t * span = lv_spangroup_add_span(spangroup);
    lv_span_set_text_static(span, message);

    TEST_ASSERT_EQUAL_SCREENSHOT("widgets/span_13.png");
}

void test_spangroup_set_line_space(void)
{
    const char * test_text =
        "啊啊啊啊啊啊宝宝你是一个香香软软甜甜糯糯蜂蜜奶油甜甜腻腻酥酥脆脆滑滑嫩嫩绵绵密密弹弹润润丝丝滑滑蓬蓬松松香香甜甜油油润润细细软软密密实实润润甜甜酥酥软软嫩嫩滑滑松松软软甜甜蜜蜜细细绵绵香香浓浓弹弹嫩嫩香香甜甜酸酸甜甜辣辣爽爽咸咸鲜鲜苦苦甘甘滑滑嫩嫩酥酥脆脆软软绵绵弹弹润润油油腻腻清清爽爽浓浓醇醇淡淡幽幽热热乎乎冰冰凉凉黏黏糊糊爽爽脆脆鲜鲜嫩嫩辣辣麻苦苦辣辣酱油醋橄榄油菜籽油葵花籽油鱼虾蟹龙虾贝类牛肉羊肉猪肉鸡肉鸭肉鹅肉火鸡肉香肠火腿培根肉丸汉堡热狗披萨寿司拉面咖喱炖肉烤肉烤鱼烤鸡沙拉汤粥芒果柠檬柚子百香果茼蒿芥蓝芹菜荠菜苋菜意式烤蔬菜配香草酱和橄榄油鲜美多汁香脆可口滑嫩浓郁醇厚甘甜爽口香辣酸甜苦辣咸香酥软糯滑爽劲道鲜美清香扑鼻诱人色泽鲜艳香气扑鼻口感丰富层次分明风味独特香气四溢回味无穷色香味俱佳口感细腻肉质鲜嫩色泽金黄外酥里嫩香气浓郁味道鲜美口感滑嫩味道醇厚味道独特风味独特香气诱人口感鲜美味道浓郁口感丰富味道鲜美味道醇厚味道独特香气扑鼻口感细腻肉质鲜嫩色泽金黄外酥里嫩香气浓郁味道鲜美口感滑嫩味道醇厚味道独特风味独特香气诱人口感鲜美味道浓郁口感丰富味道鲜美味道醇厚味道独特香气扑鼻的小蛋糕";

    lv_font_t * font = lv_freetype_font_create("src/test_files/fonts/noto/NotoSansSC-Regular.ttf",
                                               LV_FREETYPE_FONT_RENDER_MODE_BITMAP, 16, LV_FREETYPE_FONT_STYLE_NORMAL);

    if(!font) {
        LV_LOG_ERROR("freetype font create failed.");
        TEST_FAIL();
    }


    active_screen = lv_screen_active();
    spangroup = lv_spangroup_create(active_screen);
    lv_obj_set_y(spangroup, -26);
    lv_obj_set_size(spangroup, 300, LV_SIZE_CONTENT);
    lv_obj_set_style_border_width(spangroup, 2, 0);
    lv_obj_set_style_text_line_space(spangroup, 2, 0);
    lv_obj_set_style_text_font(spangroup, font, 0);

    lv_span_t * span = lv_spangroup_add_span(spangroup);
    lv_span_set_text(span, test_text);

    TEST_ASSERT_EQUAL_SCREENSHOT("widgets/span_14.png");

    lv_obj_set_style_text_font(spangroup, LV_FONT_DEFAULT, 0);
    lv_freetype_font_delete(font);
}

void test_spangroup_less_letter_overflow(void)
{
    active_screen = lv_screen_active();
    spangroup = lv_spangroup_create(active_screen);

    lv_obj_set_style_outline_width(spangroup, 1, 0);

    lv_obj_set_width(spangroup, 25);
    lv_obj_set_height(spangroup, 20);

    lv_span_t * span = lv_spangroup_add_span(spangroup);
    lv_span_set_text_static(span, "less");
    lv_spangroup_set_overflow(spangroup, LV_SPAN_OVERFLOW_ELLIPSIS);

    TEST_ASSERT_EQUAL_SCREENSHOT("widgets/span_15.png");
}

void test_span_properties(void)
{
#if LV_USE_OBJ_PROPERTY
    lv_obj_t * obj = lv_spangroup_create(lv_screen_active());

    lv_property_t prop = { };

    /* Test OVERFLOW property */
    prop.id = LV_PROPERTY_SPAN_OVERFLOW;
    prop.num = LV_SPAN_OVERFLOW_ELLIPSIS;
    TEST_ASSERT_TRUE(lv_obj_set_property(obj, &prop) == LV_RESULT_OK);
    TEST_ASSERT_EQUAL_INT(LV_SPAN_OVERFLOW_ELLIPSIS, lv_obj_get_property(obj, LV_PROPERTY_SPAN_OVERFLOW).num);

    /* Test INDENT property */
    prop.id = LV_PROPERTY_SPAN_INDENT;
    prop.num = 20;
    TEST_ASSERT_TRUE(lv_obj_set_property(obj, &prop) == LV_RESULT_OK);
    TEST_ASSERT_EQUAL_INT(20, lv_obj_get_property(obj, LV_PROPERTY_SPAN_INDENT).num);

    /* Test MAX_LINES property */
    prop.id = LV_PROPERTY_SPAN_MAX_LINES;
    prop.num = 3;
    TEST_ASSERT_TRUE(lv_obj_set_property(obj, &prop) == LV_RESULT_OK);
    TEST_ASSERT_EQUAL_INT(3, lv_obj_get_property(obj, LV_PROPERTY_SPAN_MAX_LINES).num);

    lv_obj_delete(obj);
#endif
}

/*
 * Ellipsis should not appear when all text fits horizontally but max-height is smaller than font line_height.
 */
#if LV_USE_FREETYPE && __WORDSIZE == 64

void test_spangroup_ellipsis_not_shown_when_text_fits(void)
{
    lv_font_t * font = lv_freetype_font_create("src/test_files/fonts/noto/NotoSansSC-Regular.ttf",
                                               LV_FREETYPE_FONT_RENDER_MODE_BITMAP, 24, LV_FREETYPE_FONT_STYLE_NORMAL);
    if(!font) {
        LV_LOG_ERROR("freetype font create failed.");
        TEST_FAIL();
    }

    int32_t font_h = lv_font_get_line_height(font);
    int32_t constrained_h = font_h - 2;  /* ensure max-height < line_height */

    active_screen = lv_screen_active();

    /* Case 1: width = text width, text fits — no ellipsis expected */
    lv_obj_t * spangroup1 = lv_spangroup_create(active_screen);
    lv_obj_set_style_text_font(spangroup1, font, 0);
    lv_obj_set_style_outline_width(spangroup1, 1, 0);
    lv_spangroup_set_overflow(spangroup1, LV_SPAN_OVERFLOW_ELLIPSIS);
    lv_obj_set_height(spangroup1, LV_SIZE_CONTENT);

    lv_span_t * span1 = lv_spangroup_add_span(spangroup1);
    lv_span_set_text(span1, "消息免打扰");

    /* Set width to exactly fit the text, like CSS width: fit-content */
    uint32_t text_w1 = lv_spangroup_get_expand_width(spangroup1, UINT32_MAX);
    lv_obj_set_width(spangroup1, text_w1);
    lv_obj_set_style_max_height(spangroup1, constrained_h, 0);

    /* Case 2: text overflows width — ellipsis expected */
    lv_obj_t * spangroup2 = lv_spangroup_create(active_screen);
    lv_obj_set_style_text_font(spangroup2, font, 0);
    lv_obj_set_style_outline_width(spangroup2, 1, 0);
    lv_spangroup_set_overflow(spangroup2, LV_SPAN_OVERFLOW_ELLIPSIS);
    lv_obj_set_height(spangroup2, LV_SIZE_CONTENT);

    lv_obj_set_y(spangroup2, 40);
    lv_obj_set_width(spangroup2, 250);
    lv_obj_set_style_max_height(spangroup2, constrained_h, 0);

    lv_span_t * span2 = lv_spangroup_add_span(spangroup2);
    lv_span_set_text(span2, "这是一段很长的中文文字用来测试文本溢出省略号的显示效果");

#if LV_USE_TYPESETTING == LV_TYPESETTING_HARFBUZZ
    /* HarfBuzz doesn't round the width of each dot */
    TEST_ASSERT_EQUAL_SCREENSHOT("widgets/span_16.hb.png");
#else
    TEST_ASSERT_EQUAL_SCREENSHOT("widgets/span_16.png");
#endif

    lv_obj_set_style_text_font(spangroup1, LV_FONT_DEFAULT, 0);
    lv_obj_set_style_text_font(spangroup2, LV_FONT_DEFAULT, 0);
    lv_freetype_font_delete(font);
}

#else

void test_spangroup_ellipsis_not_shown_when_text_fits(void)
{
}

#endif


/* Text wraps to 3+ lines, max-height fits 2 — ellipsis on last visible line */
void test_spangroup_ellipsis_multiline_truncated(void)
{
    active_screen = lv_screen_active();
    spangroup = lv_spangroup_create(active_screen);

    int32_t line_h = lv_font_get_line_height(LV_FONT_DEFAULT);

    lv_obj_set_style_outline_width(spangroup, 1, 0);
    lv_obj_set_size(spangroup, 100, LV_SIZE_CONTENT);
    lv_obj_set_style_max_height(spangroup, line_h * 2, 0);
    lv_spangroup_set_overflow(spangroup, LV_SPAN_OVERFLOW_ELLIPSIS);

    lv_span_t * span = lv_spangroup_add_span(spangroup);
    lv_span_set_text(span, "This text is long enough to wrap into three or more lines in a 100px container");

    TEST_ASSERT_EQUAL_SCREENSHOT("widgets/span_17.png");
}

/**
 * Issue #10493: white space hangs only where the line actually breaks. A space
 * which ends a span in the middle of a line is really used, so the next span
 * has to start after it. The typesetting cannot see the next span, so
 * it only lets the space hang when the line was broken by wrapping.
 */
void test_spangroup_keeps_the_space_which_ends_a_span(void)
{
    active_screen = lv_screen_active();

    /*Wide enough that both spans land on the same line*/
    lv_obj_t * with_space = lv_spangroup_create(active_screen);
    lv_obj_set_width(with_space, 400);
    lv_obj_set_height(with_space, LV_SIZE_CONTENT);
    lv_span_set_text(lv_spangroup_add_span(with_space), "The quick brown fox. ");
    lv_span_t * tail_after_space = lv_spangroup_add_span(with_space);
    lv_span_set_text(tail_after_space, "abcdefghijklmn");
    lv_spangroup_refresh(with_space);

    lv_obj_t * without_space = lv_spangroup_create(active_screen);
    lv_obj_set_width(without_space, 400);
    lv_obj_set_height(without_space, LV_SIZE_CONTENT);
    lv_span_set_text(lv_spangroup_add_span(without_space), "The quick brown fox.");
    lv_span_t * tail_no_space = lv_spangroup_add_span(without_space);
    lv_span_set_text(tail_no_space, "abcdefghijklmn");
    lv_spangroup_refresh(without_space);

    lv_obj_update_layout(active_screen);

    const int32_t after_space = lv_spangroup_get_span_coords(with_space, tail_after_space).heading.x1;
    const int32_t no_space = lv_spangroup_get_span_coords(without_space, tail_no_space).heading.x1;

    /*The two spans must not run together: the second one starts one space later*/
    const lv_font_t * font = lv_obj_get_style_text_font(with_space, LV_PART_MAIN);
    const int32_t space_w = lv_font_get_glyph_width(font, ' ', 'a');
    TEST_ASSERT_EQUAL(no_space + space_w, after_space);

    lv_obj_delete(with_space);
    lv_obj_delete(without_space);
}

void test_spangroup_should_keep_the_original_arabic_text(void)
{
    static const char * text = "مرحبا بكم";

    active_screen = lv_screen_active();
    lv_obj_t * group = lv_spangroup_create(active_screen);
    lv_obj_set_style_text_font(group, &lv_font_dejavu_16_persian_hebrew, 0);

    lv_span_t * span = lv_spangroup_add_span(group);
    lv_span_set_text(span, text);
    TEST_ASSERT_EQUAL_STRING(text, lv_span_get_text(span));

    /*The characters are joined when the text is measured, the same way as in a label*/
    lv_obj_t * label = lv_label_create(active_screen);
    lv_obj_set_style_text_font(label, &lv_font_dejavu_16_persian_hebrew, 0);
    lv_label_set_text(label, text);
    lv_obj_update_layout(active_screen);
    TEST_ASSERT_EQUAL_UINT32(lv_obj_get_content_width(label), lv_spangroup_get_expand_width(group, 0));

    lv_span_set_text_static(span, text);
    TEST_ASSERT_EQUAL_PTR(text, lv_span_get_text(span));
}

#if LV_TYPESETTING_HAS_BIDI

/*Tell whether the span group looks the same with AUTO and with `base_dir`*/
static bool auto_looks_like(lv_obj_t * group, lv_base_dir_t base_dir)
{
    lv_obj_set_style_base_dir(group, LV_BASE_DIR_AUTO, 0);
    lv_draw_buf_t * auto_buf = lv_snapshot_take(group, LV_COLOR_FORMAT_ARGB8888);
    lv_obj_set_style_base_dir(group, base_dir, 0);
    lv_draw_buf_t * expected_buf = lv_snapshot_take(group, LV_COLOR_FORMAT_ARGB8888);
    TEST_ASSERT_NOT_NULL(auto_buf);
    TEST_ASSERT_NOT_NULL(expected_buf);

    lv_draw_buf_mapping_t auto_map;
    lv_draw_buf_mapping_t expected_map;
    TEST_ASSERT_EQUAL(LV_RESULT_OK, lv_draw_buf_map(auto_buf, NULL, LV_DRAW_BUF_ACCESS_READ, &auto_map));
    TEST_ASSERT_EQUAL(LV_RESULT_OK, lv_draw_buf_map(expected_buf, NULL, LV_DRAW_BUF_ACCESS_READ, &expected_map));

    bool same = true;
    uint32_t y;
    for(y = 0; y < auto_buf->header.h && same; y++) {
        same = lv_memcmp(&auto_map.data[y * auto_map.stride], &expected_map.data[y * expected_map.stride],
                         auto_buf->header.w * 4) == 0;
    }

    lv_draw_buf_unmap(&auto_map);
    lv_draw_buf_unmap(&expected_map);
    lv_draw_buf_destroy(auto_buf);
    lv_draw_buf_destroy(expected_buf);
    return same;
}

#endif /*LV_TYPESETTING_HAS_BIDI*/

void test_spangroup_first_letter_chooses_the_direction(void)
{
#if LV_TYPESETTING_HAS_BIDI
    active_screen = lv_screen_active();
    lv_obj_t * group = lv_spangroup_create(active_screen);
    lv_obj_set_style_text_font(group, &lv_font_dejavu_16_persian_hebrew, 0);
    lv_obj_set_width(group, 300);

    lv_span_t * first = lv_spangroup_add_span(group);
    lv_span_t * second = lv_spangroup_add_span(group);

    lv_span_set_text(first, "abc ");
    lv_span_set_text(second, "שלום");
    TEST_ASSERT_TRUE(auto_looks_like(group, LV_BASE_DIR_LTR));
    TEST_ASSERT_FALSE(auto_looks_like(group, LV_BASE_DIR_RTL));

    /*There are no letters in the first span*/
    lv_span_set_text(first, "12. ");
    TEST_ASSERT_TRUE(auto_looks_like(group, LV_BASE_DIR_RTL));
    TEST_ASSERT_FALSE(auto_looks_like(group, LV_BASE_DIR_LTR));
#endif
}

#endif
