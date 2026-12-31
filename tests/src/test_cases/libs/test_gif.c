#if LV_BUILD_TEST
#include "../lvgl.h"
#include "../../lvgl_private.h"

#include "unity/unity.h"

static lv_obj_t * active_screen = NULL;
static bool event_triggered = false;

void setUp(void)
{
    active_screen = lv_screen_active();
    event_triggered = false;
}

void tearDown(void)
{
    lv_obj_clean(active_screen);
}

static lv_obj_t * create_gif_image(const char * src)
{
    lv_obj_t * gif = lv_gif_create(active_screen);
    lv_gif_set_src(gif, src);
    lv_obj_set_align(gif, LV_ALIGN_CENTER);

    bool opened = lv_gif_is_loaded(gif);
    TEST_ASSERT_TRUE(opened);

    return gif;
}

/* Common event handler for all the consecutive test cases. */
static void event_handler(lv_event_t * e)
{
    lv_event_code_t code = lv_event_get_code(e);
    if(code == LV_EVENT_READY) {
        event_triggered = true;
    }
}

static void gif_pause_index(int32_t pause_index)
{
    lv_obj_t * gif = create_gif_image("A:src/test_assets/totoro_transparent.gif");

    int32_t frame_count = lv_gif_get_frame_count(gif);
    TEST_ASSERT_LESS_THAN(frame_count, pause_index);

    while(lv_gif_get_current_frame_index(gif) != pause_index) {
        lv_test_wait(10);
    }

    lv_gif_pause(gif);
}

void test_gif_decode_normal(void)
{
    gif_pause_index(1);
    TEST_ASSERT_EQUAL_SCREENSHOT("libs/gif_frame_0.png");
    lv_obj_clean(active_screen);

    gif_pause_index(7);
    TEST_ASSERT_EQUAL_SCREENSHOT("libs/gif_frame_1.png");
    lv_obj_clean(active_screen);

    gif_pause_index(13);
    TEST_ASSERT_EQUAL_SCREENSHOT("libs/gif_frame_2.png");
    lv_obj_clean(active_screen);
}

void test_gif_decode_ignore_invisible(void)
{
    lv_obj_t * gif = lv_gif_create(active_screen);
    lv_obj_set_align(gif, LV_ALIGN_CENTER);

    lv_gif_set_auto_pause_invisible(gif, true);

    lv_obj_set_hidden(gif, true);

    lv_gif_set_src(gif, "A:src/test_assets/totoro_transparent.gif");

    TEST_ASSERT_EQUAL_SCREENSHOT("libs/gif_frame_invisible.png");

    lv_gif_set_auto_pause_invisible(gif, false);

    lv_obj_set_hidden(gif, false);

    lv_gif_set_src(gif, "A:src/test_assets/totoro_transparent.gif");

    TEST_ASSERT_EQUAL_SCREENSHOT("libs/gif_frame_visible.png");
}

void test_gif_get_size(void)
{
    uint16_t w = 0;
    uint16_t h = 0;
    bool res = lv_gif_get_size("A:src/test_assets/totoro_transparent.gif", &w, &h);
    TEST_ASSERT_TRUE(res);

    TEST_ASSERT_EQUAL(300, w);
    TEST_ASSERT_EQUAL(300, h);

    res = lv_gif_get_size("A:src/test_assets/test_img_lvgl_logo.png", &w, &h);
    TEST_ASSERT_FALSE(res);

    TEST_ASSERT_EQUAL(0, w);
    TEST_ASSERT_EQUAL(0, h);
}

void test_gif_set_get_loop_count(void)
{
    lv_obj_t * gif = create_gif_image("A:src/test_assets/totoro_transparent.gif");

    lv_gif_set_loop_count(gif, 2);

    TEST_ASSERT_EQUAL(2, lv_gif_get_loop_count(gif));
}

void test_gif_restart(void)
{
    lv_obj_t * gif = create_gif_image("A:src/test_assets/totoro_transparent.gif");

    lv_gif_restart(gif);

    TEST_ASSERT_EQUAL(0, lv_gif_get_current_frame_index(gif));
}

void test_gif_pause_and_resume(void)
{
    lv_obj_t * gif = create_gif_image("A:src/test_assets/totoro_transparent.gif");

    lv_gif_pause(gif);

    lv_test_wait(50);

    lv_gif_resume(gif);

    while(lv_gif_get_current_frame_index(gif) != 10) {
        lv_test_wait(10);
    }

    TEST_ASSERT_EQUAL(10, lv_gif_get_current_frame_index(gif));
}

static void wait_for_frame(lv_obj_t * gif, int32_t target_frame)
{
    uint32_t max_iterations = 100;
    uint32_t i = 0;

    while(lv_gif_get_current_frame_index(gif) < target_frame) {
        lv_test_wait(10);
        TEST_ASSERT_MESSAGE(++i < max_iterations, "Timeout waiting for GIF frame");
    }

    lv_gif_pause(gif);
}

void test_gif_blend_to_xrgb8888(void)
{
    lv_obj_t * gif = create_gif_image("A:src/test_assets/totoro_transparent.gif");

    lv_gif_set_color_format(gif, LV_COLOR_FORMAT_XRGB8888);

    TEST_ASSERT_EQUAL_SCREENSHOT("libs/gif_xrgb8888.png");

    wait_for_frame(gif, 5);

    TEST_ASSERT_EQUAL_SCREENSHOT("libs/gif_xrgb8888_frame_5.png");
}

void test_gif_blend_to_argb8888(void)
{
    lv_obj_t * gif = create_gif_image("A:src/test_assets/totoro_transparent.gif");

    lv_gif_set_color_format(gif, LV_COLOR_FORMAT_ARGB8888);

    TEST_ASSERT_EQUAL_SCREENSHOT("libs/gif_argb8888.png");

    wait_for_frame(gif, 5);

    TEST_ASSERT_EQUAL_SCREENSHOT("libs/gif_argb8888_frame_5.png");

    gif = create_gif_image("A:src/test_assets/totoro_no_transparency.gif");

    lv_gif_set_color_format(gif, LV_COLOR_FORMAT_ARGB8888);

    TEST_ASSERT_EQUAL_SCREENSHOT("libs/gif_argb8888_no_transparency.png");

    gif = create_gif_image("A:src/test_assets/totoro_no_disposalmethod.gif");

    lv_gif_set_color_format(gif, LV_COLOR_FORMAT_ARGB8888);

    TEST_ASSERT_EQUAL_SCREENSHOT("libs/gif_argb8888_no_disposalmethod.png");
}

void test_gif_blend_to_rgb565(void)
{
    lv_obj_t * gif = create_gif_image("A:src/test_assets/totoro_transparent.gif");

    lv_gif_set_color_format(gif, LV_COLOR_FORMAT_RGB565);

    TEST_ASSERT_EQUAL_SCREENSHOT("libs/gif_rgb565.png");

    wait_for_frame(gif, 5);

    TEST_ASSERT_EQUAL_SCREENSHOT("libs/gif_rgb565_frame_5.png");

    gif = create_gif_image("A:src/test_assets/totoro_no_transparency.gif");

    lv_gif_set_color_format(gif, LV_COLOR_FORMAT_RGB565);

    TEST_ASSERT_EQUAL_SCREENSHOT("libs/gif_rgb565_no_transparency.png");

    gif = create_gif_image("A:src/test_assets/totoro_no_disposalmethod.gif");

    lv_gif_set_color_format(gif, LV_COLOR_FORMAT_RGB565);

    TEST_ASSERT_EQUAL_SCREENSHOT("libs/gif_rgb565_no_disposalmethod.png");
}

void test_gif_blend_to_rgb888(void)
{
    lv_obj_t * gif = create_gif_image("A:src/test_assets/totoro_transparent.gif");

    lv_gif_set_color_format(gif, LV_COLOR_FORMAT_RGB888);

    TEST_ASSERT_EQUAL_SCREENSHOT("libs/gif_rgb888.png");

    wait_for_frame(gif, 5);

    TEST_ASSERT_EQUAL_SCREENSHOT("libs/gif_rgb888_frame_5.png");

    gif = create_gif_image("A:src/test_assets/totoro_no_transparency.gif");

    lv_gif_set_color_format(gif, LV_COLOR_FORMAT_RGB888);

    TEST_ASSERT_EQUAL_SCREENSHOT("libs/gif_rgb888_no_transparency.png");

    gif = create_gif_image("A:src/test_assets/totoro_no_disposalmethod.gif");

    lv_gif_set_color_format(gif, LV_COLOR_FORMAT_RGB888);

    TEST_ASSERT_EQUAL_SCREENSHOT("libs/gif_rgb888_no_disposalmethod.png");
}

void test_gif_blend_to_i8(void)
{
    lv_obj_t * gif = create_gif_image("A:src/test_assets/totoro_transparent.gif");

    lv_gif_set_color_format(gif, LV_COLOR_FORMAT_I8);

    TEST_ASSERT_EQUAL_SCREENSHOT("libs/gif_i8.png");
}

void test_gif_loop_limit(void)
{
    lv_obj_t * gif = lv_gif_create(active_screen);
    lv_obj_add_event_cb(gif, event_handler, LV_EVENT_READY, NULL);
    lv_obj_set_align(gif, LV_ALIGN_CENTER);

    lv_gif_set_src(gif, "A:src/test_assets/totoro_one_frame.gif");

    TEST_ASSERT_EQUAL_SCREENSHOT("libs/gif_one_frame.png");

    TEST_ASSERT_TRUE(event_triggered);
}

void test_gif_loop_once(void)
{
    lv_obj_t * gif = lv_gif_create(active_screen);
    lv_obj_set_align(gif, LV_ALIGN_CENTER);

    lv_gif_set_src(gif, "A:src/test_assets/totoro_one_frame_loop_once.gif");

    TEST_ASSERT_EQUAL_SCREENSHOT("libs/gif_one_frame_loop_once.png");
}

void test_gif_src_type_variable(void)
{
    LV_IMAGE_DECLARE(test_img_bulb_gif);

    lv_obj_t * gif = lv_gif_create(active_screen);
    lv_gif_set_src(gif, &test_img_bulb_gif);

    bool opened = lv_gif_is_loaded(gif);
    TEST_ASSERT_TRUE(opened);
}

/* 1x1 GIF89a. Byte 23 is the LZW minimum code size, which the spec limits to 2..8 */
static uint8_t gif_1px_map[] = {
    0x47, 0x49, 0x46, 0x38, 0x39, 0x61, 0x01, 0x00, 0x01, 0x00, 0x00, 0x00, 0x00, 0x2C, 0x00, 0x00,
    0x00, 0x00, 0x01, 0x00, 0x01, 0x00, 0x00, 0x02, 0x02, 0x44, 0x01, 0x00, 0x3B
};

static void play_gif_with_lzw_code_size(uint8_t code_size)
{
    gif_1px_map[23] = code_size;

    lv_image_dsc_t dsc = {
        .header.cf = LV_COLOR_FORMAT_RAW,
        .data = gif_1px_map,
        .data_size = sizeof(gif_1px_map),
    };

    lv_obj_t * gif = lv_gif_create(active_screen);
    lv_obj_add_event_cb(gif, event_handler, LV_EVENT_READY, NULL);
    lv_gif_set_src(gif, &dsc);
    lv_refr_now(NULL);
    lv_obj_delete(gif);
}

void test_gif_invalid_lzw_code_size(void)
{
    /* Valid control: decodes the only frame and reports the end of the animation */
    play_gif_with_lzw_code_size(2);
    TEST_ASSERT_TRUE(event_triggered);

    /* Out of range values must be rejected instead of indexing/overflowing the
     * decoder's fixed-size tables (caught by ASan without the range check) */
    play_gif_with_lzw_code_size(1);
    play_gif_with_lzw_code_size(9);
    play_gif_with_lzw_code_size(14);
    play_gif_with_lzw_code_size(0xFF);
}

void test_gif_restart_not_loaded(void)
{
    lv_obj_t * gif = lv_gif_create(active_screen);

    lv_gif_restart(gif);

    TEST_ASSERT_EQUAL(-1, lv_gif_get_current_frame_index(gif));
}

void test_gif_resume_not_loaded(void)
{
    lv_obj_t * gif = lv_gif_create(active_screen);

    lv_gif_resume(gif);

    TEST_ASSERT_EQUAL(-1, lv_gif_get_current_frame_index(gif));
}

void test_gif_set_loop_count_not_loaded(void)
{
    lv_obj_t * gif = lv_gif_create(active_screen);

    lv_gif_set_loop_count(gif, 5);

    TEST_ASSERT_EQUAL(-1, lv_gif_get_current_frame_index(gif));
}

void test_gif_get_loop_count_not_loaded(void)
{
    lv_obj_t * gif = lv_gif_create(active_screen);

    TEST_ASSERT_EQUAL(-1, lv_gif_get_loop_count(gif));
}

void test_gif_get_frame_count_not_loaded(void)
{
    lv_obj_t * gif = lv_gif_create(active_screen);

    TEST_ASSERT_EQUAL(-1, lv_gif_get_frame_count(gif));
}

void test_gif_set_src_null(void)
{
    lv_obj_t * gif = lv_gif_create(active_screen);
    lv_obj_set_align(gif, LV_ALIGN_CENTER);

    lv_gif_set_src(gif, NULL);

    bool opened = lv_gif_is_loaded(gif);
    TEST_ASSERT_FALSE(opened);

    lv_gif_set_src(gif, "A:src/test_assets/totoro_transparent.gif");

    opened = lv_gif_is_loaded(gif);
    TEST_ASSERT_TRUE(opened);

    lv_gif_set_src(gif, NULL);

    opened = lv_gif_is_loaded(gif);
    TEST_ASSERT_FALSE(opened);
}

static bool deleted_in_ready = false;

static void delete_on_ready(lv_event_t * e)
{
    deleted_in_ready = true;
    lv_obj_delete(lv_event_get_target_obj(e));
}

void test_gif_delete_in_ready_event(void)
{
    /* Deleting the widget from its LV_EVENT_READY handler (play once, then
     * remove it) must not touch the freed widget or its deleted timer
     * afterwards (caught by ASan without the fix) */
    deleted_in_ready = false;

    lv_obj_t * gif = create_gif_image("A:src/test_assets/totoro_transparent.gif");
    lv_obj_add_event_cb(gif, delete_on_ready, LV_EVENT_READY, NULL);

    uint32_t i = 0;
    while(!deleted_in_ready) {
        lv_test_wait(10);
        TEST_ASSERT_MESSAGE(++i < 1000, "Timeout waiting for LV_EVENT_READY");
    }

    lv_test_wait(100);
    TEST_ASSERT_EQUAL(0, lv_obj_get_child_count(active_screen));
}

static uint32_t ready_count = 0;

static void restart_on_first_ready(lv_event_t * e)
{
    if(ready_count++ == 0) {
        lv_gif_restart(lv_event_get_target_obj(e));
    }
}

void test_gif_restart_in_ready_event(void)
{
    /* lv_gif_restart() called from LV_EVENT_READY at the end of the last
     * loop must start a new pass, not be undone by the end-of-loop pause */
    ready_count = 0;

    lv_obj_t * gif = create_gif_image("A:src/test_assets/totoro_transparent.gif");
    lv_gif_set_loop_count(gif, 1);
    lv_obj_add_event_cb(gif, restart_on_first_ready, LV_EVENT_READY, NULL);

    uint32_t i = 0;
    while(ready_count == 0) {
        lv_test_wait(10);
        TEST_ASSERT_MESSAGE(++i < 1000, "Timeout waiting for LV_EVENT_READY");
    }

    i = 0;
    while(lv_gif_get_current_frame_index(gif) < 3) {
        lv_test_wait(10);
        TEST_ASSERT_MESSAGE(++i < 100, "The GIF did not play again after lv_gif_restart()");
    }
}

static void more_loops_on_first_ready(lv_event_t * e)
{
    if(ready_count++ == 0) {
        lv_gif_set_loop_count(lv_event_get_target_obj(e), 2);
    }
}

void test_gif_set_loop_count_in_ready_event(void)
{
    /* lv_gif_set_loop_count() called from LV_EVENT_READY at the end of the
     * last loop must keep the GIF playing */
    ready_count = 0;

    lv_obj_t * gif = create_gif_image("A:src/test_assets/totoro_transparent.gif");
    lv_gif_set_loop_count(gif, 1);
    lv_obj_add_event_cb(gif, more_loops_on_first_ready, LV_EVENT_READY, NULL);

    uint32_t i = 0;
    while(ready_count == 0) {
        lv_test_wait(10);
        TEST_ASSERT_MESSAGE(++i < 1000, "Timeout waiting for LV_EVENT_READY");
    }

    i = 0;
    while(lv_gif_get_current_frame_index(gif) < 3) {
        lv_test_wait(10);
        TEST_ASSERT_MESSAGE(++i < 100, "The GIF did not play again after lv_gif_set_loop_count()");
    }
}

#endif
