#if LV_BUILD_TEST
#include "../lvgl.h"

#include "unity/unity.h"

/* A wide source scaled far down: the source coordinate of a destination pixel
 * is `base + ((step * x) >> 8)`, where the step grows as the scale shrinks and
 * x reaches the image's own width, so the product has to be computed in 64 bit.
 * Rendered under the sanitizers these cases read outside the image if it isn't. */

static lv_image_dsc_t dsc;
static uint8_t * data;

void setUp(void)
{
    data = NULL;
}

void tearDown(void)
{
    lv_obj_clean(lv_screen_active());
    lv_free(data);
    data = NULL;
}

static lv_obj_t * image_create(int32_t w, int32_t h, lv_color_format_t cf)
{
    uint32_t stride = w * (cf == LV_COLOR_FORMAT_ARGB8888 ? 4 : 2);
    uint32_t size = stride * h + (cf == LV_COLOR_FORMAT_RGB565A8 ? (uint32_t)w * h : 0);

    data = lv_malloc(size);
    TEST_ASSERT_NOT_NULL(data);
    lv_memset(data, 0x5a, size);

    lv_memzero(&dsc, sizeof(dsc));
    dsc.header.magic = LV_IMAGE_HEADER_MAGIC;
    dsc.header.cf = cf;
    dsc.header.w = w;
    dsc.header.h = h;
    dsc.header.stride = stride;
    dsc.data = data;
    dsc.data_size = size;

    lv_obj_t * img = lv_image_create(lv_screen_active());
    lv_image_set_src(img, &dsc);
    lv_obj_center(img);
    return img;
}

void test_draw_sw_transform_scale_down_wide_image_rgb565a8(void)
{
    lv_obj_t * img = image_create(1024, 8, LV_COLOR_FORMAT_RGB565A8);
    lv_image_set_scale(img, 2); /*About 1%*/
    lv_refr_now(NULL);
}

void test_draw_sw_transform_scale_down_wide_image_rgb565(void)
{
    lv_obj_t * img = image_create(2048, 4, LV_COLOR_FORMAT_RGB565);
    lv_image_set_scale(img, 4);
    lv_image_set_rotation(img, 450);
    lv_refr_now(NULL);
}

void test_draw_sw_transform_scale_down_wide_image_argb8888(void)
{
    lv_obj_t * img = image_create(1024, 8, LV_COLOR_FORMAT_ARGB8888);
    lv_image_set_scale(img, 2);
    lv_refr_now(NULL);
}

void test_draw_sw_transform_premultiplied_bilinear(void)
{
#if LV_USE_CANVAS && LV_USE_DRAW_SW && LV_DRAW_SW_SUPPORT_ARGB8888_PREMULTIPLIED && LV_DRAW_SW_SUPPORT_XRGB8888 && \
    !LV_USE_DRAW_VG_LITE && !LV_USE_DRAW_NANOVG
    /*Red and blue occupy opposite corners. The center takes a quarter of each.*/
    static const lv_color32_t pixels[4] = {{0, 0, 252, 252}, {0}, {0}, {128, 0, 0, 128}};
    static const lv_image_dsc_t image = {
        .header = {
            .magic = LV_IMAGE_HEADER_MAGIC,
            .cf = LV_COLOR_FORMAT_ARGB8888_PREMULTIPLIED,
            .w = 2, .h = 2, .stride = 8
        },
        .data = (const uint8_t *)pixels,
        .data_size = sizeof(pixels)
    };

    lv_obj_t * canvas = lv_canvas_create(lv_screen_active());
    static uint8_t buf[LV_TEST_WIDTH_TO_STRIDE(4, 4) * 4 + LV_DRAW_BUF_ALIGN];
    lv_canvas_set_buffer(canvas, lv_draw_buf_align(buf, LV_COLOR_FORMAT_XRGB8888), 4, 4, LV_COLOR_FORMAT_XRGB8888);
    lv_canvas_fill_bg(canvas, lv_color_black(), LV_OPA_COVER);

    lv_layer_t layer;
    lv_canvas_init_layer(canvas, &layer);
    lv_draw_image_dsc_t draw;
    lv_draw_image_dsc_init(&draw);
    draw.src = &image;
    draw.antialias = true;
    draw.scale_x = draw.scale_y = 2 * LV_SCALE_NONE;
    lv_area_t area = {0, 0, 1, 1};
    lv_draw_image(&layer, &draw, &area);
    lv_canvas_finish_layer(canvas, &layer);

    TEST_ASSERT_EQUAL_UINT8(63, lv_canvas_get_px(canvas, 1, 1).red);
    TEST_ASSERT_EQUAL_UINT8(32, lv_canvas_get_px(canvas, 1, 1).blue);
    TEST_ASSERT_EQUAL_UINT8(126, lv_canvas_get_px(canvas, 1, 0).red);
    TEST_ASSERT_EQUAL_UINT8(252, lv_canvas_get_px(canvas, 0, 0).red);
    TEST_ASSERT_EQUAL_UINT8(0, lv_canvas_get_px(canvas, 2, 2).red);

    /*With antialiasing off, the bottom right pixel must retain its original value.*/
    lv_canvas_fill_bg(canvas, lv_color_black(), LV_OPA_COVER);
    lv_canvas_init_layer(canvas, &layer);
    draw.antialias = false;
    lv_draw_image(&layer, &draw, &area);
    lv_canvas_finish_layer(canvas, &layer);
    TEST_ASSERT_EQUAL_UINT8(128, lv_canvas_get_px(canvas, 2, 2).blue);
    lv_obj_delete(canvas);
#endif
}

#endif
