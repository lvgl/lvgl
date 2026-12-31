#if LV_BUILD_TEST
#include "../lvgl.h"
#include "../../lvgl_private.h"


#include "unity/unity.h"

/*The interface of the buffers that the default display draws*/
static inline const lv_draw_buf_interface_t * display_ifc(void)
{
    return lv_display_get_draw_buf_interface(lv_display_get_default());
}

static lv_draw_buf_t * g_img;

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
    lv_draw_buf_destroy(g_img);
    g_img = NULL;
}

static void canvas_basic_render(uint8_t * canvas_buf, uint32_t buf_size, lv_color_format_t render_cf,
                                const char * name_main, const char * name_sub)
{
    lv_obj_t * canvas = lv_canvas_create(lv_screen_active());
    lv_canvas_set_buffer(canvas, canvas_buf, buf_size, 180, 180, render_cf);

    lv_canvas_fill_bg(canvas, lv_palette_lighten(LV_PALETTE_LIGHT_BLUE, 2), LV_OPA_COVER);

    lv_layer_t layer;
    lv_canvas_init_layer(canvas, &layer);

    lv_area_t area;
    char txt[64];
    lv_snprintf(txt, sizeof(txt), "%s_to_%s", name_main, name_sub);
    lv_draw_label_dsc_t label_dsc;
    lv_draw_label_dsc_init(&label_dsc);
    label_dsc.text = txt;

    area.x1 = 3;
    area.x2 = 180;
    area.y1 = 5;
    area.y2 = 25;
    lv_draw_label(&layer, &label_dsc, &area);

    lv_draw_rect_dsc_t rect_dsc;
    lv_draw_rect_dsc_init(&rect_dsc);
    rect_dsc.radius = 10;
    rect_dsc.bg_color = lv_palette_main(LV_PALETTE_RED);
    rect_dsc.bg_opa = LV_OPA_COVER;
    rect_dsc.outline_color = lv_palette_main(LV_PALETTE_INDIGO);
    rect_dsc.outline_width = 10;
    rect_dsc.outline_pad = -5;
    rect_dsc.outline_opa = LV_OPA_60;
    rect_dsc.shadow_color = lv_palette_main(LV_PALETTE_ORANGE);
    rect_dsc.shadow_width = 10;
    rect_dsc.shadow_offset_x = 5;
    rect_dsc.shadow_offset_y = 10;

    area.x1 = 10;
    area.x2 = 170;
    area.y1 = 30;
    area.y2 = 60;

    lv_draw_rect(&layer, &rect_dsc, &area);

    area.y1 = 80;
    area.y2 = 110;

    rect_dsc.bg_grad.dir = LV_GRAD_DIR_HOR;
    rect_dsc.bg_grad.stops_count = 2;
    rect_dsc.bg_grad.stops[0].color = lv_palette_main(LV_PALETTE_RED);
    rect_dsc.bg_grad.stops[0].opa = LV_OPA_COVER;
    rect_dsc.bg_grad.stops[0].frac = 0;
    rect_dsc.bg_grad.stops[1].color = lv_palette_main(LV_PALETTE_GREEN);
    rect_dsc.bg_grad.stops[1].opa = LV_OPA_COVER;
    rect_dsc.bg_grad.stops[1].frac = 255;

    lv_draw_rect(&layer, &rect_dsc, &area);

    area.y1 = 130;
    area.y2 = 160;
    rect_dsc.bg_grad.stops[0].opa = LV_OPA_30;

    lv_draw_rect(&layer, &rect_dsc, &area);

    lv_canvas_finish_layer(canvas, &layer);

    lv_obj_delete(canvas);
}

static void canvas_blend_test(lv_obj_t  * canvas_large, uint8_t * small_buf, uint32_t small_buf_size,
                              const char * name_main, const char * name_sub, lv_color_format_t small_render_cf,
                              uint32_t idx)
{
    /*The previous image wraps the same memory*/
    lv_draw_buf_destroy(g_img);
    canvas_basic_render(small_buf, small_buf_size, small_render_cf, name_main, name_sub);

    /*Draw what was rendered into the memory as an image of the same format*/
    /*With the stride the canvas imported the memory with*/
    const lv_draw_buf_interface_t * ifc = display_ifc();
    g_img = lv_draw_buf_import(ifc, small_buf, small_buf_size, 180, 180, small_render_cf,
                               lv_draw_buf_get_stride(ifc, 180, small_render_cf),
                               LV_DRAW_BUF_IMPORT_FLAG_READ_ONLY);
    TEST_ASSERT_NOT_NULL(g_img);

    lv_draw_image_dsc_t dsc;
    lv_draw_image_dsc_init(&dsc);
    dsc.src = g_img;
    lv_draw_image_dsc_t * img_dsc = &dsc;

    lv_area_t area;
    area.x1 = (idx % 2) * 380 + 10;
    area.x2 = area.x1 + 179;
    area.y1 = (idx / 2) * 190 + 10;
    area.y2 = area.y1 + 179;

    lv_layer_t layer;

    img_dsc->opa = LV_OPA_COVER;
    lv_canvas_init_layer(canvas_large, &layer);
    lv_draw_image(&layer, img_dsc, &area);
    lv_canvas_finish_layer(canvas_large, &layer);

    lv_area_move(&area, 190, 0);

    img_dsc->opa = LV_OPA_50;
    lv_canvas_init_layer(canvas_large, &layer);
    lv_draw_image(&layer, img_dsc, &area);
    lv_canvas_finish_layer(canvas_large, &layer);

    lv_image_cache_drop(g_img);
}

static void canvas_draw(const char * name, lv_color_format_t large_render_cf)
{
    lv_obj_clean(lv_screen_active());

    static uint8_t canvas_buf[LV_TEST_WIDTH_TO_STRIDE(180, 4) * 180 + LV_DRAW_BUF_ALIGN];

    static uint8_t canvas2_buf[LV_TEST_WIDTH_TO_STRIDE(768, 4) * 390 + LV_DRAW_BUF_ALIGN];
    lv_obj_t * canvas2 = lv_canvas_create(lv_screen_active());
    lv_canvas_set_buffer(canvas2, canvas2_buf, sizeof(canvas2_buf), 768, 390, large_render_cf);
    lv_canvas_fill_bg(canvas2, lv_palette_lighten(LV_PALETTE_BLUE_GREY, 2), LV_OPA_COVER);

    /*The canvas wraps the memory from its first aligned address, so the image is imported from there too*/
    const lv_uintptr_t align = lv_draw_buf_get_align(display_ifc());
    uint8_t * small_buf = (uint8_t *)LV_ROUND_UP((lv_uintptr_t)canvas_buf, align);
    const uint32_t small_buf_size = sizeof(canvas_buf) - (uint32_t)(small_buf - canvas_buf);

    canvas_blend_test(canvas2, small_buf, small_buf_size, "rgb565", name, LV_COLOR_FORMAT_RGB565, 0);
    canvas_blend_test(canvas2, small_buf, small_buf_size, "rgb888", name, LV_COLOR_FORMAT_RGB888, 1);
    canvas_blend_test(canvas2, small_buf, small_buf_size, "xrgb8888", name, LV_COLOR_FORMAT_XRGB8888, 2);
    canvas_blend_test(canvas2, small_buf, small_buf_size, "argb8888", name, LV_COLOR_FORMAT_ARGB8888, 3);

    char fn_buf[64];
    lv_snprintf(fn_buf, sizeof(fn_buf), "draw/blend_to_%s.png", name);
    TEST_ASSERT_EQUAL_SCREENSHOT(fn_buf);
}

void test_xrgb8888(void)
{
    canvas_draw("xrgb8888", LV_COLOR_FORMAT_XRGB8888);
}

void test_argb8888(void)
{
    canvas_draw("argb8888", LV_COLOR_FORMAT_ARGB8888);
}

void test_rgb888(void)
{
    canvas_draw("rgb888", LV_COLOR_FORMAT_RGB888);
}

void test_rgb565(void)
{
    canvas_draw("rgb565", LV_COLOR_FORMAT_RGB565);
}

void test_argb8888_transparent_blend_to_rgb565(void)
{
#if LV_USE_DRAW_SW && LV_DRAW_SW_SUPPORT_RGB565 && LV_DRAW_SW_SUPPORT_ARGB8888
    /*Blend gray (16, 32, 16 in RGB565) over (12, 24, 12).*/
    static const struct {
        lv_blend_mode_t mode;
        uint16_t opaque;
        uint16_t half;
        uint16_t black;
    } cases[] = {
        { LV_BLEND_MODE_ADDITIVE,    0xe71c, 0xa514, 0x630c },
        { LV_BLEND_MODE_SUBTRACTIVE, 0x0000, 0x3186, 0x630c },
        { LV_BLEND_MODE_MULTIPLY,    0x3186, 0x4a49, 0x0000 },
        { LV_BLEND_MODE_DIFFERENCE,  0x2104, 0x4208, 0x630c },
    };
    const lv_color32_t src[2][3] = {
        { { 128, 128, 128, 0 }, { 128, 128, 128, 255 }, { 0, 0, 0, 0 } },
        { { 128, 128, 128, 128 }, { 0, 0, 0, 255 }, { 0, 0, 0, 0 } },
    };

    for(size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); i++) {
        uint16_t dest[2][3] = { { 0x630c, 0x630c, 0xa55a }, { 0x630c, 0x630c, 0x5aa5 } };
        lv_draw_sw_blend_image_dsc_t dsc = { 0 };
        dsc.dest_buf = dest;
        dsc.dest_w = 2;
        dsc.dest_h = 2;
        dsc.dest_stride = sizeof(dest[0]);
        dsc.src_buf = src;
        dsc.src_stride = sizeof(src[0]);
        dsc.src_color_format = LV_COLOR_FORMAT_ARGB8888;
        dsc.opa = LV_OPA_COVER;
        dsc.blend_mode = cases[i].mode;
        lv_draw_sw_blend_image_to_rgb565(&dsc);

        TEST_ASSERT_EQUAL_HEX16(0x630c, dest[0][0]);
        TEST_ASSERT_EQUAL_HEX16(cases[i].opaque, dest[0][1]);
        TEST_ASSERT_EQUAL_HEX16(cases[i].half, dest[1][0]);
        TEST_ASSERT_EQUAL_HEX16(cases[i].black, dest[1][1]);
        TEST_ASSERT_EQUAL_HEX16(0xa55a, dest[0][2]);
        TEST_ASSERT_EQUAL_HEX16(0x5aa5, dest[1][2]);
    }
#else
    TEST_IGNORE_MESSAGE("Requires software rendering with ARGB8888 and RGB565 support");
#endif
}

#endif
