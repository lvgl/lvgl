#if LV_BUILD_TEST
#include "../lvgl.h"
#include "../../lvgl_private.h"
#include "unity/unity.h"

/*Bypassing resolution check*/
#define TEST_DISPLAY_ASSERT_EQUAL_SCREENSHOT(path) TEST_ASSERT_MESSAGE(lv_test_screenshot_compare(path), path);

#define TEST_DPX_CALC(dpi, n)   ((n) == 0 ? 0 :LV_MAX((( (dpi) * (n) + 80) / 160), 1)) /*+80 for rounding*/

static lv_display_t * g_disp;
static lv_draw_buf_t * g_user_buf[2];

/*The stride the default interface uses for a row of `w` pixels*/
static uint32_t import_stride(uint32_t w, lv_color_format_t cf)
{
    return lv_draw_buf_get_import_stride(lv_draw_buf_get_default_interface(), w, cf);
}

/*The first address at or after `p` that the default interface imports from*/
static uint8_t * aligned_start(void * p)
{
    lv_uintptr_t align = lv_draw_buf_get_import_align(lv_draw_buf_get_default_interface());
    return (uint8_t *)LV_ROUND_UP((lv_uintptr_t)p, align);
}

void setUp(void)
{
    /* Function run before every test */
}

void tearDown(void)
{
#if LV_DRAW_TRANSFORM_USE_MATRIX
    lv_display_set_matrix_rotation(lv_display_get_default(), false);
#endif
    lv_obj_clean(lv_screen_active());
    lv_obj_clean(lv_layer_top());
    lv_obj_clean(lv_layer_sys());
    lv_obj_clean(lv_layer_bottom());

    lv_display_delete(g_disp);
    g_disp = NULL;
    for(uint32_t i = 0; i < 2; i++) {
        lv_draw_buf_destroy(g_user_buf[i]);
        g_user_buf[i] = NULL;
    }
}

struct display_area_test_set {
    /* Parameters for setting up the display */
    uint32_t width;
    uint32_t height;
    lv_color_format_t color_format;
    lv_display_render_mode_t render_mode;
    /* Parameters for testing */
    uint32_t invalidated_width;
    uint32_t invalidated_height;
    uint32_t expected_buf0_size;
};

void test_get_drawbuf_size_double_buffered(void)
{
    static  LV_ATTRIBUTE_MEM_ALIGN uint8_t buf0[200 + LV_DRAW_BUF_ALIGN];
    static  LV_ATTRIBUTE_MEM_ALIGN uint8_t buf1[200 + LV_DRAW_BUF_ALIGN];

    lv_display_t * disp = lv_display_create(10, 20);
    lv_display_set_color_format(disp, LV_COLOR_FORMAT_RGB888);

    lv_display_set_buffers(disp, aligned_start(buf0), aligned_start(buf1), 200, LV_DISPLAY_RENDER_MODE_PARTIAL);

    /*Whole rows of the 200 bytes*/
    const uint32_t stride = import_stride(10, LV_COLOR_FORMAT_RGB888);
    TEST_ASSERT_EQUAL_UINT32(200 / stride * stride, lv_display_get_draw_buf_size(disp));
    lv_display_delete(disp);
}

void test_get_drawbuf_size_single_buffered(void)
{
    static  LV_ATTRIBUTE_MEM_ALIGN uint8_t buf0[200 + LV_DRAW_BUF_ALIGN];

    lv_display_t * disp = lv_display_create(10, 20);
    lv_display_set_color_format(disp, LV_COLOR_FORMAT_RGB888);

    lv_display_set_buffers(disp, aligned_start(buf0), NULL, 200,
                           LV_DISPLAY_RENDER_MODE_PARTIAL);

    /*Whole rows of the 200 bytes*/
    const uint32_t stride = import_stride(10, LV_COLOR_FORMAT_RGB888);
    TEST_ASSERT_EQUAL_UINT32(200 / stride * stride, lv_display_get_draw_buf_size(disp));
    lv_display_delete(disp);
}

static void exec_invalidated_drawbuf_size_test(const struct display_area_test_set * test_set)
{
    /*The rows and the palette of an indexed format*/
    uint32_t buffer_size = import_stride(test_set->width, test_set->color_format) * test_set->height +
                           LV_COLOR_INDEXED_PALETTE_SIZE(test_set->color_format) * sizeof(lv_color32_t);

    uint8_t * buf0 = lv_malloc(buffer_size + LV_DRAW_BUF_ALIGN);

    lv_display_t * disp = lv_display_create(test_set->width, test_set->height);
    lv_display_set_color_format(disp, test_set->color_format);

    TEST_ASSERT_EQUAL(LV_RESULT_OK, lv_display_set_buffers(disp, aligned_start(buf0), NULL, buffer_size,
                                                           test_set->render_mode));
    uint32_t invalidated_size = lv_display_get_invalidated_draw_buf_size(disp, test_set->invalidated_width,
                                                                         test_set->invalidated_height);

    TEST_ASSERT_EQUAL(test_set->expected_buf0_size, invalidated_size);
    lv_free(buf0);
    lv_display_delete(disp);
}

void test_get_invalidated_drawbuf_size_rgb888_partial(void)
{
    struct display_area_test_set test_set = {
        .width = 10,
        .height = 20,
        .color_format = LV_COLOR_FORMAT_RGB888,
        .render_mode = LV_DISPLAY_RENDER_MODE_PARTIAL,
        .invalidated_width = 5,
        .invalidated_height = 5,
        .expected_buf0_size = import_stride(5, LV_COLOR_FORMAT_RGB888) * 5,
    };
    exec_invalidated_drawbuf_size_test(&test_set);
}

void test_get_invalidated_drawbuf_size_rgb888_full(void)
{
    struct display_area_test_set test_set = {
        .width = 10,
        .height = 20,
        .color_format = LV_COLOR_FORMAT_RGB888,
        .render_mode = LV_DISPLAY_RENDER_MODE_FULL,
        .invalidated_width = 10,
        .invalidated_height = 20,
        .expected_buf0_size = import_stride(10, LV_COLOR_FORMAT_RGB888) * 20,
    };
    exec_invalidated_drawbuf_size_test(&test_set);
}

void test_get_invalidated_drawbuf_size_i1_full(void)
{
    struct display_area_test_set test_set =  {
        .width = 180,
        .height = 90,
        .color_format = LV_COLOR_FORMAT_I1,
        .render_mode = LV_DISPLAY_RENDER_MODE_FULL,
        .invalidated_width = 180,
        .invalidated_height = 90,
        .expected_buf0_size = import_stride(180, LV_COLOR_FORMAT_I1) * 90,
    };
    exec_invalidated_drawbuf_size_test(&test_set);
}

void test_get_invalidated_drawbuf_size_i1_partial(void)
{
    struct display_area_test_set test_set = {
        .width = 180,
        .height = 90,
        .color_format = LV_COLOR_FORMAT_I1,
        .render_mode = LV_DISPLAY_RENDER_MODE_PARTIAL,
        .invalidated_width = 180,
        .invalidated_height = 10,
        .expected_buf0_size = import_stride(180, LV_COLOR_FORMAT_I1) * 10,
    };
    exec_invalidated_drawbuf_size_test(&test_set);
}

#if LV_DRAW_TRANSFORM_USE_MATRIX
static void test_matrix_transform_area(lv_display_t * display)
{
    lv_area_t ori_area = { 0 };
    lv_area_set_width(&ori_area, 100);
    lv_area_set_height(&ori_area, 100);

    lv_matrix_t matrix;
    lv_matrix_identity(&matrix);

    const int32_t hor_res = lv_display_get_original_horizontal_resolution(display);
    const int32_t ver_res = lv_display_get_original_vertical_resolution(display);

    switch(lv_display_get_rotation(display)) {
        case LV_ROTATION_0:
            break;
        case LV_ROTATION_90:
            lv_matrix_rotate(&matrix, 270);
            lv_matrix_translate(&matrix, -ver_res, 0);
            break;
        case LV_ROTATION_180:
            lv_matrix_rotate(&matrix, 180);
            lv_matrix_translate(&matrix, -hor_res, -ver_res);
            break;
        case LV_ROTATION_270:
            lv_matrix_rotate(&matrix, 90);
            lv_matrix_translate(&matrix, 0, -hor_res);
            break;
    }

    lv_area_t disp_area = ori_area;
    lv_display_rotate_area(display, &disp_area);

    lv_area_t matrix_area = lv_matrix_transform_area(&matrix, &ori_area);

    TEST_ASSERT_TRUE(lv_area_is_equal(&disp_area, &matrix_area));
}
#endif

void test_display_matrix_rotation(void)
{
#if LV_DRAW_TRANSFORM_USE_MATRIX
    lv_obj_t * obj = lv_obj_create(lv_screen_active());
    lv_obj_set_size(obj, 300, 200);
    lv_obj_set_pos(obj, 30, 20);
    lv_obj_t * label = lv_label_create(obj);

    lv_display_t * disp = lv_obj_get_display(obj);
    lv_display_set_matrix_rotation(disp, true);
    TEST_ASSERT_TRUE(lv_display_get_matrix_rotation(disp));

    lv_display_set_rotation(disp, LV_ROTATION_0);
    test_matrix_transform_area(disp);
    lv_label_set_text(label, "Rotation: 0 degrees");
    TEST_DISPLAY_ASSERT_EQUAL_SCREENSHOT("display_matrix_rotation_0.png");

    lv_display_set_rotation(disp, LV_ROTATION_90);
    test_matrix_transform_area(disp);
    lv_label_set_text(label, "Rotation: 90 degrees");
    TEST_DISPLAY_ASSERT_EQUAL_SCREENSHOT("display_matrix_rotation_90.png");

    lv_display_set_rotation(disp, LV_ROTATION_180);
    test_matrix_transform_area(disp);
    lv_label_set_text(label, "Rotation: 180 degrees");
    TEST_DISPLAY_ASSERT_EQUAL_SCREENSHOT("display_matrix_rotation_180.png");

    lv_display_set_rotation(disp, LV_ROTATION_270);
    test_matrix_transform_area(disp);
    lv_label_set_text(label, "Rotation: 270 degrees");
    TEST_DISPLAY_ASSERT_EQUAL_SCREENSHOT("display_matrix_rotation_270.png");

    lv_display_set_matrix_rotation(disp, false);
    lv_display_set_rotation(disp, LV_ROTATION_0);
    test_matrix_transform_area(disp);
    lv_label_set_text(label, "Rotation: 0 degrees");
    TEST_DISPLAY_ASSERT_EQUAL_SCREENSHOT("display_matrix_rotation_0.png");
#else
    TEST_PASS();
#endif
}

static void dummy_flush_cb(lv_display_t * disp, const lv_area_t * area, uint8_t * color_p)
{
    LV_UNUSED(area);
    LV_UNUSED(color_p);

    if(disp->last_area && disp->last_part) {
        TEST_ASSERT_TRUE(lv_display_flush_is_last(disp));
    }

    lv_display_flush_ready(disp);
}

void test_display_triple_buffer(void)
{
    lv_display_t * disp = lv_display_create(480, 320);
    lv_display_set_flush_cb(disp, dummy_flush_cb);
    TEST_ASSERT_EQUAL_PTR(lv_display_get_flush_cb(disp), dummy_flush_cb);

    lv_draw_buf_t * buf1 = lv_draw_buf_create_display(lv_draw_buf_get_default_interface(), 480, 320,
                                                      LV_COLOR_FORMAT_DEFAULT);
    lv_draw_buf_t * buf2 = lv_draw_buf_create_display(lv_draw_buf_get_default_interface(), 480, 320,
                                                      LV_COLOR_FORMAT_DEFAULT);
    lv_draw_buf_t * buf3 = lv_draw_buf_create_display(lv_draw_buf_get_default_interface(), 480, 320,
                                                      LV_COLOR_FORMAT_DEFAULT);
    lv_display_set_render_mode(disp, LV_DISPLAY_RENDER_MODE_DIRECT);
    lv_display_set_draw_buffers(disp, buf1, buf2, buf3);

    lv_obj_invalidate(lv_display_get_screen_active(disp));
    lv_display_refr_timer(lv_display_get_refr_timer(disp));
    TEST_ASSERT_EQUAL(lv_display_get_buf_active(disp), buf2);

    lv_obj_invalidate(lv_display_get_screen_active(disp));
    lv_display_refr_timer(lv_display_get_refr_timer(disp));
    TEST_ASSERT_EQUAL(lv_display_get_buf_active(disp), buf3);

    lv_obj_invalidate(lv_display_get_screen_active(disp));
    lv_display_refr_timer(lv_display_get_refr_timer(disp));
    TEST_ASSERT_EQUAL(lv_display_get_buf_active(disp), buf1);

    lv_display_delete(disp);
    lv_draw_buf_destroy(buf1);
    lv_draw_buf_destroy(buf2);
    lv_draw_buf_destroy(buf3);
}

static uint32_t flush_wait_cnt;

static void async_flush_cb(lv_display_t * disp, const lv_area_t * area, uint8_t * color_p)
{
    LV_UNUSED(disp);
    LV_UNUSED(area);
    LV_UNUSED(color_p);
}

static void async_flush_wait_cb(lv_display_t * disp)
{
    LV_UNUSED(disp);
    flush_wait_cnt++;
}

void test_display_wait_flush(void)
{
    lv_display_t * disp = lv_display_create(80, 60);
    lv_draw_buf_t * buf = lv_draw_buf_create_display(lv_draw_buf_get_default_interface(), 80, 60,
                                                     LV_COLOR_FORMAT_DEFAULT);
    lv_display_set_draw_buffers(disp, buf, NULL, NULL);
    lv_display_set_render_mode(disp, LV_DISPLAY_RENDER_MODE_FULL);
    lv_display_set_flush_cb(disp, async_flush_cb);
    lv_display_set_flush_wait_cb(disp, async_flush_wait_cb);

    flush_wait_cnt = 0;
    lv_obj_invalidate(lv_display_get_screen_active(disp));
    lv_display_refr_timer(lv_display_get_refr_timer(disp));

    /*The flush is still pending after the refresh*/
    TEST_ASSERT_EQUAL(0, flush_wait_cnt);

    lv_display_wait_flush(disp);
    TEST_ASSERT_EQUAL(1, flush_wait_cnt);

    /*Nothing is pending anymore*/
    lv_display_wait_flush(disp);
    TEST_ASSERT_EQUAL(1, flush_wait_cnt);

    /*LVGL doesn't wait again for a flush that was already waited for*/
    lv_obj_invalidate(lv_display_get_screen_active(disp));
    lv_display_refr_timer(lv_display_get_refr_timer(disp));
    TEST_ASSERT_EQUAL(1, flush_wait_cnt);

    /*The new flush is pending again*/
    lv_display_wait_flush(disp);
    TEST_ASSERT_EQUAL(2, flush_wait_cnt);

    lv_display_delete(disp);
    lv_draw_buf_destroy(buf);
}

static void refr_event_handler(lv_event_t * e)
{
    lv_event_code_t code = lv_event_get_code(e);
    int * called = lv_event_get_user_data(e);
    (*called)++;
    /* We should not receive the LV_EVENT_REFR_READY event as the display was deleted*/
    TEST_ASSERT_EQUAL(code, LV_EVENT_REFR_START);
    lv_display_delete(lv_event_get_current_target(e));
}

static void never_called(lv_display_t * disp, const lv_area_t * area, uint8_t * color_p)
{
    LV_UNUSED(disp);
    LV_UNUSED(area);
    LV_UNUSED(color_p);
    TEST_FAIL();
}

void test_display_deleted_during_event(void)
{
    lv_display_t * disp = lv_display_create(480, 320);
    lv_display_set_flush_cb(disp, never_called);
    lv_draw_buf_t * buf1 = lv_draw_buf_create_display(lv_draw_buf_get_default_interface(), 480, 320,
                                                      LV_COLOR_FORMAT_DEFAULT);
    lv_display_set_draw_buffers(disp, buf1, NULL, NULL);
    lv_display_set_render_mode(disp, LV_DISPLAY_RENDER_MODE_DIRECT);
    int called = 0;
    lv_display_add_event_cb(disp, refr_event_handler, LV_EVENT_REFR_START, &called);
    lv_display_add_event_cb(disp, refr_event_handler, LV_EVENT_REFR_READY, &called);
    lv_refr_now(disp);
    TEST_ASSERT_EQUAL(called, 1);
    lv_draw_buf_destroy(buf1);
}

static void test_display_resolution_full_rotation(
    lv_display_t * disp,
    int32_t ori_hor_res, int32_t ori_ver_res,
    int32_t ori_physical_hor_res, int32_t ori_physical_ver_res,
    int32_t ori_offset_x, int32_t ori_offset_y)
{
    const lv_rotation_t rotations[] = {
        LV_ROTATION_0,
        LV_ROTATION_90,
        LV_ROTATION_180,
        LV_ROTATION_270,
        LV_ROTATION_0,
    };

    for(size_t i = 0; i < sizeof(rotations) / sizeof(rotations[0]); i++) {
        lv_display_set_rotation(disp, rotations[i]);

        if(!disp && !lv_display_get_default()) {
            TEST_ASSERT_EQUAL(LV_ROTATION_0, lv_display_get_rotation(disp));
        }
        else {
            TEST_ASSERT_EQUAL(rotations[i], lv_display_get_rotation(disp));
        }

        /* Original resolution should be the same */
        TEST_ASSERT_EQUAL_INT32(ori_hor_res, lv_display_get_original_horizontal_resolution(disp));
        TEST_ASSERT_EQUAL_INT32(ori_ver_res, lv_display_get_original_vertical_resolution(disp));

        /* verify resolution */
        switch(lv_display_get_rotation(disp)) {
            case LV_ROTATION_0:
            case LV_ROTATION_180:
                TEST_ASSERT_EQUAL_INT32(ori_physical_hor_res, lv_display_get_physical_horizontal_resolution(disp));
                TEST_ASSERT_EQUAL_INT32(ori_physical_ver_res, lv_display_get_physical_vertical_resolution(disp));
                TEST_ASSERT_EQUAL_INT32(ori_hor_res, lv_display_get_horizontal_resolution(disp));
                TEST_ASSERT_EQUAL_INT32(ori_ver_res, lv_display_get_vertical_resolution(disp));
                break;
            case LV_ROTATION_90:
            case LV_ROTATION_270:
                TEST_ASSERT_EQUAL_INT32(ori_physical_ver_res, lv_display_get_physical_horizontal_resolution(disp));
                TEST_ASSERT_EQUAL_INT32(ori_physical_hor_res, lv_display_get_physical_vertical_resolution(disp));
                TEST_ASSERT_EQUAL_INT32(ori_ver_res, lv_display_get_horizontal_resolution(disp));
                TEST_ASSERT_EQUAL_INT32(ori_hor_res, lv_display_get_vertical_resolution(disp));
                break;
            default:
                TEST_FAIL();
                break;
        }

        /* verify offset */
        switch(lv_display_get_rotation(disp)) {
            case LV_ROTATION_0:
                TEST_ASSERT_EQUAL_INT32(ori_offset_x, lv_display_get_offset_x(disp));
                TEST_ASSERT_EQUAL_INT32(ori_offset_y, lv_display_get_offset_y(disp));
                break;
            case LV_ROTATION_180:
                TEST_ASSERT_EQUAL_INT32(ori_physical_hor_res - ori_offset_x, lv_display_get_offset_x(disp));
                TEST_ASSERT_EQUAL_INT32(ori_physical_ver_res - ori_offset_y, lv_display_get_offset_y(disp));
                break;
            case LV_ROTATION_90:
                TEST_ASSERT_EQUAL_INT32(ori_offset_y, lv_display_get_offset_x(disp));
                TEST_ASSERT_EQUAL_INT32(ori_offset_x, lv_display_get_offset_y(disp));
                break;
            case LV_ROTATION_270:
                TEST_ASSERT_EQUAL_INT32(ori_physical_ver_res - ori_offset_y, lv_display_get_offset_x(disp));
                TEST_ASSERT_EQUAL_INT32(ori_physical_hor_res - ori_offset_x, lv_display_get_offset_y(disp));
                break;
            default:
                TEST_FAIL();
                break;
        }
    }
}

void test_display_resolution(void)
{
    lv_display_t * disp_def = lv_display_get_default();
    TEST_ASSERT_NOT_NULL(disp_def);

    lv_display_t * disp = lv_display_create(480, 320);
    TEST_ASSERT_NOT_NULL(disp);
    lv_display_set_default(disp);
    lv_display_set_flush_cb(disp, never_called);
    test_display_resolution_full_rotation(disp, 480, 320, 480, 320, 0, 0);

    lv_display_set_resolution(disp, 320, 480);
    lv_display_set_physical_resolution(disp, 240, 320);
    lv_display_set_offset(disp, 10, 20);
    test_display_resolution_full_rotation(disp, 320, 480, 240, 320, 10, 20);

    /* Set same resolution again */
    lv_display_set_resolution(disp, 320, 480);
    test_display_resolution_full_rotation(disp, 320, 480, 240, 320, 10, 20);

    /* Test default display */
    lv_display_set_resolution(lv_display_get_default(), 32, 48);
    lv_display_set_physical_resolution(lv_display_get_default(), 24, 32);
    lv_display_set_offset(lv_display_get_default(), 1, 2);
    test_display_resolution_full_rotation(disp, 32, 48, 24, 32, 1, 2);


    /* Restore default display */
    lv_display_set_default(disp_def);
    lv_display_delete(disp);
}

void test_display_dpi_tile_cnt_antialiasing(void)
{
#if LV_DRAW_DISABLE_TILED_RENDERING
    TEST_IGNORE();
#endif
    lv_display_t * disp_def = lv_display_get_default();
    TEST_ASSERT_NOT_NULL(disp_def);

    lv_display_t * disp = lv_display_create(480, 320);
    TEST_ASSERT_NOT_NULL(disp);
    lv_display_set_default(disp);
    lv_display_set_flush_cb(disp, never_called);

    /* Verify default values */
    TEST_ASSERT_EQUAL_INT32(LV_DPI_DEF, lv_display_get_dpi(disp));
    TEST_ASSERT_EQUAL_INT32(1, lv_display_get_tile_cnt(disp));
    TEST_ASSERT_EQUAL(LV_COLOR_DEPTH > 8 ? true : false, lv_display_get_antialiasing(disp));

    lv_display_set_dpi(disp, 80);
    TEST_ASSERT_EQUAL_INT32(80, lv_display_get_dpi(disp));
    TEST_ASSERT_EQUAL_INT32(TEST_DPX_CALC(80, 0), lv_dpx(0));
    TEST_ASSERT_EQUAL_INT32(TEST_DPX_CALC(80, 10), lv_dpx(10));
    TEST_ASSERT_EQUAL_INT32(TEST_DPX_CALC(80, 100), lv_display_dpx(disp, 100));

    lv_display_set_antialiasing(disp, false);
    TEST_ASSERT_FALSE(lv_display_get_antialiasing(disp));
    lv_display_set_antialiasing(disp, true);
    TEST_ASSERT_TRUE(lv_display_get_antialiasing(disp));
    lv_display_set_tile_cnt(disp, 10);
    TEST_ASSERT_EQUAL_INT32(10, lv_display_get_tile_cnt(disp));

    /* Test default display, should same affect the display */
    lv_display_set_dpi(lv_display_get_default(), 160);
    TEST_ASSERT_EQUAL_INT32(160, lv_display_get_dpi(lv_display_get_default()));
    lv_display_set_antialiasing(lv_display_get_default(), false);
    TEST_ASSERT_FALSE(lv_display_get_antialiasing(lv_display_get_default()));
    lv_display_set_antialiasing(lv_display_get_default(), true);
    TEST_ASSERT_TRUE(lv_display_get_antialiasing(lv_display_get_default()));
    lv_display_set_tile_cnt(lv_display_get_default(), 20);
    TEST_ASSERT_EQUAL_INT32(20, lv_display_get_tile_cnt(lv_display_get_default()));


    /* Restore default display */
    lv_display_set_default(disp_def);
    lv_display_delete(disp);
}

void test_display_delete_refr_timer(void)
{
    lv_display_t * disp = lv_display_create(480, 320);
    TEST_ASSERT_NOT_NULL(disp);
    lv_display_set_flush_cb(disp, never_called);

    TEST_ASSERT_NOT_NULL(lv_display_get_refr_timer(disp));
    lv_display_delete_refr_timer(disp);
    TEST_ASSERT_NULL(lv_display_get_refr_timer(disp));

    lv_display_delete(disp);
}

/*The memory a READ mapping of a display buffer shows: the caller's memory when it was imported in place*/
static const uint8_t * mapped_data(lv_draw_buf_t * buf)
{
    lv_draw_buf_mapping_t mapping;
    TEST_ASSERT_EQUAL(LV_RESULT_OK, lv_draw_buf_map(buf, NULL, LV_DRAW_BUF_ACCESS_READ, &mapping));
    const uint8_t * data = mapping.data;
    lv_draw_buf_unmap(&mapping);
    return data;
}

void test_display_buffers_with_stride(void)
{
    lv_display_t * disp = lv_display_create(32, 64);
    TEST_ASSERT_NOT_NULL(disp);
    lv_display_set_color_format(disp, LV_COLOR_FORMAT_ARGB8888);

    const uint32_t size = 32 * sizeof(uint32_t) * 64;
    uint8_t * mem1 = lv_malloc(size + LV_DRAW_BUF_ALIGN);
    uint8_t * mem2 = lv_malloc(size + LV_DRAW_BUF_ALIGN);
    TEST_ASSERT_NOT_NULL(mem1);
    TEST_ASSERT_NOT_NULL(mem2);
    uint8_t * buf1 = aligned_start(mem1);
    uint8_t * buf2 = aligned_start(mem2);

    TEST_ASSERT_EQUAL(LV_RESULT_OK, lv_display_set_buffers_with_stride(disp, buf1, buf2, size, LV_STRIDE_AUTO,
                                                                       LV_DISPLAY_RENDER_MODE_PARTIAL));
    TEST_ASSERT_EQUAL_PTR(buf1, mapped_data(disp->buf_1));
    TEST_ASSERT_EQUAL_PTR(buf2, mapped_data(disp->buf_2));

    TEST_ASSERT_EQUAL(LV_RESULT_OK, lv_display_set_buffers_with_stride(disp, buf1, buf2, size, 32 * sizeof(uint32_t),
                                                                       LV_DISPLAY_RENDER_MODE_PARTIAL));
    TEST_ASSERT_EQUAL_PTR(buf1, mapped_data(disp->buf_1));
    TEST_ASSERT_EQUAL_PTR(buf2, mapped_data(disp->buf_2));

    TEST_ASSERT_EQUAL(LV_RESULT_OK, lv_display_set_buffers_with_stride(disp, buf1, buf2, size, 32 * sizeof(uint32_t),
                                                                       LV_DISPLAY_RENDER_MODE_DIRECT));
    TEST_ASSERT_EQUAL_PTR(buf1, mapped_data(disp->buf_1));
    TEST_ASSERT_EQUAL_PTR(buf2, mapped_data(disp->buf_2));

    lv_display_delete(disp);
    lv_free(mem1);
    lv_free(mem2);
}

void test_display_layers(void)
{
    lv_obj_t * parents[] = {
        lv_layer_bottom(), /* Bottom layer should be covered by screen active */
        lv_screen_active(),
        lv_layer_top(),
        lv_layer_sys(),
    };

    static const lv_palette_t palettes[] = {
        LV_PALETTE_RED,
        LV_PALETTE_GREEN,
        LV_PALETTE_BLUE,
        LV_PALETTE_YELLOW,
    };

    static const char * layer_names[] = {
        "Layer Bottom",
        "Screen Active",
        "Layer Top",
        "Layer Sys",
    };

    for(size_t i = 0; i < sizeof(parents) / sizeof(parents[0]); i++) {
        lv_obj_t * obj = lv_obj_create(parents[i]);
        lv_obj_align(obj, LV_ALIGN_CENTER, 20 * i, 20 * i);
        lv_obj_set_style_opa(obj, LV_OPA_50, LV_PART_MAIN);
        lv_obj_set_style_bg_color(obj, lv_palette_main(palettes[i]), LV_PART_MAIN);

        lv_obj_t * label = lv_label_create(obj);
        lv_label_set_text_fmt(label, "%s", layer_names[i]);
        lv_obj_center(label);
    }

    TEST_ASSERT_EQUAL_SCREENSHOT("display_layers.png");

    lv_display_t * disp_def = lv_display_get_default();
    TEST_ASSERT_NOT_NULL(disp_def);

    TEST_ASSERT_NOT_NULL(lv_display_get_screen_active(lv_display_get_default()));
    TEST_ASSERT_NULL(lv_display_get_screen_prev(lv_display_get_default()));
    TEST_ASSERT_NOT_NULL(lv_display_get_layer_top(lv_display_get_default()));
    TEST_ASSERT_NOT_NULL(lv_display_get_layer_sys(lv_display_get_default()));
    TEST_ASSERT_NOT_NULL(lv_display_get_layer_bottom(lv_display_get_default()));


    lv_display_set_default(disp_def);
}

void test_display_screens(void)
{
    lv_display_t * disp = lv_display_get_default();
    lv_obj_t * first = lv_screen_active();

    /*Only the default screen, the layers are not screens*/
    TEST_ASSERT_EQUAL_UINT32(1, lv_display_get_screen_count(disp));
    TEST_ASSERT_EQUAL_PTR(first, lv_display_get_screen(disp, 0));

    lv_obj_t * second = lv_obj_create(NULL);
    lv_obj_t * third = lv_obj_create(NULL);
    TEST_ASSERT_EQUAL_UINT32(3, lv_display_get_screen_count(disp));
    TEST_ASSERT_EQUAL_PTR(first, lv_display_get_screen(disp, 0));
    TEST_ASSERT_EQUAL_PTR(second, lv_display_get_screen(disp, 1));
    TEST_ASSERT_EQUAL_PTR(third, lv_display_get_screen(disp, 2));

    /*Deleting a screen shifts the ones after it*/
    lv_obj_delete(second);
    TEST_ASSERT_EQUAL_UINT32(2, lv_display_get_screen_count(disp));
    TEST_ASSERT_EQUAL_PTR(third, lv_display_get_screen(disp, 1));

    /*Deleting every screen but the active one, from the last index down*/
    for(uint32_t i = lv_display_get_screen_count(disp); i > 0; i--) {
        lv_obj_t * scr = lv_display_get_screen(disp, i - 1);
        if(scr != lv_screen_active()) lv_obj_delete(scr);
    }
    TEST_ASSERT_EQUAL_UINT32(1, lv_display_get_screen_count(disp));
    TEST_ASSERT_EQUAL_PTR(first, lv_display_get_screen(disp, 0));
}

void test_display_active_time(void)
{
    lv_display_t * disp_def = lv_display_get_default();

    lv_display_trigger_activity(disp_def);
    lv_tick_inc(1000);
    TEST_ASSERT_EQUAL_UINT32(1000, lv_display_get_inactive_time(disp_def));

    lv_display_trigger_activity(disp_def);
    lv_tick_inc(1000);
    TEST_ASSERT_EQUAL_UINT32(1000, lv_display_get_inactive_time(lv_display_get_default()));


    lv_display_set_default(disp_def);
}

void test_display_rotate_point(void)
{
    lv_display_t * disp = lv_display_create(480, 320);
    TEST_ASSERT_NOT_NULL(disp);
    lv_display_set_flush_cb(disp, never_called);

    lv_point_t point;

    lv_display_set_rotation(disp, LV_ROTATION_0);
    point.x = 10;
    point.y = 20;
    lv_display_rotate_point(disp, &point);
    TEST_ASSERT_EQUAL_INT32(10, point.x);
    TEST_ASSERT_EQUAL_INT32(20, point.y);

    lv_display_set_rotation(disp, LV_ROTATION_90);
    point.x = 10;
    point.y = 20;
    lv_display_rotate_point(disp, &point);
    TEST_ASSERT_EQUAL_INT32(320 - 20 - 1, point.x);
    TEST_ASSERT_EQUAL_INT32(10, point.y);

    lv_display_set_rotation(disp, LV_ROTATION_180);
    point.x = 10;
    point.y = 20;
    lv_display_rotate_point(disp, &point);
    TEST_ASSERT_EQUAL_INT32(480 - 10 - 1, point.x);
    TEST_ASSERT_EQUAL_INT32(320 - 20 - 1, point.y);

    lv_display_set_rotation(disp, LV_ROTATION_270);
    point.x = 10;
    point.y = 20;
    lv_display_rotate_point(disp, &point);
    TEST_ASSERT_EQUAL_INT32(20, point.x);
    TEST_ASSERT_EQUAL_INT32(480 - 10 - 1, point.y);

    lv_display_delete(disp);
}

void test_display_create_draw_buffers_full_screen(void)
{
    g_disp = lv_display_create(80, 60);
    lv_display_set_color_format(g_disp, LV_COLOR_FORMAT_RGB565);
    lv_display_set_flush_cb(g_disp, dummy_flush_cb);

    TEST_ASSERT_EQUAL(LV_RESULT_OK, lv_display_create_draw_buffers(g_disp, 2, 0, LV_DISPLAY_RENDER_MODE_DIRECT));

    TEST_ASSERT_EQUAL(LV_DISPLAY_RENDER_MODE_DIRECT, lv_display_get_render_mode(g_disp));
    TEST_ASSERT_TRUE(lv_display_is_double_buffered(g_disp));
    TEST_ASSERT_NULL(g_disp->buf_3);
    uint32_t full_size = import_stride(80, LV_COLOR_FORMAT_RGB565) * 60;
    TEST_ASSERT_GREATER_OR_EQUAL_UINT32(full_size, lv_draw_buf_get_content_size(g_disp->buf_1));
    TEST_ASSERT_GREATER_OR_EQUAL_UINT32(full_size, lv_draw_buf_get_content_size(g_disp->buf_2));

    /*The buffers are usable for rendering*/
    lv_obj_invalidate(lv_display_get_screen_active(g_disp));
    lv_display_refr_timer(lv_display_get_refr_timer(g_disp));
}

void test_display_create_draw_buffers_partial_size(void)
{
    const uint32_t buf_size = import_stride(80, LV_COLOR_FORMAT_RGB565) * 10;
    g_disp = lv_display_create(80, 60);
    lv_display_set_color_format(g_disp, LV_COLOR_FORMAT_RGB565);
    lv_display_set_flush_cb(g_disp, dummy_flush_cb);

    TEST_ASSERT_EQUAL(LV_RESULT_OK, lv_display_create_draw_buffers(g_disp, 1, buf_size,
                                                                   LV_DISPLAY_RENDER_MODE_PARTIAL));

    TEST_ASSERT_EQUAL(LV_DISPLAY_RENDER_MODE_PARTIAL, lv_display_get_render_mode(g_disp));
    TEST_ASSERT_FALSE(lv_display_is_double_buffered(g_disp));
    TEST_ASSERT_EQUAL_UINT32(10, g_disp->buf_1->header.h);
    TEST_ASSERT_GREATER_OR_EQUAL_UINT32(buf_size, lv_display_get_draw_buf_size(g_disp));

    lv_obj_invalidate(lv_display_get_screen_active(g_disp));
    lv_display_refr_timer(lv_display_get_refr_timer(g_disp));
}

void test_display_create_draw_buffers_triple(void)
{
    g_disp = lv_display_create(80, 60);
    lv_display_set_flush_cb(g_disp, dummy_flush_cb);

    TEST_ASSERT_EQUAL(LV_RESULT_OK, lv_display_create_draw_buffers(g_disp, 3, 0, LV_DISPLAY_RENDER_MODE_DIRECT));
    TEST_ASSERT_NOT_NULL(g_disp->buf_3);

    /*The buffers rotate like with a third buffer passed to lv_display_set_draw_buffers()*/
    lv_draw_buf_t * bufs[3] = {g_disp->buf_1, g_disp->buf_2, g_disp->buf_3};
    for(uint32_t i = 1; i <= 3; i++) {
        lv_obj_invalidate(lv_display_get_screen_active(g_disp));
        lv_display_refr_timer(lv_display_get_refr_timer(g_disp));
        TEST_ASSERT_EQUAL_PTR(bufs[i % 3], lv_display_get_buf_active(g_disp));
    }
}

void test_display_created_draw_buffers_are_freed_on_delete(void)
{
    size_t allocs_before = lv_test_get_allocation_count();

    lv_display_t * disp = lv_display_create(80, 60);
    lv_display_set_flush_cb(disp, dummy_flush_cb);
    TEST_ASSERT_EQUAL(LV_RESULT_OK, lv_display_create_draw_buffers(disp, 3, 0, LV_DISPLAY_RENDER_MODE_FULL));
    lv_display_delete(disp);

    TEST_ASSERT_NO_MEM_LEAK(allocs_before);
}

void test_display_create_draw_buffers_again_frees_the_previous_ones(void)
{
    size_t allocs_before = lv_test_get_allocation_count();

    g_disp = lv_display_create(80, 60);
    lv_display_set_flush_cb(g_disp, dummy_flush_cb);
    TEST_ASSERT_EQUAL(LV_RESULT_OK, lv_display_create_draw_buffers(g_disp, 2, 0, LV_DISPLAY_RENDER_MODE_DIRECT));
    TEST_ASSERT_EQUAL(LV_RESULT_OK, lv_display_create_draw_buffers(g_disp, 1, 0, LV_DISPLAY_RENDER_MODE_FULL));
    TEST_ASSERT_FALSE(lv_display_is_double_buffered(g_disp));

    lv_display_delete(g_disp);
    g_disp = NULL;
    TEST_ASSERT_NO_MEM_LEAK(allocs_before);
}

void test_display_set_draw_buffers_frees_the_created_ones_but_not_its_own(void)
{
    size_t allocs_before = lv_test_get_allocation_count();

    g_disp = lv_display_create(80, 60);
    lv_display_set_flush_cb(g_disp, dummy_flush_cb);
    TEST_ASSERT_EQUAL(LV_RESULT_OK, lv_display_create_draw_buffers(g_disp, 2, 0, LV_DISPLAY_RENDER_MODE_DIRECT));

    lv_color_format_t cf = lv_display_get_color_format(g_disp);
    g_user_buf[0] = lv_draw_buf_create_display(lv_draw_buf_get_default_interface(), 80, 60, cf);
    g_user_buf[1] = lv_draw_buf_create_display(lv_draw_buf_get_default_interface(), 80, 60, cf);
    TEST_ASSERT_NOT_NULL(g_user_buf[0]);
    TEST_ASSERT_NOT_NULL(g_user_buf[1]);
    lv_display_set_draw_buffers(g_disp, g_user_buf[0], g_user_buf[1], NULL);
    TEST_ASSERT_EQUAL_PTR(g_user_buf[0], g_disp->buf_1);

    /*The display doesn't free buffers it was given*/
    lv_display_delete(g_disp);
    g_disp = NULL;
    TEST_ASSERT_EQUAL_UINT32(80, g_user_buf[0]->header.w);

    lv_draw_buf_destroy(g_user_buf[0]);
    lv_draw_buf_destroy(g_user_buf[1]);
    g_user_buf[0] = NULL;
    g_user_buf[1] = NULL;
    TEST_ASSERT_NO_MEM_LEAK(allocs_before);
}

void test_display_set_buffers_frees_the_created_ones(void)
{
    static LV_ATTRIBUTE_MEM_ALIGN uint8_t user_buf[LV_DRAW_BUF_SIZE(80, 10, LV_COLOR_FORMAT_RGB565)];
    size_t allocs_before = lv_test_get_allocation_count();

    g_disp = lv_display_create(80, 60);
    lv_display_set_color_format(g_disp, LV_COLOR_FORMAT_RGB565);
    lv_display_set_flush_cb(g_disp, dummy_flush_cb);
    TEST_ASSERT_EQUAL(LV_RESULT_OK, lv_display_create_draw_buffers(g_disp, 2, 0, LV_DISPLAY_RENDER_MODE_DIRECT));
    lv_display_set_buffers(g_disp, aligned_start(user_buf), NULL,
                           sizeof(user_buf) - LV_DRAW_BUF_ALIGN, LV_DISPLAY_RENDER_MODE_PARTIAL);
    TEST_ASSERT_FALSE(lv_display_is_double_buffered(g_disp));

    lv_display_delete(g_disp);
    g_disp = NULL;
    TEST_ASSERT_NO_MEM_LEAK(allocs_before);
}


void test_display_set_buffers_imports_the_memory(void)
{
    static LV_ATTRIBUTE_MEM_ALIGN uint8_t user_buf1[LV_DRAW_BUF_SIZE(80, 10, LV_COLOR_FORMAT_RGB565)];
    static LV_ATTRIBUTE_MEM_ALIGN uint8_t user_buf2[LV_DRAW_BUF_SIZE(80, 10, LV_COLOR_FORMAT_RGB565)];
    uint8_t * buf1 = aligned_start(user_buf1);
    uint8_t * buf2 = aligned_start(user_buf2);
    const lv_draw_buf_interface_t * ifc = lv_draw_buf_get_default_interface();
    const uint32_t stride = lv_draw_buf_get_import_stride(ifc, 80, LV_COLOR_FORMAT_RGB565);

    g_disp = lv_display_create(80, 60);
    lv_display_set_color_format(g_disp, LV_COLOR_FORMAT_RGB565);
    lv_display_set_flush_cb(g_disp, dummy_flush_cb);
    TEST_ASSERT_EQUAL(LV_RESULT_OK, lv_display_set_buffers(g_disp, buf1, buf2, stride * 10,
                                                           LV_DISPLAY_RENDER_MODE_PARTIAL));

    lv_draw_buf_t * bufs[2] = {g_disp->buf_1, g_disp->buf_2};
    uint8_t * mems[2] = {buf1, buf2};
    for(uint32_t i = 0; i < 2; i++) {
        TEST_ASSERT_NOT_NULL(bufs[i]);
        TEST_ASSERT_EQUAL_PTR(ifc, bufs[i]->ifc);
        TEST_ASSERT_EQUAL_PTR(mems[i], mapped_data(bufs[i]));
        const lv_image_header_t * header = lv_draw_buf_get_header(bufs[i]);
        TEST_ASSERT_EQUAL_UINT32(80, header->w);
        TEST_ASSERT_EQUAL_UINT32(10, header->h);
        TEST_ASSERT_EQUAL(LV_COLOR_FORMAT_RGB565, header->cf);
        TEST_ASSERT_EQUAL_UINT32(stride, header->stride);
    }

    /*The imported buffers are usable for rendering*/
    lv_obj_invalidate(lv_display_get_screen_active(g_disp));
    lv_display_refr_timer(lv_display_get_refr_timer(g_disp));
}

void test_display_set_buffers_imports_are_freed_on_delete(void)
{
    static LV_ATTRIBUTE_MEM_ALIGN uint8_t user_buf1[LV_DRAW_BUF_SIZE(80, 10, LV_COLOR_FORMAT_RGB565)];
    static LV_ATTRIBUTE_MEM_ALIGN uint8_t user_buf2[LV_DRAW_BUF_SIZE(80, 10, LV_COLOR_FORMAT_RGB565)];
    size_t allocs_before = lv_test_get_allocation_count();

    g_disp = lv_display_create(80, 60);
    lv_display_set_color_format(g_disp, LV_COLOR_FORMAT_RGB565);
    lv_display_set_flush_cb(g_disp, dummy_flush_cb);
    lv_display_set_buffers(g_disp, aligned_start(user_buf1),
                           aligned_start(user_buf2),
                           sizeof(user_buf1) - LV_DRAW_BUF_ALIGN, LV_DISPLAY_RENDER_MODE_PARTIAL);
    TEST_ASSERT_TRUE(lv_display_is_double_buffered(g_disp));

    /*Frees the imported buffers, but not the static memory (ASan reports a bad free)*/
    lv_display_delete(g_disp);
    g_disp = NULL;
    TEST_ASSERT_NO_MEM_LEAK(allocs_before);
}

void test_display_set_buffers_again_frees_the_previous_imports(void)
{
    static LV_ATTRIBUTE_MEM_ALIGN uint8_t user_buf1[LV_DRAW_BUF_SIZE(80, 10, LV_COLOR_FORMAT_RGB565)];
    static LV_ATTRIBUTE_MEM_ALIGN uint8_t user_buf2[LV_DRAW_BUF_SIZE(80, 10, LV_COLOR_FORMAT_RGB565)];
    uint8_t * buf1 = aligned_start(user_buf1);
    uint8_t * buf2 = aligned_start(user_buf2);
    const uint32_t buf_size = sizeof(user_buf1) - LV_DRAW_BUF_ALIGN;
    size_t allocs_before = lv_test_get_allocation_count();

    g_disp = lv_display_create(80, 60);
    lv_display_set_color_format(g_disp, LV_COLOR_FORMAT_RGB565);
    lv_display_set_flush_cb(g_disp, dummy_flush_cb);
    lv_display_set_buffers(g_disp, buf1, buf2, buf_size, LV_DISPLAY_RENDER_MODE_PARTIAL);
    lv_display_set_buffers(g_disp, buf2, NULL, buf_size, LV_DISPLAY_RENDER_MODE_PARTIAL);
    TEST_ASSERT_FALSE(lv_display_is_double_buffered(g_disp));
    TEST_ASSERT_EQUAL_PTR(buf2, mapped_data(g_disp->buf_1));

    lv_display_delete(g_disp);
    g_disp = NULL;
    TEST_ASSERT_NO_MEM_LEAK(allocs_before);
}

void test_display_set_draw_buffers_frees_the_imports_but_not_its_own(void)
{
    static LV_ATTRIBUTE_MEM_ALIGN uint8_t user_buf1[LV_DRAW_BUF_SIZE(80, 10, LV_COLOR_FORMAT_RGB565)];
    size_t allocs_before = lv_test_get_allocation_count();

    g_disp = lv_display_create(80, 60);
    lv_display_set_color_format(g_disp, LV_COLOR_FORMAT_RGB565);
    lv_display_set_flush_cb(g_disp, dummy_flush_cb);
    lv_display_set_buffers(g_disp, aligned_start(user_buf1), NULL,
                           sizeof(user_buf1) - LV_DRAW_BUF_ALIGN, LV_DISPLAY_RENDER_MODE_PARTIAL);

    g_user_buf[0] = lv_draw_buf_create_display(lv_draw_buf_get_default_interface(), 80, 60, LV_COLOR_FORMAT_RGB565);
    TEST_ASSERT_NOT_NULL(g_user_buf[0]);
    lv_display_set_draw_buffers(g_disp, g_user_buf[0], NULL, NULL);
    TEST_ASSERT_EQUAL_PTR(g_user_buf[0], g_disp->buf_1);

    /*The display doesn't free buffers it was given*/
    lv_display_delete(g_disp);
    g_disp = NULL;
    TEST_ASSERT_EQUAL_UINT32(80, g_user_buf[0]->header.w);

    lv_draw_buf_destroy(g_user_buf[0]);
    g_user_buf[0] = NULL;
    TEST_ASSERT_NO_MEM_LEAK(allocs_before);
}


void test_display_set_buffers_aligns_an_unaligned_start(void)
{
    static LV_ATTRIBUTE_MEM_ALIGN uint8_t user_buf1[LV_DRAW_BUF_SIZE(80, 10, LV_COLOR_FORMAT_RGB565) +
                                                    LV_DRAW_BUF_ALIGN];
    const lv_draw_buf_interface_t * ifc = lv_draw_buf_get_default_interface();
    const uint32_t stride = lv_draw_buf_get_import_stride(ifc, 80, LV_COLOR_FORMAT_RGB565);
    const lv_uintptr_t align = lv_draw_buf_get_import_align(ifc);
    if(align <= 1) TEST_IGNORE_MESSAGE("every address is aligned");

    /*One byte past an aligned address, with exactly 10 rows left after the next aligned one*/
    uint8_t * start = aligned_start(user_buf1) + 1;
    uint8_t * aligned = (uint8_t *)LV_ROUND_UP((lv_uintptr_t)start, align);
    const uint32_t buf_size = (uint32_t)(aligned - start) + stride * 10;

    g_disp = lv_display_create(80, 60);
    lv_display_set_color_format(g_disp, LV_COLOR_FORMAT_RGB565);
    lv_display_set_flush_cb(g_disp, dummy_flush_cb);
    TEST_ASSERT_EQUAL(LV_RESULT_OK, lv_display_set_buffers(g_disp, start, NULL, buf_size,
                                                           LV_DISPLAY_RENDER_MODE_PARTIAL));

    /*The rows are what fits after the start is aligned*/
    TEST_ASSERT_NOT_NULL(g_disp->buf_1);
    TEST_ASSERT_EQUAL_PTR(aligned, mapped_data(g_disp->buf_1));
    TEST_ASSERT_EQUAL_UINT32(10, lv_draw_buf_get_header(g_disp->buf_1)->h);

    lv_obj_invalidate(lv_display_get_screen_active(g_disp));
    lv_display_refr_timer(lv_display_get_refr_timer(g_disp));
}

void test_display_set_buffers_keeps_the_previous_buffers_when_the_import_fails(void)
{
    static LV_ATTRIBUTE_MEM_ALIGN uint8_t user_buf1[LV_DRAW_BUF_SIZE(100, 10, LV_COLOR_FORMAT_RGB565)];
    static LV_ATTRIBUTE_MEM_ALIGN uint8_t user_buf2[LV_DRAW_BUF_SIZE(100, 10, LV_COLOR_FORMAT_RGB565)];
    const lv_draw_buf_interface_t * ifc = lv_draw_buf_get_default_interface();
    size_t allocs_before = lv_test_get_allocation_count();

    g_disp = lv_display_create(80, 60);
    lv_display_set_color_format(g_disp, LV_COLOR_FORMAT_RGB565);
    lv_display_set_flush_cb(g_disp, dummy_flush_cb);
    TEST_ASSERT_EQUAL(LV_RESULT_OK, lv_display_create_draw_buffers(g_disp, 2, 0, LV_DISPLAY_RENDER_MODE_DIRECT));
    lv_draw_buf_t * buf_1 = g_disp->buf_1;
    lv_draw_buf_t * buf_2 = g_disp->buf_2;

    /*Large enough, but one byte past a stride the interface uses: the import refuses it*/
    const uint32_t stride = lv_draw_buf_get_import_stride(ifc, 80, LV_COLOR_FORMAT_RGB565) + 1;
    TEST_ASSERT_EQUAL(LV_RESULT_INVALID, lv_display_set_buffers_with_stride(g_disp, aligned_start(user_buf1),
                                                                            aligned_start(user_buf2), stride * 10,
                                                                            stride, LV_DISPLAY_RENDER_MODE_PARTIAL));

    TEST_ASSERT_EQUAL_PTR(buf_1, g_disp->buf_1);
    TEST_ASSERT_EQUAL_PTR(buf_2, g_disp->buf_2);
    TEST_ASSERT_EQUAL(LV_DISPLAY_RENDER_MODE_DIRECT, lv_display_get_render_mode(g_disp));

    lv_display_delete(g_disp);
    g_disp = NULL;
    TEST_ASSERT_NO_MEM_LEAK(allocs_before);
}

#endif
