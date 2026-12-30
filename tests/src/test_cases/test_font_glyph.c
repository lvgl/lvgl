/**
 * @file test_font_glyph.c
 *
 * Tests of looking up a glyph, and getting its box and bitmap with its ID
 */

#if LV_BUILD_TEST
#include "../lvgl.h"
#include "../../lvgl_private.h"

#include "unity/unity.h"

LV_IMAGE_DECLARE(emoji_F617);

static char imgfont_path[64];

void setUp(void)
{
}

void tearDown(void)
{
    lv_obj_clean(lv_screen_active());
}

/*Get the glyph like the draw units do, and check that some pixels are drawn*/
static void check_a8_glyph(const lv_font_t * font, uint32_t character)
{
    lv_font_character_glyph_t glyph;
    TEST_ASSERT_TRUE(lv_font_get_character_glyph(font, &glyph, character, '\0'));
    TEST_ASSERT_EQUAL_PTR(font, glyph.resolved_font);
    TEST_ASSERT_GREATER_THAN(0, glyph.adv_w);
    TEST_ASSERT_NOT_EQUAL(LV_FONT_GLYPH_ID_NONE, glyph.glyph_id);

    lv_font_glyph_box_t box;
    lv_font_get_glyph_box(font, glyph.glyph_id, &box);
    TEST_ASSERT_GREATER_THAN(0, box.box_w);
    TEST_ASSERT_GREATER_THAN(0, box.box_h);
    TEST_ASSERT_NOT_EQUAL(LV_FONT_GLYPH_FORMAT_NONE, box.format);

    const lv_draw_buf_interface_t * ifc = lv_draw_buf_get_cpu_interface();
    lv_draw_buf_t * draw_buf = lv_draw_buf_create_glyph(ifc, box.box_w, box.box_h, LV_COLOR_FORMAT_A8);
    TEST_ASSERT_NOT_NULL(draw_buf);

    lv_font_bitmap_dsc_t bitmap_dsc = {0};
    bitmap_dsc.draw_buf = draw_buf;
    lv_draw_buf_t * bitmap = (lv_draw_buf_t *)lv_font_get_glyph_bitmap(font, glyph.glyph_id, &bitmap_dsc, ifc);
    TEST_ASSERT_NOT_NULL(bitmap);

    lv_draw_buf_mapping_t mapping;
    TEST_ASSERT_EQUAL(LV_RESULT_OK, lv_draw_buf_map(bitmap, NULL, LV_DRAW_BUF_ACCESS_READ, &mapping));
    uint32_t sum = 0;
    for(uint32_t y = 0; y < box.box_h; y++) {
        const uint8_t * row = (const uint8_t *)mapping.data + y * mapping.stride;
        for(uint32_t x = 0; x < box.box_w; x++) sum += row[x];
    }
    lv_draw_buf_unmap(&mapping);
    TEST_ASSERT_GREATER_THAN(0, sum);

    lv_font_glyph_release_draw_data(font, &bitmap_dsc);
    TEST_ASSERT_NULL(bitmap_dsc.cache_entry);
    lv_draw_buf_destroy(draw_buf);
}

/*All the letters that are missing from the font share a glyph,
 *so the box must depend on the glyph and not on the letter*/
static void check_missing_glyph(const lv_font_t * font)
{
    lv_font_character_glyph_t missing_1;
    lv_font_character_glyph_t missing_2;
    lv_font_get_character_glyph(font, &missing_1, 0xF8F0, '\0');
    lv_font_get_character_glyph(font, &missing_2, 0xF8F1, '\0');
    TEST_ASSERT_EQUAL_PTR(missing_1.resolved_font, missing_2.resolved_font);
    TEST_ASSERT_EQUAL_UINT32(missing_1.glyph_id, missing_2.glyph_id);
    TEST_ASSERT_EQUAL(missing_1.adv_w, missing_2.adv_w);
}

void test_font_glyph_fmt_txt(void)
{
    check_a8_glyph(&lv_font_montserrat_14, 'A');
    check_a8_glyph(&lv_font_montserrat_14, 'g');
    check_missing_glyph(&lv_font_montserrat_14);

    /*The ID is the index in `glyph_dsc`*/
    lv_font_character_glyph_t glyph;
    TEST_ASSERT_TRUE(lv_font_get_character_glyph(&lv_font_montserrat_14, &glyph, 'g', '\0'));
    lv_font_glyph_box_t box;
    lv_font_get_glyph_box(&lv_font_montserrat_14, glyph.glyph_id, &box);
    const lv_font_fmt_txt_dsc_t * font_dsc = lv_font_montserrat_14.dsc;
    const lv_font_fmt_txt_glyph_dsc_t * expected = &font_dsc->glyph_dsc[glyph.glyph_id];
    TEST_ASSERT_EQUAL(expected->box_w, box.box_w);
    TEST_ASSERT_EQUAL(expected->box_h, box.box_h);
    TEST_ASSERT_EQUAL(expected->ofs_x, box.ofs_x);
    TEST_ASSERT_EQUAL(expected->ofs_y, box.ofs_y);
}

void test_font_glyph_raw_bitmap(void)
{
    const lv_font_t * font = &lv_font_montserrat_14;
    const lv_font_fmt_txt_dsc_t * font_dsc = font->dsc;
    lv_font_character_glyph_t glyph;
    TEST_ASSERT_TRUE(lv_font_get_character_glyph(font, &glyph, 'g', '\0'));
    const uint8_t * expected = &font_dsc->glyph_bitmap[font_dsc->glyph_dsc[glyph.glyph_id].bitmap_index];

    /*It's returned as it is stored, so no buffer is needed*/
    lv_font_bitmap_dsc_t bitmap_dsc = {0};
    bitmap_dsc.raw = true;
    TEST_ASSERT_EQUAL_PTR(expected, lv_font_get_glyph_bitmap(font, glyph.glyph_id, &bitmap_dsc,
                                                             lv_draw_buf_get_cpu_interface()));
    TEST_ASSERT_NULL(bitmap_dsc.cache_entry);
    lv_font_glyph_release_draw_data(font, &bitmap_dsc);

    if(lv_font_has_static_bitmap(font)) {
        TEST_ASSERT_EQUAL_PTR(expected, lv_font_get_glyph_static_bitmap(font, glyph.glyph_id));
    }
}

void test_font_glyph_tiny_ttf(void)
{
#if LV_USE_TINY_TTF
    extern const uint8_t test_ubuntu_font[];
    extern size_t test_ubuntu_font_size;
    const size_t cache_sizes[] = {0, 1, 128};
    for(uint32_t i = 0; i < sizeof(cache_sizes) / sizeof(cache_sizes[0]); i++) {
        lv_font_t * font = lv_tiny_ttf_create_data_ex(test_ubuntu_font, test_ubuntu_font_size, 30,
                                                      LV_FONT_KERNING_NORMAL, cache_sizes[i]);
        TEST_ASSERT_NOT_NULL(font);
        check_a8_glyph(font, 'A');
        check_a8_glyph(font, 'g');
        check_a8_glyph(font, 'A');
        check_missing_glyph(font);
        lv_tiny_ttf_destroy(font);
    }
#else
    TEST_IGNORE();
#endif
}

void test_font_glyph_freetype(void)
{
#if LV_USE_FREETYPE
    const char * path = "./src/test_files/fonts/noto/NotoSansSC-Regular.ttf";
    lv_font_t * font = lv_freetype_font_create(path, LV_FREETYPE_FONT_RENDER_MODE_BITMAP, 24,
                                               LV_FREETYPE_FONT_STYLE_NORMAL);
    lv_font_t * font_big = lv_freetype_font_create(path, LV_FREETYPE_FONT_RENDER_MODE_BITMAP, 48,
                                                   LV_FREETYPE_FONT_STYLE_NORMAL);
    TEST_ASSERT_NOT_NULL(font);
    TEST_ASSERT_NOT_NULL(font_big);
    check_a8_glyph(font, 'A');
    check_a8_glyph(font, 0x4E2D);
    check_a8_glyph(font, 'A');
    check_missing_glyph(font);

    /*The glyph index doesn't depend on the size but the box does*/
    lv_font_character_glyph_t glyph;
    lv_font_character_glyph_t glyph_big;
    TEST_ASSERT_TRUE(lv_font_get_character_glyph(font, &glyph, 'A', '\0'));
    TEST_ASSERT_TRUE(lv_font_get_character_glyph(font_big, &glyph_big, 'A', '\0'));
    TEST_ASSERT_EQUAL_UINT32(glyph.glyph_id, glyph_big.glyph_id);

    lv_font_glyph_box_t box;
    lv_font_glyph_box_t box_big;
    lv_font_get_glyph_box(font, glyph.glyph_id, &box);
    lv_font_get_glyph_box(font_big, glyph.glyph_id, &box_big);
    TEST_ASSERT_GREATER_THAN(box.box_h, box_big.box_h);

    lv_freetype_font_delete(font);
    lv_freetype_font_delete(font_big);
#else
    TEST_IGNORE();
#endif
}

void test_font_glyph_control_character_has_no_glyph(void)
{
#if LV_USE_FREETYPE
    lv_font_t * font = lv_freetype_font_create("./src/test_files/fonts/noto/NotoSansSC-Regular.ttf",
                                               LV_FREETYPE_FONT_RENDER_MODE_BITMAP, 24,
                                               LV_FREETYPE_FONT_STYLE_NORMAL);
    TEST_ASSERT_NOT_NULL(font);

    lv_font_character_glyph_t glyph;
    TEST_ASSERT_TRUE(lv_font_get_character_glyph(font, &glyph, '\n', '\0'));
    TEST_ASSERT_EQUAL_UINT32(LV_FONT_GLYPH_ID_NONE, glyph.glyph_id);
    TEST_ASSERT_EQUAL(0, glyph.adv_w);

    lv_font_glyph_box_t box;
    lv_memset(&box, 0xAA, sizeof(box));
    lv_font_get_glyph_box(font, glyph.glyph_id, &box);
    TEST_ASSERT_EQUAL(0, box.box_w);
    TEST_ASSERT_EQUAL(0, box.box_h);
    lv_font_bitmap_dsc_t bitmap_dsc = {0};
    TEST_ASSERT_NULL(lv_font_get_glyph_bitmap(font, glyph.glyph_id, &bitmap_dsc, lv_draw_buf_get_cpu_interface()));

    lv_freetype_font_delete(font);
#else
    TEST_IGNORE();
#endif
}

void test_font_glyph_missing_from_all_fonts(void)
{
    /*Montserrat has no fallback*/
    lv_font_character_glyph_t glyph;
    TEST_ASSERT_FALSE(lv_font_get_character_glyph(&lv_font_montserrat_14, &glyph, 0x4E2D, '\0'));
    TEST_ASSERT_NULL(glyph.resolved_font);
    TEST_ASSERT_EQUAL_UINT32(LV_FONT_GLYPH_ID_NONE, glyph.glyph_id);
}

static const void * imgfont_path_cb(const lv_font_t * font, uint32_t unicode, uint32_t unicode_next,
                                    int32_t * offset_y, void * user_data)
{
    LV_UNUSED(font);
    LV_UNUSED(unicode_next);
    LV_UNUSED(user_data);

    if(unicode == 0xF617) return &emoji_F617;
    if(unicode == 0xF618) {
        *offset_y = 5;
        return &emoji_F617;
    }
    if(unicode == 0xF600) {
        /*The same buffer is used for every path*/
        lv_strcpy(imgfont_path, "A:src/test_assets/test_img_emoji_F600.png");
        return imgfont_path;
    }
    return NULL;
}

void test_font_glyph_imgfont(void)
{
#if LV_USE_IMGFONT
    lv_font_t * font = lv_imgfont_create(80, imgfont_path_cb, NULL);
    TEST_ASSERT_NOT_NULL(font);

    lv_font_character_glyph_t variable;
    lv_font_character_glyph_t variable_again;
    lv_font_character_glyph_t variable_with_offset;
    lv_font_character_glyph_t file;
    TEST_ASSERT_TRUE(lv_font_get_character_glyph(font, &variable, 0xF617, '\0'));
    TEST_ASSERT_TRUE(lv_font_get_character_glyph(font, &variable_with_offset, 0xF618, '\0'));
    TEST_ASSERT_TRUE(lv_font_get_character_glyph(font, &file, 0xF600, '\0'));
    TEST_ASSERT_TRUE(lv_font_get_character_glyph(font, &variable_again, 0xF617, '\0'));

    /*An image gets one ID, no matter how many times it is used*/
    TEST_ASSERT_EQUAL_UINT32(variable.glyph_id, variable_again.glyph_id);
    TEST_ASSERT_NOT_EQUAL(variable.glyph_id, file.glyph_id);
    TEST_ASSERT_NOT_EQUAL(variable.glyph_id, variable_with_offset.glyph_id);

    /*The font has to keep the path as the callback can overwrite it*/
    lv_strcpy(imgfont_path, "overwritten");

    const lv_draw_buf_interface_t * ifc = lv_draw_buf_get_cpu_interface();
    lv_font_bitmap_dsc_t bitmap_dsc = {0};
    lv_font_glyph_box_t box;
    lv_font_get_glyph_box(font, file.glyph_id, &box);
    TEST_ASSERT_EQUAL(LV_FONT_GLYPH_FORMAT_IMAGE, box.format);
    TEST_ASSERT_GREATER_THAN(0, box.box_w);
    TEST_ASSERT_EQUAL_STRING("A:src/test_assets/test_img_emoji_F600.png",
                             lv_font_get_glyph_bitmap(font, file.glyph_id, &bitmap_dsc, ifc));

    lv_font_get_glyph_box(font, variable.glyph_id, &box);
    TEST_ASSERT_EQUAL(emoji_F617.header.w, box.box_w);
    TEST_ASSERT_EQUAL(emoji_F617.header.h, box.box_h);
    TEST_ASSERT_EQUAL_PTR(&emoji_F617, lv_font_get_glyph_bitmap(font, variable.glyph_id, &bitmap_dsc, ifc));

    lv_font_glyph_box_t box_with_offset;
    lv_font_get_glyph_box(font, variable_with_offset.glyph_id, &box_with_offset);
    TEST_ASSERT_NOT_EQUAL(box.ofs_y, box_with_offset.ofs_y);

    lv_imgfont_destroy(font);
#else
    TEST_IGNORE();
#endif
}

#endif /*LV_BUILD_TEST*/
