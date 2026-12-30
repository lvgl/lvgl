#if LV_BUILD_TEST
#include "../lvgl.h"
#include "../../lvgl_private.h"

#include "unity/unity.h"

#if LV_USE_VG_LITE_THORVG
    #define FREETYPE_FONT_TYPE LV_FREETYPE_FONT_RENDER_MODE_OUTLINE
#else
    #define FREETYPE_FONT_TYPE LV_FREETYPE_FONT_RENDER_MODE_BITMAP
#endif

/*HarfBuzz uses the exact, not rounded, width of the glyphs*/
#if LV_USE_TYPESETTING == LV_TYPESETTING_HARFBUZZ
    #define EXT_PREFIX ".hb"
#else
    #define EXT_PREFIX ""
#endif

#ifndef NON_AMD64_BUILD
    #define EXT_NAME EXT_PREFIX ".lp64.png"
#else
    #define EXT_NAME EXT_PREFIX ".lp32.png"
#endif

static const char * ARCLABEL_TEXT =
    "I'm on an #FA7C45 ARC#! Centered with #12c2E9 C##8B68E8 O##c471ed L##B654E5 O##C84AB2 R##DB417A F##f64659 U##ff8888 L# 特性!";
static const char * ARCLABEL_TEXT_ALIGNMENT =
    "ALIGNMENT #12c2E9 C##8B68E8 O##c471ed L##B654E5 O##C84AB2 R##DB417A F##f64659 U##ff8888 L#";

static lv_font_t * font;
static lv_obj_t * active_screen = NULL;

void setUp(void)
{
    active_screen = lv_screen_active();
    font = lv_freetype_font_create("src/test_files/fonts/noto/NotoSansSC-Regular.ttf", FREETYPE_FONT_TYPE, 18,
                                   LV_FREETYPE_FONT_STYLE_NORMAL);
}

void tearDown(void)
{
    lv_obj_clean(active_screen);
    lv_obj_set_style_layout(active_screen, LV_LAYOUT_NONE, 0);

    if(font) {
        lv_freetype_font_delete(font);
    }
}

void test_arclabel_simple(void)
{
    if(!font) {
        LV_LOG_ERROR("freetype font create failed.");
        TEST_FAIL();
    }

    lv_obj_t * arclabels[3];

    for(int32_t i = 0; i < (int32_t)(sizeof(arclabels) / sizeof(arclabels[0])); i++) {
        arclabels[i] = lv_arclabel_create(active_screen);
        lv_obj_t * arclabel = arclabels[i];
        lv_obj_set_style_text_font(arclabel, font, LV_PART_MAIN);
        lv_obj_set_size(arclabel, 200, 200);
        lv_obj_set_style_text_letter_space(arclabel, 2, LV_PART_MAIN);
        lv_obj_set_style_text_color(arclabel, lv_color_hex(0x888888), LV_PART_MAIN);
        lv_arclabel_set_angle_start(arclabel, -180);
        lv_arclabel_set_text_static(arclabel, ARCLABEL_TEXT);
        lv_arclabel_set_radius(arclabel, LV_PCT(100));
        lv_arclabel_set_recolor(arclabel, true);
        lv_arclabel_set_text_vertical_align(arclabel, LV_ARCLABEL_TEXT_ALIGN_LEADING);
        lv_arclabel_set_dir(arclabel, LV_ARCLABEL_DIR_CLOCKWISE);
        lv_arclabel_set_text_horizontal_align(arclabel, LV_ARCLABEL_TEXT_ALIGN_CENTER);
        lv_obj_center(arclabel);
    }

    lv_obj_set_size(arclabels[1], 250, 250);
    lv_obj_set_style_text_letter_space(arclabels[1], 10, LV_PART_MAIN);

    lv_obj_set_size(arclabels[2], 300, 300);
    lv_arclabel_set_recolor(arclabels[2], false);

    TEST_ASSERT_EQUAL_SCREENSHOT("widgets/arclabel_simple" EXT_NAME);
}

void test_arclabel_alignment(void)
{
    if(!font) {
        LV_LOG_ERROR("freetype font create failed.");
        TEST_FAIL();
    }

    lv_arclabel_text_align_t h_aligns[] = {
        LV_ARCLABEL_TEXT_ALIGN_CENTER,
        LV_ARCLABEL_TEXT_ALIGN_LEADING,
        LV_ARCLABEL_TEXT_ALIGN_TRAILING,
    };

    lv_arclabel_text_align_t v_aligns[] = {
        LV_ARCLABEL_TEXT_ALIGN_CENTER,
        LV_ARCLABEL_TEXT_ALIGN_LEADING,
        LV_ARCLABEL_TEXT_ALIGN_TRAILING,
    };

    lv_arclabel_dir_t dirs[] = {
        LV_ARCLABEL_DIR_CLOCKWISE,
        LV_ARCLABEL_DIR_COUNTER_CLOCKWISE,
    };

    const int32_t a_w = 150;
    const int32_t a_h = 150;

    const int32_t c_ofs_x = (800 - a_w * 2) / 2;
    const int32_t c_ofs_y = (480 - a_h * 2) / 2;

    for(int32_t i = 0; i < (int32_t)(sizeof(h_aligns) / sizeof(h_aligns[0])); i++) {
        for(int32_t j = 0; j < (int32_t)(sizeof(v_aligns) / sizeof(v_aligns[0])); j++) {
            for(int32_t k = 0; k < (int32_t)(sizeof(dirs) / sizeof(dirs[0])); k++) {
                if(j == 0 && k == 0) {
                    continue;
                }

                lv_obj_t * arclabel = lv_arclabel_create(active_screen);
                lv_obj_set_style_text_font(arclabel, font, LV_PART_MAIN);
                lv_obj_set_size(arclabel, a_w, a_h);
                lv_obj_set_style_text_letter_space(arclabel, 2, LV_PART_MAIN);
                lv_obj_set_style_text_color(arclabel, lv_color_hex(0x888888), LV_PART_MAIN);
                lv_arclabel_set_angle_start(arclabel, -180);
                lv_arclabel_set_text_static(arclabel, ARCLABEL_TEXT_ALIGNMENT);
                lv_arclabel_set_radius(arclabel, LV_PCT(60));
                lv_arclabel_set_recolor(arclabel, true);
                lv_arclabel_set_text_vertical_align(arclabel, v_aligns[j]);
                lv_arclabel_set_dir(arclabel, dirs[k]);
                lv_arclabel_set_text_horizontal_align(arclabel, h_aligns[i]);
                lv_obj_set_pos(arclabel, c_ofs_x + i * a_w - a_w / 2, c_ofs_y + j * a_h - a_h / 2);
            }
        }
    }
    TEST_ASSERT_EQUAL_SCREENSHOT("widgets/arclabel_alignment" EXT_NAME);
}

void test_arclabel_overflow(void)
{
    if(!font) {
        LV_LOG_ERROR("freetype font create failed.");
        TEST_FAIL();
    }

    lv_arclabel_overflow_t overflows[] = {
        LV_ARCLABEL_OVERFLOW_VISIBLE,
        LV_ARCLABEL_OVERFLOW_ELLIPSIS,
        LV_ARCLABEL_OVERFLOW_CLIP,
    };

    lv_obj_t * arclabels[3];
    const int32_t start_size = 130;
    const int32_t inc_size = 50;

    for(int32_t i = 0; i < (int32_t)(sizeof(overflows) / sizeof(overflows[0])); i++) {
        arclabels[i] = lv_arclabel_create(active_screen);
        lv_obj_t * arclabel = arclabels[i];
        lv_obj_set_style_text_font(arclabel, font, LV_PART_MAIN);
        lv_obj_set_size(arclabel, start_size + inc_size * (i + 1), start_size + inc_size * (i + 1));
        lv_obj_set_style_text_letter_space(arclabel, 2, LV_PART_MAIN);
        lv_obj_set_style_text_color(arclabel, lv_color_hex(0x888888), LV_PART_MAIN);
        lv_arclabel_set_angle_start(arclabel, -180);
        lv_arclabel_set_angle_size(arclabel, 180);
        lv_arclabel_set_text_static(arclabel, ARCLABEL_TEXT);
        lv_arclabel_set_radius(arclabel, LV_PCT(100));
        lv_arclabel_set_recolor(arclabel, true);
        lv_arclabel_set_text_vertical_align(arclabel, LV_ARCLABEL_TEXT_ALIGN_LEADING);
        lv_arclabel_set_dir(arclabel, LV_ARCLABEL_DIR_CLOCKWISE);
        lv_arclabel_set_overflow(arclabel, overflows[i]);
        lv_obj_center(arclabel);

        lv_obj_update_layout(arclabel);
        /*Almost the whole arc is used, there is place for less than one more character*/
        TEST_ASSERT_GREATER_THAN_FLOAT(168, lv_arclabel_get_text_angle(arclabel));
    }
    TEST_ASSERT_EQUAL_SCREENSHOT("widgets/arclabel_overflow" EXT_NAME);
}

void test_arclabel_opacity(void)
{
    if(!font) {
        LV_LOG_ERROR("freetype font create failed.");
        TEST_FAIL();
    }

    lv_obj_set_scrollbar_mode(active_screen, LV_SCROLLBAR_MODE_OFF);

    const int32_t layers      = 16;
    const int32_t size_min    = 80;
    const int32_t size_step   = 40;
    const int32_t pos_ofs_y   = layers * size_step / 6;
    const int32_t pos_ofs_x   = size_step;

    for(int32_t i = 0; i < layers; i++) {
        lv_obj_t * arclabel = lv_arclabel_create(active_screen);
        lv_obj_set_style_text_font(arclabel, font, LV_PART_MAIN);
        lv_obj_set_style_text_letter_space(arclabel, 2, LV_PART_MAIN);
        lv_obj_set_style_text_color(arclabel, lv_color_hex(0x666666), LV_PART_MAIN);

        int32_t size = size_min + i * size_step;
        lv_obj_set_size(arclabel, size, size);

        lv_arclabel_set_angle_start(arclabel, -180);
        lv_arclabel_set_text_static(arclabel, ARCLABEL_TEXT);
        lv_arclabel_set_radius(arclabel, LV_PCT(100));
        lv_arclabel_set_recolor(arclabel, true);
        lv_arclabel_set_text_vertical_align(arclabel, LV_ARCLABEL_TEXT_ALIGN_LEADING);
        lv_arclabel_set_dir(arclabel, LV_ARCLABEL_DIR_CLOCKWISE);

        lv_obj_align(arclabel, LV_ALIGN_CENTER, pos_ofs_x, pos_ofs_y);

        /* Use fixed-point LUT for gamma-corrected opacity (base perceived brightness from 1.0 to 0.5)
         * Values are pre-calculated: (pow(1.0 - (i/15.0)*0.5, 1/2.2) * 255) */
        static const uint8_t opa_gamma_lut[] = {
            255, 251, 247, 242, 238, 234, 229, 225, 220, 215, 210, 205, 200, 195, 189, 184
        };

        int32_t opa_gamma = opa_gamma_lut[i];

        /* Apply light attenuation: final_opa = opa_gamma / (1 + (i*k)^2)
         * With k = 0.25 (1/4), the formula becomes: opa_gamma * 16 / (16 + i*i) */
        int32_t final_opa = (opa_gamma * 16) / (16 + i * i);
        if(final_opa < 0) final_opa = 0;
        if(final_opa > LV_OPA_COVER) final_opa = LV_OPA_COVER;

        lv_obj_set_style_opa(arclabel, final_opa, LV_PART_MAIN);
    }
    TEST_ASSERT_EQUAL_SCREENSHOT("widgets/arclabel_opacity" EXT_NAME);
}

void test_arclabel_letter_space_and_recolor_in_text_angle(void)
{
    lv_obj_t * arclabel = lv_arclabel_create(active_screen);
    lv_obj_set_size(arclabel, 300, 300);
    lv_arclabel_set_radius(arclabel, 150);
    lv_arclabel_set_text_vertical_align(arclabel, LV_ARCLABEL_TEXT_ALIGN_DEFAULT);
    lv_arclabel_set_text_static(arclabel, "abcde");
    lv_obj_update_layout(arclabel);
    const float angle = lv_arclabel_get_text_angle(arclabel);

    /*The commands have no width, and recoloring doesn't move the text*/
    lv_arclabel_set_recolor(arclabel, true);
    TEST_ASSERT_EQUAL_FLOAT(angle, lv_arclabel_get_text_angle(arclabel));
    lv_arclabel_set_text_static(arclabel, "a#ff0000 bc#de");
    TEST_ASSERT_FLOAT_WITHIN(1, angle, lv_arclabel_get_text_angle(arclabel));
    lv_arclabel_set_recolor(arclabel, false);
    lv_arclabel_set_text_static(arclabel, "abcde");

    /*4 spaces, 10 px each, on a circle with 150 px radius*/
    lv_obj_set_style_text_letter_space(arclabel, 10, 0);
    TEST_ASSERT_FLOAT_WITHIN(0.1f, angle + 40.0f * 180 / 3.14159f / 150, lv_arclabel_get_text_angle(arclabel));

    lv_arclabel_set_text_static(arclabel, "");
    TEST_ASSERT_EQUAL_FLOAT(0, lv_arclabel_get_text_angle(arclabel));
}

void test_arclabel_keeps_the_original_arabic_text(void)
{
    static const char * text = "مرحبا";

    lv_obj_t * arclabel = lv_arclabel_create(active_screen);
    lv_obj_set_size(arclabel, 200, 200);
    lv_obj_set_style_text_font(arclabel, &lv_font_dejavu_16_persian_hebrew, 0);
    lv_arclabel_set_radius(arclabel, 100);
    lv_arclabel_set_text(arclabel, text);
    lv_obj_update_layout(arclabel);
    const float angle = lv_arclabel_get_text_angle(arclabel);

    lv_arclabel_set_text_fmt(arclabel, "%s", text);
    TEST_ASSERT_EQUAL_STRING(text, ((lv_arclabel_t *)arclabel)->text);
    TEST_ASSERT_EQUAL_FLOAT(angle, lv_arclabel_get_text_angle(arclabel));
}

void test_arclabel_rtl(void)
{
#if LV_TYPESETTING_HAS_BIDI && LV_TYPESETTING_HAS_ARABIC
    static const char * texts[] = {"שלום abc 123 עולם", "#ff0000 مرحبا# بالعالم 12", "abc שלום עולם def"};

    uint32_t i;
    for(i = 0; i < 9; i++) {
        lv_obj_t * arclabel = lv_arclabel_create(active_screen);
        lv_obj_set_style_text_font(arclabel, &lv_font_dejavu_16_persian_hebrew, 0);
        lv_obj_set_size(arclabel, 150, 150);
        lv_obj_set_pos(arclabel, 100 + (i % 3) * 200, 5 + (i / 3) * 155);
        lv_obj_set_style_border_width(arclabel, 1, 0);
        lv_arclabel_set_radius(arclabel, 65);
        lv_arclabel_set_recolor(arclabel, true);
        lv_arclabel_set_angle_start(arclabel, 180);
        lv_arclabel_set_angle_size(arclabel, 180);
        lv_arclabel_set_text(arclabel, texts[i % 3]);
        lv_arclabel_set_text_horizontal_align(arclabel, LV_ARCLABEL_TEXT_ALIGN_CENTER);
        if(i / 3 == 1) {
            lv_arclabel_set_angle_start(arclabel, 0);
            lv_arclabel_set_dir(arclabel, LV_ARCLABEL_DIR_COUNTER_CLOCKWISE);
        }
        if(i / 3 == 2) {
            /*The end of the text is cut, which is on the left in right to left texts*/
            lv_arclabel_set_angle_size(arclabel, 90);
            lv_arclabel_set_overflow(arclabel, LV_ARCLABEL_OVERFLOW_ELLIPSIS);
        }
    }
    TEST_ASSERT_EQUAL_SCREENSHOT("widgets/arclabel_rtl" EXT_NAME);
#endif
}

#endif
