#if LV_BUILD_TEST
#include "../lvgl.h"

#include "unity/unity.h"

static const lv_font_t * font;
static lv_font_character_glyph_t character_glyph;

void setUp(void)
{
    font = &lv_font_montserrat_14;
    lv_font_get_character_glyph(font, &character_glyph, 'A', '\0');
}

void tearDown(void)
{
}

void test_font_args_get_character_glyph(void)
{
    const lv_font_character_glyph_t original = character_glyph;
    TEST_ASSERT_FALSE(lv_font_get_character_glyph(NULL, &character_glyph, 'B', '\0'));
    TEST_ASSERT_EQUAL_MEMORY(&original, &character_glyph, sizeof(original));

    TEST_ASSERT_FALSE(lv_font_get_character_glyph(font, NULL, 'B', '\0'));
}

void test_font_args_get_glyph_box(void)
{
    lv_font_glyph_box_t box;
    lv_font_get_glyph_box(font, character_glyph.glyph_id, &box);
    const lv_font_glyph_box_t original = box;
    lv_font_get_glyph_box(NULL, character_glyph.glyph_id, &box);
    TEST_ASSERT_EQUAL_MEMORY(&original, &box, sizeof(original));

    lv_font_get_glyph_box(font, character_glyph.glyph_id, NULL);
}

void test_font_args_get_glyph_bitmap(void)
{
    const lv_draw_buf_interface_t * ifc = lv_draw_buf_get_cpu_interface();
    lv_font_bitmap_dsc_t bitmap_dsc = {0};
    TEST_ASSERT_NULL(lv_font_get_glyph_bitmap(NULL, character_glyph.glyph_id, &bitmap_dsc, ifc));
    TEST_ASSERT_NULL(lv_font_get_glyph_bitmap(font, character_glyph.glyph_id, NULL, ifc));
    TEST_ASSERT_NULL(lv_font_get_glyph_bitmap(font, character_glyph.glyph_id, &bitmap_dsc, NULL));
}

void test_font_args_get_glyph_static_bitmap(void)
{
    TEST_ASSERT_NULL(lv_font_get_glyph_static_bitmap(NULL, character_glyph.glyph_id));
}

void test_font_args_release_draw_data(void)
{
    lv_font_bitmap_dsc_t bitmap_dsc = {0};
    const lv_font_bitmap_dsc_t original = bitmap_dsc;
    lv_font_glyph_release_draw_data(NULL, &bitmap_dsc);
    TEST_ASSERT_EQUAL_MEMORY(&original, &bitmap_dsc, sizeof(original));

    lv_font_glyph_release_draw_data(font, NULL);
}

void test_font_args_ttf_src_init(void)
{
    lv_font_ttf_src_init(NULL);
}

#endif /*LV_BUILD_TEST*/
