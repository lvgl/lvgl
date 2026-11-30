#if LV_BUILD_TEST
#include "../lvgl.h"

#include "unity/unity.h"

void setUp(void)
{
    /* Function run before every test */
}

void tearDown(void)
{
    /* Function run after every test */
    lv_obj_clean(lv_screen_active());
}

void test_func_1(void)
{
    lv_obj_set_flex_flow(lv_screen_active(), LV_FLEX_FLOW_ROW_WRAP);

    LV_IMAGE_DECLARE(test_RGB565_RLE_align64);
    lv_obj_t * obj;

    /*Larger bg image*/
    obj = lv_obj_create(lv_screen_active());
    lv_obj_set_size(obj, 60, 40);
    lv_obj_set_style_bg_image_src(obj, &test_RGB565_RLE_align64, 0);
    lv_obj_set_style_radius(obj, 0, 0);

    obj = lv_obj_create(lv_screen_active());
    lv_obj_set_size(obj, 60, 40);
    lv_obj_set_style_bg_image_src(obj, &test_RGB565_RLE_align64, 0);
    lv_obj_set_style_radius(obj, 20, 0);

    /*Smaller bg image*/
    obj = lv_obj_create(lv_screen_active());
    lv_obj_set_size(obj, 200, 100);
    lv_obj_set_style_bg_image_src(obj, &test_RGB565_RLE_align64, 0);
    lv_obj_set_style_radius(obj, 0, 0);

    obj = lv_obj_create(lv_screen_active());
    lv_obj_set_size(obj, 200, 100);
    lv_obj_set_style_bg_image_src(obj, &test_RGB565_RLE_align64, 0);
    lv_obj_set_style_radius(obj, 20, 0);

    /*Smaller bg image tiled*/
    obj = lv_obj_create(lv_screen_active());
    lv_obj_set_size(obj, 200, 100);
    lv_obj_set_style_bg_image_src(obj, &test_RGB565_RLE_align64, 0);
    lv_obj_set_style_radius(obj, 0, 0);
    lv_obj_set_style_bg_image_tiled(obj, true, 0);

    obj = lv_obj_create(lv_screen_active());
    lv_obj_set_size(obj, 200, 100);
    lv_obj_set_style_bg_image_src(obj, &test_RGB565_RLE_align64, 0);
    lv_obj_set_style_radius(obj, 20, 0);
    lv_obj_set_style_bg_image_tiled(obj, true, 0);

    /*Smaller bg image tiled and opacity*/
    obj = lv_obj_create(lv_screen_active());
    lv_obj_set_size(obj, 200, 100);
    lv_obj_set_style_bg_image_src(obj, &test_RGB565_RLE_align64, 0);
    lv_obj_set_style_radius(obj, 0, 0);
    lv_obj_set_style_bg_image_tiled(obj, true, 0);
    lv_obj_set_style_bg_image_opa(obj, LV_OPA_50, 0);

    obj = lv_obj_create(lv_screen_active());
    lv_obj_set_size(obj, 200, 100);
    lv_obj_set_style_bg_image_src(obj, &test_RGB565_RLE_align64, 0);
    lv_obj_set_style_radius(obj, 20, 0);
    lv_obj_set_style_bg_image_tiled(obj, true, 0);
    lv_obj_set_style_bg_image_opa(obj, LV_OPA_50, 0);
#if LV_BIN_DECODER_RAM_LOAD
    TEST_ASSERT_EQUAL_SCREENSHOT("draw/bg_image_1.png");
#endif
}

/* See issue #9974: a recolored background image must be clipped by the radius too */
void test_bg_image_recolor_with_radius(void)
{
#if LV_USE_DRAW_NANOVG
    TEST_IGNORE_MESSAGE("The renderer does not support a clip radius for repeated images");
#else
    /*The opaque source is defined here instead of using a compressed test image: those
     *need LV_BIN_DECODER_RAM_LOAD, which is not enabled in every test configuration.
     *A solid red 2x2 image also makes the recolored interior color predictable. Store
     *each RGB565 pixel in native byte order so it stays red on big-endian systems too.*/
#if LV_BIG_ENDIAN_SYSTEM
    static const uint8_t red_px[2 * 2 * 2] = {0xF8, 0x00, 0xF8, 0x00, 0xF8, 0x00, 0xF8, 0x00};
#else
    static const uint8_t red_px[2 * 2 * 2] = {0x00, 0xF8, 0x00, 0xF8, 0x00, 0xF8, 0x00, 0xF8};
#endif
    static lv_image_dsc_t red_img = {
        .header = {.magic = LV_IMAGE_HEADER_MAGIC, .cf = LV_COLOR_FORMAT_RGB565, .w = 2, .h = 2, .stride = 2 * 2},
        .data_size = sizeof(red_px),
        .data = red_px,
    };
    LV_IMAGE_DECLARE(test_RGB565A8_NONE_align64);

    /*Use a dedicated root so the test is independent of the screen's layout*/
    lv_obj_t * root = lv_obj_create(lv_screen_active());
    lv_obj_remove_style_all(root);
    lv_obj_set_size(root, 120, 60);
    lv_obj_set_style_bg_color(root, lv_color_hex(0xff0000), 0);
    lv_obj_set_style_bg_opa(root, LV_OPA_COVER, 0);

    const void * sources[] = {&red_img, &test_RGB565A8_NONE_align64};
    for(int32_t i = 0; i < 2; i++) {
        lv_obj_t * obj = lv_obj_create(root);
        lv_obj_remove_style_all(obj);
        lv_obj_set_pos(obj, 10 + i * 60, 10);
        lv_obj_set_size(obj, 40, 40);
        lv_obj_set_style_radius(obj, LV_RADIUS_CIRCLE, 0);
        lv_obj_set_style_bg_opa(obj, LV_OPA_COVER, 0);
        lv_obj_set_style_bg_color(obj, lv_color_hex(0x0000ff), 0);
        lv_obj_set_style_bg_image_src(obj, sources[i], 0);
        lv_obj_set_style_bg_image_tiled(obj, true, 0);
        lv_obj_set_style_bg_image_recolor(obj, lv_color_hex(0x00ff00), 0);
        lv_obj_set_style_bg_image_recolor_opa(obj, LV_OPA_50, 0);
    }

    lv_obj_update_layout(root);

    lv_draw_buf_t * snap = lv_snapshot_take(root, LV_COLOR_FORMAT_ARGB8888);
    TEST_ASSERT_NOT_NULL(snap);

    /*Copy the pixels before asserting so a failed assertion cannot leak the snapshot.
     *The draw buffer is opaque, so the CPU reads a mapping of the area it needs.*/
    lv_draw_buf_mapping_t mapping;
    TEST_ASSERT_EQUAL(LV_RESULT_OK, lv_draw_buf_map(snap, NULL, LV_DRAW_BUF_ACCESS_READ, &mapping));

    uint8_t corner_px[2][3];
    for(int32_t i = 0; i < 2; i++) {
        const uint8_t * px = lv_draw_buf_mapping_goto_xy(&mapping, 11 + i * 60, 11);
        TEST_ASSERT_NOT_NULL(px);
        lv_memcpy(corner_px[i], px, sizeof(corner_px[i]));
    }
    uint8_t center_px[3];
    const uint8_t * center = lv_draw_buf_mapping_goto_xy(&mapping, 30, 30);
    TEST_ASSERT_NOT_NULL(center);
    lv_memcpy(center_px, center, sizeof(center_px));

    lv_draw_buf_unmap(&mapping);
    lv_draw_buf_destroy(snap);

    for(int32_t i = 0; i < 2; i++) {
        /*The corners are outside the circles, so the red background must be visible there.
         *ARGB8888 byte order: [B, G, R, A]; red = B=0, G=0, R=255.*/
        TEST_ASSERT_EQUAL_UINT8(0,   corner_px[i][0]);
        TEST_ASSERT_EQUAL_UINT8(0,   corner_px[i][1]);
        TEST_ASSERT_EQUAL_UINT8(255, corner_px[i][2]);
    }

    /*Only the opaque image can be used for an interior-pixel check: the RGB565A8 image
     *is partly transparent (alpha = 0 in most pixels), so its center legitimately shows
     *the object's background color. The opaque center must not be that blue background,
     *which proves the image was actually drawn. Exact recolored values are renderer-
     *specific, so they are deliberately not checked here.*/
    TEST_ASSERT_FALSE_MESSAGE(center_px[0] == 255 && center_px[1] == 0 && center_px[2] == 0,
                              "center of the opaque circle is the object's blue background: the recolored image was not drawn");
#endif
}

#endif
