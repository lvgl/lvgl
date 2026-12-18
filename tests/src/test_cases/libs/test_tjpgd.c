#if LV_BUILD_TEST
#include "../lvgl.h"
#include "../../lvgl_private.h"

#include "unity/unity.h"


void setUp(void)
{
    /* Function run before every test */
    /* Temporarily remove other JPEG decoders to make sure tjpegd is used */
    lv_libjpeg_turbo_deinit();
#if LV_USE_FFMPEG
    lv_ffmpeg_deinit();
#endif
}

void tearDown(void)
{
    lv_obj_clean(lv_screen_active());
}

static void create_images(void)
{
    lv_obj_clean(lv_screen_active());

    lv_obj_t * img;
    lv_obj_t * label;

    LV_IMAGE_DECLARE(test_img_lvgl_logo_jpg);
    img = lv_image_create(lv_screen_active());
    lv_image_set_src(img, &test_img_lvgl_logo_jpg);
    lv_obj_align(img, LV_ALIGN_CENTER, -100, -20);

    label = lv_label_create(lv_screen_active());
    lv_label_set_text(label, "Array");
    lv_obj_align(label, LV_ALIGN_CENTER, -100, 20);

    img = lv_image_create(lv_screen_active());
    lv_image_set_src(img, "A:src/test_assets/test_img_lvgl_logo.jpg");
    lv_obj_align(img, LV_ALIGN_CENTER, 100, -20);

    label = lv_label_create(lv_screen_active());
    lv_label_set_text(label, "File");
    lv_obj_align(label, LV_ALIGN_CENTER, 100, 20);
}

void test_tjpgd_1(void)
{
    /* Temporarily remove libjpeg_turbo decoder */
    lv_libjpeg_turbo_deinit();

    create_images();

    TEST_ASSERT_EQUAL_SCREENSHOT("libs/jpg_1.png");

    size_t mem_before = lv_test_get_free_mem();
    for(uint32_t i = 0; i < 20; i++) {
        create_images();

        lv_obj_invalidate(lv_screen_active());
        lv_refr_now(NULL);
    }

    TEST_ASSERT_EQUAL_SCREENSHOT("libs/jpg_1.png");

    TEST_ASSERT_MEM_LEAK_LESS_THAN(mem_before, 32);

    /* Re-add libjpeg_turbo decoder */
    lv_libjpeg_turbo_init();
}

static void create_image_2(void)
{
    LV_IMAGE_DECLARE(test_img_lvgl_logo_jpg);
    lv_obj_t * img = lv_image_create(lv_screen_active());
    lv_image_set_src(img, &test_img_lvgl_logo_jpg);
    lv_obj_center(img);
    lv_obj_set_size(img, 300, 200);
    lv_image_set_inner_align(img, LV_IMAGE_ALIGN_TILE);
}

void test_jdpgd_align_tile(void)
{
    /* Temporarily remove libjpeg_turbo decoder */
    lv_libjpeg_turbo_deinit();

    create_image_2();
    TEST_ASSERT_EQUAL_SCREENSHOT("libs/jpg_3.png");
    lv_obj_clean(lv_screen_active());

    size_t mem_before = lv_test_get_free_mem();
    for(uint32_t i = 0; i < 20; i++) {
        lv_obj_clean(lv_screen_active());
        create_image_2();

        lv_obj_invalidate(lv_screen_active());
        lv_refr_now(NULL);
    }
    TEST_ASSERT_EQUAL_SCREENSHOT("libs/jpg_3.png");
    lv_obj_clean(lv_screen_active());
    TEST_ASSERT_MEM_LEAK_LESS_THAN(mem_before, 0);

    /* Re-add libjpeg_turbo decoder */
    lv_libjpeg_turbo_init();
}

void test_tjpgd_full_decode(void)
{
    /* Temporarily remove libjpeg_turbo decoder */
    lv_libjpeg_turbo_deinit();

    LV_IMAGE_DECLARE(test_img_lvgl_logo_jpg);

    const lv_image_decoder_args_t full_args = {
        .no_cache = true,
        .full_decode = true,
    };

    size_t mem_before = lv_test_get_free_mem();

    lv_image_decoder_dsc_t full;
    lv_result_t res = lv_image_decoder_open(&full, &test_img_lvgl_logo_jpg, &full_args);
    TEST_ASSERT_EQUAL(LV_RESULT_OK, res);

    /*The whole frame has to be available right after open()*/
    TEST_ASSERT_NOT_NULL(full.decoded);
    TEST_ASSERT_EQUAL(LV_COLOR_FORMAT_RGB888, full.decoded->header.cf);
    TEST_ASSERT_EQUAL_UINT32(full.header.w, full.decoded->header.w);
    TEST_ASSERT_EQUAL_UINT32(full.header.h, full.decoded->header.h);

    /*The frame also has to contain the same pixels as the streaming path*/
    const lv_image_decoder_args_t stream_args = {
        .no_cache = true,
    };
    lv_image_decoder_dsc_t stream;
    res = lv_image_decoder_open(&stream, &test_img_lvgl_logo_jpg, &stream_args);
    TEST_ASSERT_EQUAL(LV_RESULT_OK, res);

    lv_area_t full_area = {0, 0, (int32_t)full.header.w - 1, (int32_t)full.header.h - 1};
    lv_area_t mcu_area = {LV_COORD_MIN, LV_COORD_MIN, LV_COORD_MIN, LV_COORD_MIN};
    res = lv_image_decoder_get_area(&stream, &full_area, &mcu_area);
    TEST_ASSERT_EQUAL(LV_RESULT_OK, res);
    TEST_ASSERT_NOT_NULL(stream.decoded);

    lv_draw_buf_mapping_t full_map;
    lv_draw_buf_mapping_t stream_map;
    /*`dsc.decoded` is const, but a mapping only reads the buffer*/
    lv_draw_buf_t * full_buf = (lv_draw_buf_t *)(uintptr_t)full.decoded;
    lv_draw_buf_t * stream_buf = (lv_draw_buf_t *)(uintptr_t)stream.decoded;
    TEST_ASSERT_EQUAL(LV_RESULT_OK, lv_draw_buf_map(full_buf, NULL, LV_DRAW_BUF_ACCESS_READ, &full_map));
    TEST_ASSERT_EQUAL(LV_RESULT_OK, lv_draw_buf_map(stream_buf, NULL, LV_DRAW_BUF_ACCESS_READ, &stream_map));

    uint32_t different = 0;
    int32_t mcu_w = lv_area_get_width(&mcu_area);
    int32_t mcu_h = lv_area_get_height(&mcu_area);
    for(int32_t y = 0; y < mcu_h; y++) {
        for(int32_t x = 0; x < mcu_w; x++) {
            const uint8_t * stream_px = lv_draw_buf_mapping_goto_xy(&stream_map, x, y);
            const uint8_t * full_px = lv_draw_buf_mapping_goto_xy(&full_map, mcu_area.x1 + x, mcu_area.y1 + y);
            TEST_ASSERT_NOT_NULL(stream_px);
            TEST_ASSERT_NOT_NULL(full_px);
            if(lv_memcmp(stream_px, full_px, 3) != 0) different++;
        }
    }

    lv_draw_buf_unmap(&stream_map);
    lv_draw_buf_unmap(&full_map);
    TEST_ASSERT_EQUAL_UINT32(0, different);

    lv_image_decoder_close(&stream);
    lv_image_decoder_close(&full);
    TEST_ASSERT_MEM_LEAK_LESS_THAN(mem_before, 0);

    /* Re-add libjpeg_turbo decoder */
    lv_libjpeg_turbo_init();
}

/*Rotating the image needs the whole frame, so the decoder takes the full decode path*/
void test_tjpgd_full_decode_rotated(void)
{
#if LV_USE_DRAW_VG_LITE
    /*VG-Lite does not render transformed images in the test environment*/
    TEST_IGNORE_MESSAGE("VG-Lite does not render transformed images");
#else
    LV_IMAGE_DECLARE(test_img_lvgl_logo_jpg);

    lv_obj_t * img = lv_image_create(lv_screen_active());
    lv_image_set_src(img, &test_img_lvgl_logo_jpg);
    lv_image_set_rotation(img, 900);
    lv_obj_center(img);

    TEST_ASSERT_EQUAL_SCREENSHOT("libs/tjpgd_full_decode_rotated.png");
#endif
}

#endif
