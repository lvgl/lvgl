#if LV_BUILD_TEST
#include "../lvgl.h"
#include "../../lvgl_private.h"

#include "unity/unity.h"

/*The interface of the buffers that the default display draws*/
static inline const lv_draw_buf_interface_t * display_ifc(void)
{
    return lv_display_get_draw_buf_interface(lv_display_get_default());
}

#ifndef NON_AMD64_BUILD
    #define TEST_ASSERT_EQUAL_LETTER_SCREENSHOT(path) TEST_ASSERT_EQUAL_SCREENSHOT(path)
#else
    #define TEST_ASSERT_EQUAL_LETTER_SCREENSHOT(path) LV_UNUSED(path)
#endif

void setUp(void)
{
    /* Function run before every test */
    lv_obj_set_flex_flow(lv_screen_active(), LV_FLEX_FLOW_ROW_WRAP);
    lv_obj_set_flex_align(lv_screen_active(), LV_FLEX_ALIGN_SPACE_EVENLY, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_SPACE_EVENLY);
}

void tearDown(void)
{
    /* Function run after every test */
    lv_obj_clean(lv_screen_active());
}

static void on_canvas_delete(lv_event_t * e)
{
    lv_obj_t * canvas = lv_event_get_current_target(e);
    lv_draw_buf_t * draw_buf = lv_canvas_get_draw_buf(canvas);
    TEST_ASSERT_NOT_NULL(draw_buf);
    lv_draw_buf_destroy(draw_buf);
}

static lv_obj_t * canvas_create(uint32_t w, uint32_t h)
{
    lv_obj_t * canvas = lv_canvas_create(lv_screen_active());
    lv_obj_set_size(canvas, w, h);

    lv_draw_buf_t * draw_buf = lv_draw_buf_create_image(display_ifc(), w, h,
                                                        LV_COLOR_FORMAT_ARGB8888);
    lv_draw_buf_clear(draw_buf, NULL);
    lv_canvas_set_draw_buf(canvas, draw_buf);

    lv_obj_add_event_cb(canvas, on_canvas_delete, LV_EVENT_DELETE, NULL);
    return canvas;
}

void test_draw_sin_wave(void)
{
    const char * string = "lol~ I'm wavvvvvvving~";
    const uint32_t string_len = lv_strlen(string);

    LV_FONT_DECLARE(test_font_montserrat_ascii_4bpp);
    lv_obj_t * canvas = canvas_create(500, 360);

    lv_layer_t layer;
    lv_canvas_init_layer(canvas, &layer);

    lv_draw_letter_dsc_t letter_dsc;
    lv_draw_letter_dsc_init(&letter_dsc);
    letter_dsc.color = lv_color_hex(0xff0000);
    letter_dsc.font = &test_font_montserrat_ascii_4bpp;

    {
#define CURVE1_X(t) (t * 2 + 20)
#define CURVE1_Y(t) (lv_trigo_sin(t) * 40 / 32767 + 80)
        int32_t pre_x = CURVE1_X(-1);
        int32_t pre_y = CURVE1_Y(-1);

        for(int16_t i = 0; i < 30; i++) {
            const int32_t angle = i * 10;
            const int32_t x = CURVE1_X(angle);
            const int32_t y = CURVE1_Y(angle);
            letter_dsc.unicode = (uint32_t)string[i % string_len];
            letter_dsc.rotation = lv_atan2(y - pre_y, x - pre_x);
            letter_dsc.rotation = (letter_dsc.rotation > 180 ? letter_dsc.rotation - 360 : letter_dsc.rotation) * 5;
            lv_draw_letter(&layer, &letter_dsc, &(lv_point_t) {
                .x = x, .y = y
            });
            pre_x = x;
            pre_y = y;
        }
    }

    {
#define CURVE2_X(t) (t * 3 + 20)
#define CURVE2_Y(t) (lv_trigo_sin((t) * 4) * 40 / 32767 + 230)

        int32_t pre_x = CURVE2_X(-1);
        int32_t pre_y = CURVE2_Y(-1);
        for(int16_t i = 0; i < 30; i++) {
            const int32_t angle = i * 5;
            const int32_t x = CURVE2_X(angle);
            const int32_t y = CURVE2_Y(angle);

            letter_dsc.unicode = (uint32_t)string[i % string_len];
            letter_dsc.rotation = lv_atan2(y - pre_y, x - pre_x) * 10;
            letter_dsc.color = lv_color_hsv_to_rgb(i * 10, 100, 100);
            lv_draw_letter(&layer, &letter_dsc, &(lv_point_t) {
                .x = x, .y = y
            });

            pre_x = x;
            pre_y = y;
        }
    }

    lv_canvas_finish_layer(canvas, &layer);

    TEST_ASSERT_EQUAL_LETTER_SCREENSHOT("draw/letter_0.png");

    lv_obj_delete(canvas);
}

static void draw_letter_with_rotation(lv_obj_t * canvas, lv_layer_t * layer, uint32_t unicode, int32_t rotation,
                                      int32_t x, int32_t y)
{
    lv_draw_letter_dsc_t letter_dsc;
    lv_draw_letter_dsc_init(&letter_dsc);
    letter_dsc.color = lv_color_hex(0xff0000);
    letter_dsc.font = lv_obj_get_style_text_font(canvas, 0);
    letter_dsc.unicode = unicode;
    letter_dsc.rotation = rotation;
    lv_draw_letter(layer, &letter_dsc, &(lv_point_t) {
        .x = x, .y = y
    });
}

static void test_draw_letter(lv_freetype_font_render_mode_t render_mode, uint32_t unicode, int32_t rotation,
                             const char * ref_img_path)
{
    lv_obj_t * canvas = canvas_create(240, 240);

    lv_font_t * font_normal = lv_freetype_font_create("./src/test_files/fonts/noto/NotoSansSC-Regular.ttf",
                                                      render_mode,
                                                      80,
                                                      LV_FREETYPE_FONT_STYLE_NORMAL);
    TEST_ASSERT_NOT_NULL(font_normal);
    lv_obj_set_style_text_font(canvas, font_normal, 0);

    lv_layer_t layer;
    lv_canvas_init_layer(canvas, &layer);
    lv_canvas_fill_bg(canvas, lv_color_white(), LV_OPA_COVER);

    /* drawing letter with clipping */
    lv_area_t clip_area;
    lv_area_set(&clip_area, 40, 40, 200 - 1, 200 - 1);
    layer._clip_area = clip_area;

    const int32_t offset_x = 40;
    const int32_t offset_y = 70;

    for(int i = 0; i < 9; i++) {
        draw_letter_with_rotation(canvas, &layer, unicode, rotation, (i % 3) * 80 + offset_x, (i / 3) * 80 + offset_y);
    }

    lv_draw_border_dsc_t draw_border_dsc;
    lv_draw_border_dsc_init(&draw_border_dsc);
    draw_border_dsc.width = 1;
    draw_border_dsc.color = lv_color_black();
    lv_draw_border(&layer, &draw_border_dsc, &clip_area);

    lv_canvas_finish_layer(canvas, &layer);

    TEST_ASSERT_EQUAL_LETTER_SCREENSHOT(ref_img_path);

    lv_obj_delete(canvas);
    lv_freetype_font_delete(font_normal);
}

void test_draw_letter_bitmap(void)
{
    test_draw_letter(LV_FREETYPE_FONT_RENDER_MODE_BITMAP, 'A', 0, "draw/letter_bitmap_A_rotated_0.png");
    test_draw_letter(LV_FREETYPE_FONT_RENDER_MODE_BITMAP, 'A', 450, "draw/letter_bitmap_A_rotated_45.png");
    test_draw_letter(LV_FREETYPE_FONT_RENDER_MODE_BITMAP, 'A', 900, "draw/letter_bitmap_A_rotated_90.png");
    test_draw_letter(LV_FREETYPE_FONT_RENDER_MODE_BITMAP, 'A', 1800, "draw/letter_bitmap_A_rotated_180.png");
    test_draw_letter(LV_FREETYPE_FONT_RENDER_MODE_BITMAP, 'g', 0, "draw/letter_bitmap_g_rotated_0.png");
    test_draw_letter(LV_FREETYPE_FONT_RENDER_MODE_BITMAP, 'g', 450, "draw/letter_bitmap_g_rotated_45.png");
    test_draw_letter(LV_FREETYPE_FONT_RENDER_MODE_BITMAP, 'g', 900, "draw/letter_bitmap_g_rotated_90.png");
    test_draw_letter(LV_FREETYPE_FONT_RENDER_MODE_BITMAP, 'g', 1800, "draw/letter_bitmap_g_rotated_180.png");
}

void test_draw_letter_outline(void)
{
    test_draw_letter(LV_FREETYPE_FONT_RENDER_MODE_OUTLINE, 'A', 0, "draw/letter_outline_A_rotated_0.png");
    test_draw_letter(LV_FREETYPE_FONT_RENDER_MODE_OUTLINE, 'A', 450, "draw/letter_outline_A_rotated_45.png");
    test_draw_letter(LV_FREETYPE_FONT_RENDER_MODE_OUTLINE, 'A', 900, "draw/letter_outline_A_rotated_90.png");
    test_draw_letter(LV_FREETYPE_FONT_RENDER_MODE_OUTLINE, 'A', 1800, "draw/letter_outline_A_rotated_180.png");
    test_draw_letter(LV_FREETYPE_FONT_RENDER_MODE_OUTLINE, 'g', 0, "draw/letter_outline_g_rotated_0.png");
    test_draw_letter(LV_FREETYPE_FONT_RENDER_MODE_OUTLINE, 'g', 450, "draw/letter_outline_g_rotated_45.png");
    test_draw_letter(LV_FREETYPE_FONT_RENDER_MODE_OUTLINE, 'g', 900, "draw/letter_outline_g_rotated_90.png");
    test_draw_letter(LV_FREETYPE_FONT_RENDER_MODE_OUTLINE, 'g', 1800, "draw/letter_outline_g_rotated_180.png");
}

static const void * test_imgfont_path_cb(const lv_font_t * font, uint32_t unicode, uint32_t unicode_next,
                                         int32_t * offset_y, void * user_data)
{
    LV_UNUSED(font);
    LV_UNUSED(unicode_next);
    if(offset_y) *offset_y = 0;
    if(unicode == 'X') return user_data;
    return NULL;
}

void test_draw_letter_image_format_pivot(void)
{
    /*
     * Regression test: vg_lite IMAGE format path was missing pivot in
     * lv_draw_image_dsc_t, causing image glyphs to rotate around (0,0).
     * Use screenshot comparison to detect pivot regression.
     */
    /* Create a properly aligned 20x20 red draw buf */
    lv_draw_buf_t * dbuf = lv_draw_buf_create_image(display_ifc(), 20, 20,
                                                    LV_COLOR_FORMAT_ARGB8888);
    TEST_ASSERT_NOT_NULL(dbuf);
    lv_draw_buf_mapping_t mapping;
    TEST_ASSERT_EQUAL(LV_RESULT_OK, lv_draw_buf_map(dbuf, NULL, LV_DRAW_BUF_ACCESS_WRITE, &mapping));
    for(int y = 0; y < 20; y++) {
        uint8_t * row = mapping.data + y * mapping.stride;
        for(int x = 0; x < 20; x++) {
            row[x * 4 + 0] = 0x00; /* B */
            row[x * 4 + 1] = 0x00; /* G */
            row[x * 4 + 2] = 0xFF; /* R */
            row[x * 4 + 3] = 0xFF; /* A */
        }
    }
    lv_draw_buf_unmap(&mapping);

    lv_font_t * imgfont = lv_imgfont_create(20, test_imgfont_path_cb, dbuf);
    TEST_ASSERT_NOT_NULL(imgfont);

    lv_obj_t * canvas = canvas_create(500, 360);
    /* Fill canvas white so anti-aliasing edges blend cleanly */
    lv_draw_buf_t * canvas_buf = lv_canvas_get_draw_buf(canvas);
    TEST_ASSERT_EQUAL(LV_RESULT_OK, lv_draw_buf_map(canvas_buf, NULL, LV_DRAW_BUF_ACCESS_WRITE, &mapping));
    for(uint32_t y = 0; y < canvas_buf->header.h; y++) {
        lv_memset(mapping.data + y * mapping.stride, 0xFF,
                  canvas_buf->header.w * lv_color_format_get_size(canvas_buf->header.cf));
    }
    lv_draw_buf_unmap(&mapping);

    lv_layer_t layer;
    lv_canvas_init_layer(canvas, &layer);

    lv_draw_letter_dsc_t dsc;
    lv_draw_letter_dsc_init(&dsc);
    dsc.font = imgfont;
    dsc.color = lv_color_hex(0xFFFFFF);
    dsc.unicode = 'X';

    /* Draw at multiple rotations to make pivot error clearly visible */
    const int32_t cx = 250, cy = 180, r = 60;
    for(int i = 0; i < 8; i++) {
        int32_t angle_deg = i * 45;
        int32_t x = cx + (lv_trigo_cos(angle_deg) * r / 32767);
        int32_t y = cy + (lv_trigo_sin(angle_deg) * r / 32767);
        dsc.rotation = (angle_deg + 90) * 10;
        lv_draw_letter(&layer, &dsc, &(lv_point_t) {
            .x = x, .y = y
        });
    }

    lv_canvas_finish_layer(canvas, &layer);

    TEST_ASSERT_EQUAL_SCREENSHOT("draw/letter_image_pivot.png");

    lv_draw_buf_destroy(dbuf);
    lv_imgfont_destroy(imgfont);
}

void test_draw_letter_by_glyph_id(void)
{
    lv_font_character_glyph_t glyph;
    TEST_ASSERT_TRUE(lv_font_get_character_glyph(&lv_font_montserrat_24, &glyph, 'R', 0));

    /*Draw the same letter as a character and as a glyph*/
    lv_obj_t * canvases[2];
    uint32_t i;
    for(i = 0; i < 2; i++) {
        canvases[i] = canvas_create(100, 100);
        lv_layer_t layer;
        lv_canvas_init_layer(canvases[i], &layer);

        lv_draw_letter_dsc_t dsc;
        lv_draw_letter_dsc_init(&dsc);
        TEST_ASSERT_EQUAL(LV_FONT_GLYPH_ID_NONE, dsc.glyph_id);
        dsc.font = &lv_font_montserrat_24;
        if(i == 0) {
            dsc.unicode = 'R';
        }
        else {
            dsc.glyph_id = glyph.glyph_id;
            dsc.pivot.x = glyph.adv_w / 2;
        }
        const lv_point_t points[] = {{30, 40}, {60, 70}};
        lv_draw_letter(&layer, &dsc, &points[0]);
        dsc.rotation = 600;
        lv_draw_letter(&layer, &dsc, &points[1]);
        lv_canvas_finish_layer(canvases[i], &layer);
    }

    lv_draw_buf_mapping_t maps[2];
    for(i = 0; i < 2; i++) {
        TEST_ASSERT_EQUAL(LV_RESULT_OK, lv_draw_buf_map(lv_canvas_get_draw_buf(canvases[i]), NULL, LV_DRAW_BUF_ACCESS_READ,
                                                        &maps[i]));
    }

    bool is_empty = true;
    uint32_t y;
    for(y = 0; y < 100; y++) {
        const uint8_t * row = &maps[0].data[y * maps[0].stride];
        TEST_ASSERT_EQUAL_MEMORY(row, &maps[1].data[y * maps[1].stride], 100 * 4);
        uint32_t x;
        for(x = 0; x < 100 * 4; x++) if(row[x]) is_empty = false;
    }
    TEST_ASSERT_FALSE(is_empty);

    for(i = 0; i < 2; i++) lv_draw_buf_unmap(&maps[i]);
}


#endif
