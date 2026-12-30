/**
 * @file test_typesetting_harfbuzz.c
 *
 * Tests of the HarfBuzz typesetting engine.
 * The expected glyph IDs and positions were got by calling HarfBuzz directly, without LVGL.
 */

#if LV_BUILD_TEST
#include "../lvgl.h"
#include "../../lvgl_private.h"
#if LV_USE_TYPESETTING == LV_TYPESETTING_HARFBUZZ
    #include "../../src/typesetting/lv_typesetting_harfbuzz_private.h"
#endif

#include "unity/unity.h"

#define FONT_DIR    "src/test_files/fonts/"
#define FONT_SIZE   32

static lv_typesetting_attributes_t attributes;

void setUp(void)
{
    lv_typesetting_attributes_init(&attributes);
}

void tearDown(void)
{
    lv_obj_clean(lv_screen_active());
}

#if LV_USE_TYPESETTING == LV_TYPESETTING_HARFBUZZ

typedef struct {
    uint32_t glyph_id;
    uint32_t text_index;
    int32_t adv_w;
} expected_glyph_t;

/** Check the first line of a text*/
static void check_glyphs(const char * text, const lv_font_t * font, const expected_glyph_t * expected, uint32_t cnt)
{
    lv_typesetting_shape_state_t ts;
    lv_typesetting_line_t line;
    lv_typesetting_shape_begin(&ts, text, font, &attributes);
    TEST_ASSERT_TRUE(lv_typesetting_shape_line(&ts, &line));
    TEST_ASSERT_EQUAL(cnt, line.glyph_cnt);
    uint32_t i;
    for(i = 0; i < cnt; i++) {
        TEST_ASSERT_EQUAL_PTR(font, line.glyphs[i].font);
        TEST_ASSERT_EQUAL(expected[i].glyph_id, line.glyphs[i].glyph_id);
        TEST_ASSERT_EQUAL(expected[i].text_index, line.glyphs[i].text_index);
        TEST_ASSERT_EQUAL(expected[i].adv_w, lv_typesetting_64_to_px(line.glyphs[i].adv_w_64));
    }
    lv_typesetting_shape_end(&ts);
}

/** Check a text with the same TTF file opened by both font engines*/
static void check_ttf(const char * file_name, const char * text, const expected_glyph_t * expected, uint32_t cnt)
{
    char path[128];
    lv_snprintf(path, sizeof(path), "A:" FONT_DIR "%s", file_name);
    lv_font_t * tiny_ttf = lv_tiny_ttf_create_file(path, FONT_SIZE);
    TEST_ASSERT_NOT_NULL(tiny_ttf);
    TEST_ASSERT_NOT_NULL(tiny_ttf->typeset_data);
    check_glyphs(text, tiny_ttf, expected, cnt);
    lv_tiny_ttf_destroy(tiny_ttf);

    lv_snprintf(path, sizeof(path), "./" FONT_DIR "%s", file_name);
    lv_font_t * freetype = lv_freetype_font_create(path, LV_FREETYPE_FONT_RENDER_MODE_BITMAP, FONT_SIZE,
                                                   LV_FREETYPE_FONT_STYLE_NORMAL);
    TEST_ASSERT_NOT_NULL(freetype);
    TEST_ASSERT_NOT_NULL(freetype->typeset_data);
    check_glyphs(text, freetype, expected, cnt);
    lv_freetype_font_delete(freetype);

    TEST_ASSERT_TRUE(lv_ll_is_empty(&lv_typesetting_engine_hb_get_state()->faces));
}

static lv_font_t * create_noto(const char * name, int32_t size)
{
    char path[128];
    lv_snprintf(path, sizeof(path), "A:" FONT_DIR "noto/%s-Regular.ttf", name);
    lv_font_t * font = lv_tiny_ttf_create_file(path, size);
    TEST_ASSERT_NOT_NULL(font);
    return font;
}

#endif

void test_harfbuzz_arabic(void)
{
#if LV_USE_TYPESETTING == LV_TYPESETTING_HARFBUZZ
    /*"سلا": seen, then lam and alef in one glyph. An empty glyph remains for the alef.*/
    static const expected_glyph_t lam_alef[] = {{1565, 4, 0}, {448, 2, 20}, {250, 0, 21}};
    check_ttf("noto/NotoNaskhArabic-Regular.ttf", "سلا", lam_alef, 3);

    /*"بِب": the mark is above its letter*/
    static const expected_glyph_t mark[] = {{36, 4, 26}, {1424, 0, 0}, {38, 0, 9}};
    check_ttf("noto/NotoNaskhArabic-Regular.ttf", "بِب", mark, 3);
#endif
}

void test_harfbuzz_thai(void)
{
#if LV_USE_TYPESETTING == LV_TYPESETTING_HARFBUZZ
    /*"กี่น้ำ": the vowels and tone marks are smaller or move if there are more on a letter*/
    static const expected_glyph_t expected[] = {
        {29, 0, 19}, {94, 0, 0}, {44, 0, 0}, {71, 9, 20}, {59, 9, 0}, {49, 9, 0}, {86, 9, 13}
    };
    check_ttf("noto/NotoSansThai-Regular.ttf", "กี่น้ำ", expected, 7);
#endif
}

void test_harfbuzz_devanagari(void)
{
#if LV_USE_TYPESETTING == LV_TYPESETTING_HARFBUZZ
    /*"किक्षर्क": the vowel is before its letter, 3 characters are in one glyph, the "r" is above the last letter*/
    static const expected_glyph_t expected[] = {
        {607, 0, 8}, {25, 0, 24}, {179, 6, 23}, {25, 15, 24}, {181, 15, 0}
    };
    check_ttf("noto/NotoSansDevanagari-Regular.ttf", "किक्षर्क", expected, 5);
#endif
}

void test_harfbuzz_ligature(void)
{
#if LV_USE_TYPESETTING == LV_TYPESETTING_HARFBUZZ
    /*"f", "i" in one glyph*/
    static const expected_glyph_t ligature[] = {{312, 0, 12}, {488, 1, 22}};
    check_ttf("Montserrat-Bold.ttf", "ffi", ligature, 2);

    /*With letter space the letters have to be separated*/
    attributes.letter_space = 3;
    lv_font_t * font = lv_tiny_ttf_create_file("A:" FONT_DIR "Montserrat-Bold.ttf", FONT_SIZE);
    lv_font_character_glyph_t i_glyph;
    lv_font_get_character_glyph(font, &i_glyph, 'i', 0);
    lv_typesetting_shape_state_t ts;
    lv_typesetting_line_t line;
    lv_typesetting_shape_begin(&ts, "ffi", font, &attributes);
    TEST_ASSERT_TRUE(lv_typesetting_shape_line(&ts, &line));
    TEST_ASSERT_EQUAL(3, line.glyph_cnt);
    TEST_ASSERT_EQUAL(ligature[0].glyph_id, line.glyphs[1].glyph_id);
    TEST_ASSERT_EQUAL(i_glyph.glyph_id, line.glyphs[2].glyph_id);
    lv_typesetting_shape_end(&ts);
    lv_tiny_ttf_destroy(font);
#endif
}

void test_harfbuzz_fractional_positions(void)
{
#if LV_USE_TYPESETTING == LV_TYPESETTING_HARFBUZZ
    /*Small characters have fractional widths. Rounding must not add up or leave gaps.*/
    static const char * names[] = {"NotoSansThai", "NotoNaskhArabic"};
    static const char * texts[] = {"กขคงจฉชซฌญ", "دار دور درر"};
    uint32_t t;
    for(t = 0; t < 2; t++) {
        lv_font_t * font = create_noto(names[t], 13);
        lv_typesetting_shape_state_t ts;
        lv_typesetting_line_t line;
        lv_typesetting_shape_begin(&ts, texts[t], font, &attributes);
        TEST_ASSERT_TRUE(lv_typesetting_shape_line(&ts, &line));

        int32_t width_64 = 0;
        bool has_fraction = false;
        uint32_t i;
        for(i = 0; i < line.glyph_cnt; i++) {
            width_64 += line.glyphs[i].adv_w_64;
            if(line.glyphs[i].adv_w_64 % 64) has_fraction = true;
        }
        TEST_ASSERT_TRUE(has_fraction);
        TEST_ASSERT_EQUAL((width_64 + 63) / 64, line.width);

        /*The boxes of the characters are next to each other, and each pixel belongs to the character it is in*/
        int32_t box_width_sum = 0;
        i = 0;
        while(texts[t][i] != '\0') {
            lv_typesetting_character_pos_t pos;
            lv_typesetting_line_get_character_pos(&ts, &line, i, &pos);
            int32_t x;
            for(x = pos.x; x < pos.x + pos.width; x++) {
                TEST_ASSERT_EQUAL(i, lv_typesetting_line_get_index_at(&ts, &line, x, NULL));
            }
            box_width_sum += pos.width;
            i = lv_typesetting_get_next_cursor_pos(texts[t], i);
        }
        TEST_ASSERT_EQUAL(lv_typesetting_64_to_px(width_64), box_width_sum);
        lv_typesetting_shape_end(&ts);

        /*The text fits into its own width*/
        lv_typesetting_attributes_t fit_attributes = attributes;
        fit_attributes.max_width = line.width;
        lv_point_t size;
        lv_typesetting_get_size(&size, texts[t], font, &fit_attributes);
        TEST_ASSERT_EQUAL(lv_font_get_line_height(font), size.y);
        lv_tiny_ttf_destroy(font);
    }
#endif
}

void test_harfbuzz_cjk(void)
{
#if LV_USE_TYPESETTING == LV_TYPESETTING_HARFBUZZ
    /*Each letter is a glyph, and the line can be broken between any of them*/
    lv_font_t * font = create_noto("NotoSansSC", FONT_SIZE);
    static const char * text = "中文字";
    attributes.max_width = 2 * FONT_SIZE;

    lv_typesetting_shape_state_t ts;
    lv_typesetting_line_t line;
    lv_typesetting_shape_begin(&ts, text, font, &attributes);
    TEST_ASSERT_TRUE(lv_typesetting_shape_line(&ts, &line));
    TEST_ASSERT_EQUAL(2, line.glyph_cnt);
    TEST_ASSERT_EQUAL(2 * FONT_SIZE, line.width);
    uint32_t i = 0;
    uint32_t glyph_index;
    for(glyph_index = 0; glyph_index < 2; glyph_index++) {
        lv_font_character_glyph_t expected;
        lv_font_get_character_glyph(font, &expected, lv_text_encoded_next(text, &i), 0);
        TEST_ASSERT_EQUAL(expected.glyph_id, line.glyphs[glyph_index].glyph_id);
    }
    TEST_ASSERT_TRUE(lv_typesetting_shape_line(&ts, &line));
    TEST_ASSERT_EQUAL(1, line.glyph_cnt);
    TEST_ASSERT_EQUAL(6, line.glyphs[0].text_index);
    lv_typesetting_shape_end(&ts);
    lv_tiny_ttf_destroy(font);
#endif
}

void test_harfbuzz_built_in_font(void)
{
#if LV_USE_TYPESETTING == LV_TYPESETTING_HARFBUZZ
    /*The letters are placed like with the built-in engine, with kerning too*/
    static const char * text = "AVATAR To. Ty";
    const lv_font_t * font = &lv_font_montserrat_24;

    lv_typesetting_shape_state_t ts;
    lv_typesetting_line_t line;
    lv_typesetting_shape_begin(&ts, text, font, &attributes);
    TEST_ASSERT_TRUE(lv_typesetting_shape_line(&ts, &line));
    TEST_ASSERT_EQUAL(lv_strlen(text), line.glyph_cnt);
    int32_t x = 0;
    uint32_t i;
    for(i = 0; i < line.glyph_cnt; i++) {
        lv_font_character_glyph_t expected;
        lv_font_get_character_glyph(font, &expected, (uint8_t)text[i], (uint8_t)text[i + 1]);
        TEST_ASSERT_EQUAL(expected.glyph_id, line.glyphs[i].glyph_id);
        TEST_ASSERT_EQUAL(x * 64, line.glyphs[i].x_64);
        x += expected.adv_w;
    }
    TEST_ASSERT_EQUAL(x, line.width);
    lv_typesetting_shape_end(&ts);
#endif
}

void test_harfbuzz_built_in_font_arabic(void)
{
#if LV_USE_TYPESETTING == LV_TYPESETTING_HARFBUZZ
    /*Without a TTF file HarfBuzz connects the letters with the Arabic presentation forms.
         *"سلا": lam-alef final U+FEFC, seen initial U+FEB3 */
    static const uint32_t letters[] = {0xFEFC, 0xFEB3};
    const lv_font_t * font = &lv_font_dejavu_16_persian_hebrew;
    expected_glyph_t expected[2];
    uint32_t i;
    for(i = 0; i < 2; i++) {
        lv_font_character_glyph_t glyph;
        lv_font_get_character_glyph(font, &glyph, letters[i], 0);
        expected[i].glyph_id = glyph.glyph_id;
        expected[i].text_index = i == 0 ? 2 : 0;
        expected[i].adv_w = glyph.adv_w;
    }
    check_glyphs("سلا", font, expected, 2);
#endif
}

void test_harfbuzz_fallback_fonts(void)
{
#if LV_USE_TYPESETTING == LV_TYPESETTING_HARFBUZZ
    /*A bitmap font with TTF fallbacks. The space is in the first font.*/
    lv_font_t * thai = create_noto("NotoSansThai", 14);
    lv_font_t * devanagari = create_noto("NotoSansDevanagari", 14);
    lv_font_t font = lv_font_montserrat_14;
    font.fallback = thai;
    thai->fallback = devanagari;

    lv_typesetting_shape_state_t ts;
    lv_typesetting_line_t line;
    lv_typesetting_shape_begin(&ts, "a กี่ कि\xF0\x9F\x98\x80", &font, &attributes);
    TEST_ASSERT_TRUE(lv_typesetting_shape_line(&ts, &line));
    const lv_font_t * fonts[] = {&font, &font, thai, thai, thai, &font, devanagari, devanagari, NULL};
    TEST_ASSERT_EQUAL(9, line.glyph_cnt);
    uint32_t i;
    for(i = 0; i < 9; i++) TEST_ASSERT_EQUAL_PTR(fonts[i], line.glyphs[i].font);

    /*The emoji is in none of the fonts*/
    TEST_ASSERT_EQUAL(LV_FONT_GLYPH_ID_NONE, line.glyphs[8].glyph_id);
    TEST_ASSERT_GREATER_THAN(0, line.glyphs[8].adv_w_64);
    lv_typesetting_shape_end(&ts);

    lv_tiny_ttf_destroy(thai);
    lv_tiny_ttf_destroy(devanagari);
#endif
}

void test_harfbuzz_faces_are_shared(void)
{
#if LV_USE_TYPESETTING == LV_TYPESETTING_HARFBUZZ
    lv_ll_t * faces = &lv_typesetting_engine_hb_get_state()->faces;
    TEST_ASSERT_TRUE(lv_ll_is_empty(faces));

    lv_font_t * small = create_noto("NotoSansThai", 14);
    lv_font_t * large = create_noto("NotoSansThai", 28);
    TEST_ASSERT_EQUAL(1, lv_ll_get_len(faces));
    lv_font_t * other = create_noto("NotoSansDevanagari", 14);
    TEST_ASSERT_EQUAL(2, lv_ll_get_len(faces));

    lv_tiny_ttf_destroy(small);
    TEST_ASSERT_EQUAL(2, lv_ll_get_len(faces));
    TEST_ASSERT_EQUAL(17, lv_font_get_glyph_width(large, 0x0E01, 0));
    lv_tiny_ttf_destroy(large);
    TEST_ASSERT_EQUAL(1, lv_ll_get_len(faces));
    lv_tiny_ttf_destroy(other);
    TEST_ASSERT_TRUE(lv_ll_is_empty(faces));
#endif
}

void test_harfbuzz_collection(void)
{
#if LV_USE_TYPESETTING == LV_TYPESETTING_HARFBUZZ
    lv_font_t font;
    lv_memzero(&font, sizeof(font));
    lv_font_ttf_src_t src;
    lv_font_ttf_src_init(&src);
    src.path = "A:" FONT_DIR "Montserrat-Collection.ttc";
    src.size = FONT_SIZE;

    src.face_index = 0;
    TEST_ASSERT_EQUAL(LV_RESULT_OK, lv_typesetting_engine_init_font(&font, &src));
    TEST_ASSERT_NOT_NULL(font.typeset_data);
    lv_typesetting_engine_deinit_font(&font);
    TEST_ASSERT_NULL(font.typeset_data);

    src.face_index = 100;
    TEST_ASSERT_EQUAL(LV_RESULT_INVALID, lv_typesetting_engine_init_font(&font, &src));
    TEST_ASSERT_NULL(font.typeset_data);
#endif
}

void test_harfbuzz_invalid_ttf(void)
{
#if LV_USE_TYPESETTING == LV_TYPESETTING_HARFBUZZ
    static const uint8_t garbage[64] = {0, 1, 0, 0, 0xff, 0xff, 3, 4, 5};
    lv_font_t font;
    lv_memzero(&font, sizeof(font));
    lv_font_ttf_src_t src;
    lv_font_ttf_src_init(&src);
    src.size = FONT_SIZE;

    src.data = garbage;
    src.data_size = sizeof(garbage);
    TEST_ASSERT_EQUAL(LV_RESULT_INVALID, lv_typesetting_engine_init_font(&font, &src));

    src.path = "A:src/not_existing.ttf";
    TEST_ASSERT_EQUAL(LV_RESULT_INVALID, lv_typesetting_engine_init_font(&font, &src));
    src.path = "./src/not_existing.ttf";
    src.is_os_path = true;
    TEST_ASSERT_EQUAL(LV_RESULT_INVALID, lv_typesetting_engine_init_font(&font, &src));

    /*An existing file, but not a font*/
    src.path = "A:" FONT_DIR "noto/OFL.txt";
    src.is_os_path = false;
    TEST_ASSERT_EQUAL(LV_RESULT_INVALID, lv_typesetting_engine_init_font(&font, &src));

    TEST_ASSERT_NULL(font.typeset_data);
    TEST_ASSERT_TRUE(lv_ll_is_empty(&lv_typesetting_engine_hb_get_state()->faces));
#endif
}

void test_harfbuzz_cursor(void)
{
#if LV_USE_TYPESETTING == LV_TYPESETTING_HARFBUZZ
    /*"سلا": lam and alef have one glyph, so its width is divided*/
    static const char * text = "سلا";
    lv_font_t * font = create_noto("NotoNaskhArabic", FONT_SIZE);
    lv_area_t seen;
    lv_area_t lam;
    lv_area_t alef;
    bool is_rtl;
    attributes.align = LV_TEXT_ALIGN_LEFT;
    lv_typesetting_get_character_box(&seen, &is_rtl, text, font, &attributes, 0);
    TEST_ASSERT_TRUE(is_rtl);
    lv_typesetting_get_character_box(&lam, NULL, text, font, &attributes, 2);
    lv_typesetting_get_character_box(&alef, NULL, text, font, &attributes, 4);
    TEST_ASSERT_EQUAL(21, lv_area_get_width(&seen));
    TEST_ASSERT_EQUAL(seen.x1, lam.x2 + 1);
    TEST_ASSERT_GREATER_OR_EQUAL(0, lv_area_get_width(&alef));
    TEST_ASSERT_LESS_OR_EQUAL(lam.x1, alef.x2 + 1);
    TEST_ASSERT_EQUAL(0, alef.x1);
    lv_tiny_ttf_destroy(font);

    /*"कि": the vowel is before the letter, but they are one unit*/
    font = create_noto("NotoSansDevanagari", FONT_SIZE);
    lv_area_t box;
    lv_typesetting_get_character_box(&box, NULL, "कि", font, &attributes, 0);
    TEST_ASSERT_EQUAL(33, lv_area_get_width(&box)); /*8.29 + 24.38*/
    lv_area_t vowel_box;
    lv_typesetting_get_character_box(&vowel_box, NULL, "कि", font, &attributes, 3);
    TEST_ASSERT_TRUE(lv_area_is_equal(&box, &vowel_box));
    lv_tiny_ttf_destroy(font);
#endif
}

void test_harfbuzz_wrap(void)
{
#if LV_USE_TYPESETTING == LV_TYPESETTING_HARFBUZZ
    /*Wrapping must not lose or repeat characters, and all lines have to fit*/
    static const char * names[] = {"NotoNaskhArabic", "NotoSansThai", "NotoSansDevanagari"};
    static const char * texts[] = {
        "مرحبا بالعالم 123 هذا نص طويل",
        "ภาษาไทย\xE2\x80\x8Bเป็น\xE2\x80\x8Bภาษา\xE2\x80\x8Bที่\xE2\x80\x8Bมี\xE2\x80\x8Bระดับเสียง",
        "सभी मनुष्यों को गौरव और अधिकारों के मामले में"
    };
    uint32_t i;
    for(i = 0; i < 3; i++) {
        lv_font_t * font = create_noto(names[i], 20);
        for(attributes.max_width = 25; attributes.max_width < 200; attributes.max_width += 7) {
            lv_typesetting_shape_state_t ts;
            lv_typesetting_line_t line;
            uint32_t pos = 0;
            lv_typesetting_shape_begin(&ts, texts[i], font, &attributes);
            while(lv_typesetting_shape_line(&ts, &line)) {
                TEST_ASSERT_EQUAL(pos, line.text_start);
                TEST_ASSERT_GREATER_THAN(0, line.text_len);
                pos += line.text_len;
                /*At least one unit is added to each line, and some of them are wide*/
                if(attributes.max_width > 40) TEST_ASSERT_LESS_OR_EQUAL(attributes.max_width, line.width);
            }
            lv_typesetting_shape_end(&ts);
            TEST_ASSERT_EQUAL(lv_strlen(texts[i]), pos);
        }
        lv_tiny_ttf_destroy(font);
    }
#endif
}

void test_harfbuzz_scripts_screenshot(void)
{
#if LV_USE_TYPESETTING == LV_TYPESETTING_HARFBUZZ
    lv_font_t * cjk = create_noto("NotoSansSC", 28);
    lv_font_t * arabic = create_noto("NotoNaskhArabic", 28);
    lv_font_t * thai = create_noto("NotoSansThai", 28);
    lv_font_t * devanagari = create_noto("NotoSansDevanagari", 28);
    lv_font_t font = lv_font_montserrat_28;
    font.fallback = arabic;
    arabic->fallback = thai;
    thai->fallback = devanagari;
    devanagari->fallback = cjk;

    lv_obj_t * label = lv_label_create(lv_screen_active());
    lv_obj_set_style_text_font(label, &font, 0);
    lv_obj_set_style_text_line_space(label, 14, 0);
    lv_obj_set_style_base_dir(label, LV_BASE_DIR_LTR, 0);
    lv_obj_set_width(label, 760);
    lv_obj_center(label);
    lv_label_set_text(label,
                      "Latin: AVATAR To Ty office\n"
                      "Arabic: مرحبا بالعالم، السلامُ عليكم 123 (نص)\n"
                      "Thai: ภาษาไทย ที่นี่ น้ำ ผู้ใหญ่\n"
                      "Devanagari: हिन्दी किताब क्षत्रिय धर्म श्री\n"
                      "Chinese: 你好，世界。中文字");
    TEST_ASSERT_EQUAL_SCREENSHOT("typesetting/harfbuzz_scripts.png");

    lv_obj_clean(lv_screen_active());
    lv_tiny_ttf_destroy(cjk);
    lv_tiny_ttf_destroy(arabic);
    lv_tiny_ttf_destroy(thai);
    lv_tiny_ttf_destroy(devanagari);
#endif
}

void test_harfbuzz_arclabel_screenshot(void)
{
#if LV_USE_TYPESETTING == LV_TYPESETTING_HARFBUZZ
    static const char * fonts[] = {"NotoSansThai", "NotoSansDevanagari", "NotoNaskhArabic"};
    static const char * texts[] = {"ที่นี่ น้ำ ผู้ใหญ่", "हिन्दी किताब क्षत्रिय", "السلامُ عليكم"};
    lv_font_t * opened[3];

    uint32_t i;
    for(i = 0; i < 6; i++) {
        if(i < 3) opened[i] = create_noto(fonts[i], 28);
        lv_obj_t * arclabel = lv_arclabel_create(lv_screen_active());
        lv_obj_set_style_text_font(arclabel, opened[i % 3], 0);
        lv_obj_set_size(arclabel, 220, 220);
        lv_obj_set_pos(arclabel, 40 + (i % 3) * 240, 10 + (i / 3) * 230);
        lv_arclabel_set_radius(arclabel, 80);
        lv_arclabel_set_angle_start(arclabel, i < 3 ? 180 : 0);
        lv_arclabel_set_angle_size(arclabel, 180);
        lv_arclabel_set_dir(arclabel, i < 3 ? LV_ARCLABEL_DIR_CLOCKWISE : LV_ARCLABEL_DIR_COUNTER_CLOCKWISE);
        lv_arclabel_set_text_horizontal_align(arclabel, LV_ARCLABEL_TEXT_ALIGN_CENTER);
        lv_arclabel_set_text(arclabel, texts[i % 3]);
    }
    TEST_ASSERT_EQUAL_SCREENSHOT("typesetting/harfbuzz_arclabel.png");

    lv_obj_clean(lv_screen_active());
    for(i = 0; i < 3; i++) lv_tiny_ttf_destroy(opened[i]);
#endif
}

#endif /*LV_BUILD_TEST*/
