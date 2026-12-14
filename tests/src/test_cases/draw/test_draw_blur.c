#if LV_BUILD_TEST
#include "../lvgl.h"
#include "../../lvgl_private.h"


#include "unity/unity.h"

/* NanoVG's GPU rasterization produces blur edges that differ between architectures
 * beyond a usable tolerance, so it keeps a per-architecture reference set. The SW
 * renderer is architecture-stable and shares a single reference image. */
#if LV_USE_DRAW_NANOVG
    #ifndef NON_AMD64_BUILD
        #define REF_IMG_EXT ".nvg.lp64.png"
    #else
        #define REF_IMG_EXT ".nvg.lp32.png"
    #endif
#else
    #define REF_IMG_EXT ".png"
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

#define CANVAS_WIDTH 140
#define CANVAS_HEIGHT 100

static void small_canvas_render(const char * name_sub, lv_color_format_t cf, void * canvas_buf, int32_t blur_radius,
                                uint32_t corner_radius)
{
    lv_obj_t * canvas = lv_canvas_create(lv_screen_active());
    lv_canvas_set_buffer(canvas, lv_draw_buf_align(canvas_buf, cf), CANVAS_WIDTH, CANVAS_HEIGHT, cf);
    lv_canvas_fill_bg(canvas, lv_color_hex3(0xccc), LV_OPA_COVER);

    lv_layer_t layer;
    lv_canvas_init_layer(canvas, &layer);

    /*A label in the background*/
    lv_draw_label_dsc_t label_dsc;
    lv_draw_label_dsc_init(&label_dsc);
    label_dsc.color = lv_palette_main(LV_PALETTE_RED);
    label_dsc.font = &lv_font_montserrat_14;
    label_dsc.decor = LV_TEXT_DECOR_UNDERLINE;
    label_dsc.align = LV_TEXT_ALIGN_CENTER;
    label_dsc.text = "Lorem ipsum dolor sit amet, consectetur adipiscing elit. "
                     "Curabitur sed velit sed neque tristique sagittis vel et sapien.";

    lv_area_t label1_coords = {10, 10, CANVAS_WIDTH - 10, CANVAS_HEIGHT - 10};
    lv_draw_label(&layer, &label_dsc, &label1_coords);

    /*Blur the middle of the canvas*/
    lv_draw_blur_dsc_t blur_dsc;
    lv_draw_blur_dsc_init(&blur_dsc);
    blur_dsc.corner_radius = corner_radius;
    blur_dsc.blur_radius = blur_radius;

    lv_area_t fill_coords = {25, 20, CANVAS_WIDTH - 25, CANVAS_HEIGHT - 20};
    lv_draw_blur(&layer, &blur_dsc, &fill_coords);

    /*Draw a semi-transparent rectangle on the blurred area*/
    lv_draw_fill_dsc_t fill_dsc;
    lv_draw_fill_dsc_init(&fill_dsc);
    fill_dsc.color = lv_palette_lighten(LV_PALETTE_BLUE, 1);
    fill_dsc.radius = corner_radius;
    fill_dsc.opa = LV_OPA_30;

    lv_draw_fill(&layer, &fill_dsc, &fill_coords);

    /*Add label on the blurred area*/
    char buf[128];
    lv_snprintf(buf, sizeof(buf), "%s\nblur:%d", name_sub, blur_radius);

    lv_draw_label_dsc_init(&label_dsc);
    label_dsc.color = lv_color_black();
    label_dsc.font = &lv_font_montserrat_14;
    label_dsc.align = LV_TEXT_ALIGN_CENTER;
    label_dsc.text = buf;

    lv_area_t label2_coords = {30, 35, CANVAS_WIDTH - 30, CANVAS_HEIGHT - 35};
    lv_draw_label(&layer, &label_dsc, &label2_coords);

    lv_canvas_finish_layer(canvas, &layer);
}

void test_blur(void)
{
    static LV_ATTRIBUTE_MEM_ALIGN uint8_t canvas_buf[20][LV_TEST_WIDTH_TO_STRIDE(CANVAS_WIDTH,
                                                                                 4) * CANVAS_HEIGHT + LV_DRAW_BUF_ALIGN];
    uint32_t corner_radius_options[4] = {0, 4, 16, 32};
    uint32_t r;

    for(r = 0; r < 4; r++) {
        lv_obj_clean(lv_screen_active());

        uint32_t radius_current = corner_radius_options[r];
        small_canvas_render("l8", LV_COLOR_FORMAT_L8, canvas_buf[0], 6, radius_current);
        small_canvas_render("rgb565", LV_COLOR_FORMAT_RGB565, canvas_buf[1], 6, radius_current);
        small_canvas_render("rgb888", LV_COLOR_FORMAT_RGB888, canvas_buf[2], 6, radius_current);
        small_canvas_render("xrgb8888", LV_COLOR_FORMAT_XRGB8888, canvas_buf[3], 6, radius_current);
        small_canvas_render("argb8888", LV_COLOR_FORMAT_ARGB8888, canvas_buf[4], 6, radius_current);

        small_canvas_render("l8", LV_COLOR_FORMAT_L8, canvas_buf[5], 12, radius_current);
        small_canvas_render("rgb565", LV_COLOR_FORMAT_RGB565, canvas_buf[6], 12, radius_current);
        small_canvas_render("rgb888", LV_COLOR_FORMAT_RGB888, canvas_buf[7], 12, radius_current);
        small_canvas_render("xrgb8888", LV_COLOR_FORMAT_XRGB8888, canvas_buf[8], 12, radius_current);
        small_canvas_render("argb8888", LV_COLOR_FORMAT_ARGB8888, canvas_buf[9], 12, radius_current);

        small_canvas_render("l8", LV_COLOR_FORMAT_L8, canvas_buf[10], 24, radius_current);
        small_canvas_render("rgb565", LV_COLOR_FORMAT_RGB565, canvas_buf[11], 24, radius_current);
        small_canvas_render("rgb888", LV_COLOR_FORMAT_RGB888, canvas_buf[12], 24, radius_current);
        small_canvas_render("xrgb8888", LV_COLOR_FORMAT_XRGB8888, canvas_buf[13], 24, radius_current);
        small_canvas_render("argb8888", LV_COLOR_FORMAT_ARGB8888, canvas_buf[14], 24, radius_current);

        small_canvas_render("l8", LV_COLOR_FORMAT_L8, canvas_buf[15], 60, radius_current);
        small_canvas_render("rgb565", LV_COLOR_FORMAT_RGB565, canvas_buf[16], 60, radius_current);
        small_canvas_render("rgb888", LV_COLOR_FORMAT_RGB888, canvas_buf[17], 60, radius_current);
        small_canvas_render("xrgb8888", LV_COLOR_FORMAT_XRGB8888, canvas_buf[18], 60, radius_current);
        small_canvas_render("argb8888", LV_COLOR_FORMAT_ARGB8888, canvas_buf[19], 60, radius_current);

        char buf[128];
        lv_snprintf(buf, sizeof(buf), "draw/draw_blur_corner_%u" REF_IMG_EXT, radius_current);
        TEST_ASSERT_EQUAL_SCREENSHOT(buf);
    }
}

#if LV_USE_DRAW_SW_GLASS && !LV_USE_DRAW_NANOVG && !LV_USE_DRAW_VG_LITE
static void apply_glass(lv_obj_t * canvas, const lv_area_t * area, const lv_glass_dsc_t * glass, int32_t radius,
                        lv_blur_quality_t quality)
{
    lv_layer_t layer;
    lv_canvas_init_layer(canvas, &layer);
    lv_draw_blur_dsc_t dsc;
    lv_draw_blur_dsc_init(&dsc);
    dsc.blur_radius = 24;
    dsc.corner_radius = radius;
    dsc.quality = quality;
    dsc.glass = glass;
    lv_draw_blur(&layer, &dsc, area);
    lv_canvas_finish_layer(canvas, &layer);
}
#endif

void test_glass_keeps_thin_lines_at_every_tile_phase(void)
{
#if LV_USE_DRAW_SW_GLASS && !LV_USE_DRAW_NANOVG && !LV_USE_DRAW_VG_LITE
    LV_DRAW_BUF_DEFINE_STATIC(buf, 32, 8, LV_COLOR_FORMAT_XRGB8888);
    LV_DRAW_BUF_INIT_STATIC(buf);
    lv_obj_t * canvas = lv_canvas_create(lv_screen_active());
    lv_canvas_set_draw_buf(canvas, &buf);
    const lv_area_t area = {0, 0, 31, 7};
    uint32_t scratch[32 * 8 * 3 / 2 + 32];
    lv_glass_dsc_t glass;
    lv_glass_dsc_init(&glass, scratch, sizeof(scratch));

    /*A comb of white lines shifted a pixel at a time has constant energy.
     *Sampling a single pixel per tile alternates between black and white. */
    for(int32_t phase = 0; phase < 4; phase++) {
        lv_canvas_fill_bg(canvas, lv_color_black(), LV_OPA_COVER);
        for(int32_t x = phase; x < 32; x += 4) {
            for(int32_t y = 0; y < 8; y++) {
                lv_canvas_set_px(canvas, x, y, lv_color_white(), LV_OPA_COVER);
            }
        }
        apply_glass(canvas, &area, &glass, 0, LV_BLUR_QUALITY_AUTO);
        for(int32_t x = 0; x < 32; x++) {
            TEST_ASSERT_UINT8_WITHIN(1, 64, lv_canvas_get_px(canvas, x, 4).red);
        }
    }
#endif
}

void test_glass_buffer_size_and_partial_tiles(void)
{
#if LV_USE_DRAW_SW_GLASS && !LV_USE_DRAW_NANOVG && !LV_USE_DRAW_VG_LITE
    LV_DRAW_BUF_DEFINE_STATIC(buf, 17, 9, LV_COLOR_FORMAT_RGB888);
    LV_DRAW_BUF_INIT_STATIC(buf);
    lv_obj_t * canvas = lv_canvas_create(lv_screen_active());
    lv_canvas_set_draw_buf(canvas, &buf);
    const lv_area_t area = {0, 0, 16, 8};
    uint32_t scratch[(17 * 9 * 3 + 1) / 2 + 17 + 1];
    lv_glass_dsc_t glass;
    lv_glass_dsc_init(&glass, scratch, sizeof(scratch));
    glass.tint_color = lv_color_hex(0x125643);
    glass.tint_opa = LV_OPA_COVER;
    lv_blur_quality_t quality[] = {LV_BLUR_QUALITY_AUTO, LV_BLUR_QUALITY_SPEED, LV_BLUR_QUALITY_PRECISION};

    for(uint32_t i = 0; i < 3; i++) {
        uint32_t size = lv_glass_buf_size(17, 9, 24, quality[i]);
        TEST_ASSERT_GREATER_THAN_UINT32(0, size);
        TEST_ASSERT_LESS_THAN_UINT32(sizeof(scratch), size);
        lv_canvas_fill_bg(canvas, lv_color_white(), LV_OPA_COVER);
        glass.buf_size = size - 1;
        apply_glass(canvas, &area, &glass, 0, quality[i]);
        TEST_ASSERT_EQUAL_UINT8(255, lv_canvas_get_px(canvas, 0, 0).red);

        glass.buf_size = size;
        scratch[size / 4] = 0xdeadbeef;
        apply_glass(canvas, &area, &glass, 0, quality[i]);
        TEST_ASSERT_EQUAL_UINT32(0xdeadbeef, scratch[size / 4]);
        lv_color32_t last = lv_canvas_get_px(canvas, 16, 8);
        TEST_ASSERT_EQUAL_UINT8(0x12, last.red);
        TEST_ASSERT_EQUAL_UINT8(0x56, last.green);
        TEST_ASSERT_EQUAL_UINT8(0x43, last.blue);
    }
    TEST_ASSERT_EQUAL_UINT32(0, lv_glass_buf_size(65536, 65536, 24, LV_BLUR_QUALITY_PRECISION));
#endif
}

void test_glass_preserves_coverage_and_excludes_hidden_colors(void)
{
#if LV_USE_DRAW_SW_GLASS && !LV_USE_DRAW_NANOVG && !LV_USE_DRAW_VG_LITE
    LV_DRAW_BUF_DEFINE_STATIC(buf, 8, 4, LV_COLOR_FORMAT_ARGB8888);
    LV_DRAW_BUF_INIT_STATIC(buf);
    lv_obj_t * canvas = lv_canvas_create(lv_screen_active());
    lv_canvas_set_draw_buf(canvas, &buf);
    uint32_t scratch[8 * 4 * 3 / 2 + 8];
    lv_glass_dsc_t glass;
    lv_glass_dsc_init(&glass, scratch, sizeof(scratch));
    const lv_area_t area = {0, 0, 7, 3};
    for(int32_t y = 0; y < 4; y++) {
        for(int32_t x = 0; x < 8; x++) {
            lv_canvas_set_px(canvas, x, y, lv_color_hex(x % 2 ? 0xff0000 : 0x0000ff), x % 2 ? 128 : 0);
        }
    }
    apply_glass(canvas, &area, &glass, 0, LV_BLUR_QUALITY_AUTO);
    lv_color32_t red = lv_canvas_get_px(canvas, 3, 2);
    TEST_ASSERT_EQUAL_UINT8(255, red.red);
    TEST_ASSERT_EQUAL_UINT8(0, red.blue);
    TEST_ASSERT_EQUAL_UINT8(128, red.alpha);
    TEST_ASSERT_EQUAL_UINT8(0, lv_canvas_get_px(canvas, 4, 2).alpha);
#endif
}

void test_glass_moves_highlight_without_moving_rounded_mask(void)
{
#if LV_USE_DRAW_SW_GLASS && !LV_USE_DRAW_NANOVG && !LV_USE_DRAW_VG_LITE
    LV_DRAW_BUF_DEFINE_STATIC(buf, 40, 24, LV_COLOR_FORMAT_XRGB8888);
    LV_DRAW_BUF_INIT_STATIC(buf);
    lv_obj_t * canvas = lv_canvas_create(lv_screen_active());
    lv_canvas_set_draw_buf(canvas, &buf);
    const lv_area_t area = {1, 1, 38, 22};
    uint32_t scratch[10 * 6 * 3 / 2 + 10];
    lv_glass_dsc_t glass;
    lv_glass_dsc_init(&glass, scratch, sizeof(scratch));
    glass.highlight_opa = LV_OPA_COVER;
    glass.edge_width = 4;
    glass.refraction = 6;
    glass.saturation = -100;
    for(int32_t i = 0; i < 2; i++) {
        glass.light_angle = i ? 270 : 90;
        lv_canvas_fill_bg(canvas, lv_color_hex(0x4080c0), LV_OPA_COVER);
        apply_glass(canvas, &area, &glass, 8, LV_BLUR_QUALITY_AUTO);
        TEST_ASSERT_EQUAL_UINT8(0x40, lv_canvas_get_px(canvas, 1, 1).red);
        TEST_ASSERT_EQUAL_UINT8(0x40, lv_canvas_get_px(canvas, 20, 0).red);
        lv_color32_t center = lv_canvas_get_px(canvas, 20, 12);
        TEST_ASSERT_EQUAL_UINT8(center.red, center.green);
        TEST_ASSERT_EQUAL_UINT8(center.blue, center.green);
        TEST_ASSERT_GREATER_THAN_UINT8(center.red, lv_canvas_get_px(canvas, 20, i ? 1 : 22).red);
        TEST_ASSERT_LESS_THAN_UINT8(center.red, lv_canvas_get_px(canvas, 20, i ? 22 : 1).red);
    }
#endif
}

void test_glass_dispersion_separates_channels_only_at_the_rim(void)
{
#if LV_USE_DRAW_SW_GLASS && !LV_USE_DRAW_NANOVG && !LV_USE_DRAW_VG_LITE
    LV_DRAW_BUF_DEFINE_STATIC(buf, 32, 24, LV_COLOR_FORMAT_XRGB8888);
    LV_DRAW_BUF_INIT_STATIC(buf);
    lv_obj_t * canvas = lv_canvas_create(lv_screen_active());
    lv_canvas_set_draw_buf(canvas, &buf);
    const lv_area_t area = {0, 0, 31, 23};
    uint32_t scratch[80];
    lv_glass_dsc_t glass;
    lv_glass_dsc_init(&glass, scratch, sizeof(scratch));
    glass.edge_width = 6;
    glass.refraction = 14;
    glass.edge_clarity = LV_OPA_COVER;
    glass.dispersion = 6;

    /*A white lower half puts a sharp horizontal boundary under the top rim.
     *Only the blue ray reaches into the white part at the top edge. */
    lv_canvas_fill_bg(canvas, lv_color_black(), LV_OPA_COVER);
    for(int32_t y = 12; y < 24; y++) {
        for(int32_t x = 0; x < 32; x++) {
            lv_canvas_set_px(canvas, x, y, lv_color_white(), LV_OPA_COVER);
        }
    }
    apply_glass(canvas, &area, &glass, 0, LV_BLUR_QUALITY_AUTO);
    lv_color32_t edge = lv_canvas_get_px(canvas, 16, 0);
    TEST_ASSERT_GREATER_THAN_UINT8(200, edge.blue);
    TEST_ASSERT_LESS_THAN_UINT8(40, edge.red);
    lv_color32_t center = lv_canvas_get_px(canvas, 16, 12);
    TEST_ASSERT_EQUAL_UINT8(center.red, center.green);
    TEST_ASSERT_EQUAL_UINT8(center.green, center.blue);
#endif
}

void test_glass_refraction_samples_inward_from_the_original_panel(void)
{
#if LV_USE_DRAW_SW_GLASS && !LV_USE_DRAW_NANOVG && !LV_USE_DRAW_VG_LITE
    LV_DRAW_BUF_DEFINE_STATIC(buf, 32, 16, LV_COLOR_FORMAT_RGB565);
    LV_DRAW_BUF_INIT_STATIC(buf);
    lv_obj_t * canvas = lv_canvas_create(lv_screen_active());
    lv_canvas_set_draw_buf(canvas, &buf);
    const lv_area_t area = {0, 0, 31, 15};
    uint32_t scratch[56];
    lv_glass_dsc_t glass;
    lv_glass_dsc_init(&glass, scratch, sizeof(scratch));
    glass.edge_width = 6;
    glass.refraction = 16;
    glass.edge_clarity = LV_OPA_70;
    lv_canvas_fill_bg(canvas, lv_color_black(), LV_OPA_COVER);
    for(int32_t y = 0; y < 16; y++) {
        for(int32_t x = 12; x < 20; x++) lv_canvas_set_px(canvas, x, y, lv_color_white(), LV_OPA_COVER);
    }
    apply_glass(canvas, &area, &glass, 0, LV_BLUR_QUALITY_AUTO);
    uint8_t left = lv_canvas_get_px(canvas, 0, 8).red;
    uint8_t right = lv_canvas_get_px(canvas, 31, 8).red;
    TEST_ASSERT_EQUAL_UINT8(left, right);
    TEST_ASSERT_GREATER_THAN_UINT8(lv_canvas_get_px(canvas, 6, 8).red, left);
#endif
}

#if LV_USE_DRAW_SW_GLASS
static void check_glass_event(lv_event_t * e)
{
    lv_draw_dsc_t * base = lv_event_get_draw_dsc(e);
    if(lv_draw_dsc_get_type(base) != LV_DRAW_DSC_TYPE_BLUR) return;
    lv_draw_blur_dsc_t * blur = lv_draw_dsc_get_blur_dsc(base);
    const lv_glass_dsc_t ** found = lv_event_get_user_data(e);
    *found = blur->glass;
    TEST_ASSERT_EQUAL_INT32(9, blur->corner_radius);
}
#endif

void test_glass_style_supplies_backdrop_descriptor_and_radius(void)
{
#if LV_USE_DRAW_SW_GLASS
    static uint32_t scratch[128];
    static lv_glass_dsc_t glass;
    lv_glass_dsc_init(&glass, scratch, sizeof(scratch));
    lv_obj_t * obj = lv_obj_create(lv_screen_active());
    lv_obj_remove_style_all(obj);
    lv_obj_set_size(obj, 40, 24);
    lv_obj_set_style_radius(obj, 9, 0);
    lv_obj_set_style_blur_radius(obj, 24, 0);
    lv_obj_set_style_blur_backdrop(obj, true, 0);
    lv_obj_set_style_blur_glass(obj, &glass, 0);
    const lv_glass_dsc_t * found = NULL;
    lv_obj_set_send_draw_dsc_events(obj, true);
    lv_obj_add_event_cb(obj, check_glass_event, LV_EVENT_DRAW_DSC_BEGIN, &found);
    lv_refr_now(NULL);
    TEST_ASSERT_EQUAL_PTR(&glass, found);
    lv_obj_set_style_blur_glass(obj, NULL, 0);
    TEST_ASSERT_NULL(lv_obj_get_style_blur_glass(obj, LV_PART_MAIN));
    lv_obj_delete(obj);
#endif
}

#endif
