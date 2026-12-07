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

void test_draw_sw_transform_scale_down_wide_image(void)
{
    lv_obj_t * img = image_create(1024, 8, LV_COLOR_FORMAT_RGB565A8);
    lv_image_set_scale(img, 2); /*About 1%*/
    lv_refr_now(NULL);

    TEST_ASSERT_EQUAL(2, lv_image_get_scale(img));
}

void test_draw_sw_transform_scale_down_wide_image_rgb565(void)
{
    lv_obj_t * img = image_create(2048, 4, LV_COLOR_FORMAT_RGB565);
    lv_image_set_scale(img, 4);
    lv_image_set_rotation(img, 450);
    lv_refr_now(NULL);

    TEST_ASSERT_EQUAL(450, lv_image_get_rotation(img));
}

void test_draw_sw_transform_scale_down_wide_image_argb8888(void)
{
    lv_obj_t * img = image_create(1024, 8, LV_COLOR_FORMAT_ARGB8888);
    lv_image_set_scale(img, 2);
    lv_refr_now(NULL);

    TEST_ASSERT_EQUAL(2, lv_image_get_scale(img));
}

void test_draw_sw_transform_stretch_wide_image(void)
{
    /*With LV_IMAGE_ALIGN_STRETCH the widget's size sets the scale*/
    lv_obj_t * img = image_create(1024, 8, LV_COLOR_FORMAT_RGB565A8);
    lv_obj_set_size(img, 100, 100);
    lv_image_set_inner_align(img, LV_IMAGE_ALIGN_STRETCH);
    lv_refr_now(NULL);

    TEST_ASSERT_EQUAL(100, lv_obj_get_width(img));
}

#endif
