#if LV_BUILD_TEST
#include "../lvgl.h"

#include "unity/unity.h"

/*The interface of the buffers that the default display draws*/
static inline const lv_draw_buf_interface_t * display_ifc(void)
{
    return lv_display_get_draw_buf_interface(lv_display_get_default());
}


static uint32_t buf[LV_TEST_WIDTH_TO_STRIDE(100, 4) * 100 + LV_DRAW_BUF_ALIGN];
static const char lottie_30_fps[] =
    "{\"v\":\"5.7.4\",\"fr\":30,\"ip\":0,\"op\":60,\"w\":1,\"h\":1,\"layers\":[]}";
extern const uint8_t test_lottie_approve[];
extern const size_t test_lottie_approve_size;
static lv_draw_buf_t * g_draw_buf;

/*Due to different floating point precision
 *the rendered images are slightly different on different architectures
 *So compare the screenshots only on AMD64*/
#ifdef NON_AMD64_BUILD
    #undef TEST_ASSERT_EQUAL_SCREENSHOT
    #define TEST_ASSERT_EQUAL_SCREENSHOT(path) (void) path
#endif

void setUp(void)
{

}

void tearDown(void)
{
    lv_obj_clean(lv_screen_active());
    lv_draw_buf_destroy(g_draw_buf);
    g_draw_buf = NULL;
}

void test_lottie_simple(void)
{
    lv_obj_t * lottie = lv_lottie_create(lv_screen_active());
    lv_lottie_set_buffer(lottie, buf, sizeof(buf), 100, 100);
    lv_lottie_set_src_data(lottie, test_lottie_approve, test_lottie_approve_size);
    lv_obj_center(lottie);

    TEST_ASSERT_EQUAL_SCREENSHOT("widgets/lottie_1.png");

    /*Wait a little*/
    lv_test_fast_forward(200);
    TEST_ASSERT_EQUAL_SCREENSHOT("widgets/lottie_2.png");

    /*Should be the last frame*/
    lv_test_fast_forward(750);
    TEST_ASSERT_EQUAL_SCREENSHOT("widgets/lottie_3.png");

    /*Setting a source should reset the animation*/
    lv_lottie_set_src_data(lottie, test_lottie_approve, test_lottie_approve_size);

    /*Should reset automatically*/
    lv_test_fast_forward(200);
    TEST_ASSERT_EQUAL_SCREENSHOT("widgets/lottie_2.png");
}

void test_lottie_load_from_file(void)
{
    lv_obj_t * lottie = lv_lottie_create(lv_screen_active());
    lv_lottie_set_buffer(lottie, buf, sizeof(buf), 100, 100);
    lv_lottie_set_src_file(lottie, "src/test_assets/test_lottie_approve.json");
    lv_obj_center(lottie);
    TEST_ASSERT_EQUAL_SCREENSHOT("widgets/lottie_1.png");

    /*Wait a little*/
    lv_test_fast_forward(200);
    TEST_ASSERT_EQUAL_SCREENSHOT("widgets/lottie_2.png");

    /*Should be the last frame*/
    lv_test_fast_forward(750);
    TEST_ASSERT_EQUAL_SCREENSHOT("widgets/lottie_3.png");

    /*Setting a source should reset the animation*/
    lv_lottie_set_src_data(lottie, test_lottie_approve, test_lottie_approve_size);

    /*Should reset automatically*/
    lv_test_fast_forward(200);
    TEST_ASSERT_EQUAL_SCREENSHOT("widgets/lottie_2.png");
}

void test_lottie_uses_source_duration(void)
{
    lv_obj_t * lottie = lv_lottie_create(lv_screen_active());
    lv_lottie_set_src_data(lottie, lottie_30_fps, sizeof(lottie_30_fps) - 1);

    TEST_ASSERT_EQUAL_UINT32(2000, lv_lottie_get_anim(lottie)->duration);
}

static lv_obj_t * create_finished_lottie(void)
{
    lv_obj_t * lottie = lv_lottie_create(lv_screen_active());
    lv_lottie_set_buffer(lottie, buf, sizeof(buf), 100, 100);
    lv_lottie_set_src_data(lottie, test_lottie_approve, test_lottie_approve_size);
    lv_obj_center(lottie);

    lv_anim_t * anim = lv_lottie_get_anim(lottie);
    lv_anim_set_repeat_count(anim, 1);
    lv_test_fast_forward(lv_anim_get_time(anim) + 100);
    return lottie;
}

void test_lottie_reload_data_after_completion(void)
{
    lv_obj_t * lottie = create_finished_lottie();
    TEST_ASSERT_NULL(lv_lottie_get_anim(lottie));

    lv_lottie_set_src_data(lottie, test_lottie_approve, test_lottie_approve_size);
    TEST_ASSERT_NOT_NULL(lv_lottie_get_anim(lottie));
    lv_test_fast_forward(200);
    TEST_ASSERT_EQUAL_SCREENSHOT("widgets/lottie_2.png");
}

void test_lottie_reload_file_after_completion(void)
{
    lv_obj_t * lottie = create_finished_lottie();
    TEST_ASSERT_NULL(lv_lottie_get_anim(lottie));

    lv_lottie_set_src_file(lottie, "src/test_assets/test_lottie_approve.json");
    TEST_ASSERT_NOT_NULL(lv_lottie_get_anim(lottie));
    lv_test_fast_forward(200);
    TEST_ASSERT_EQUAL_SCREENSHOT("widgets/lottie_2.png");
}

void test_lottie_change_buffers_after_completion(void)
{
    lv_obj_t * lottie = create_finished_lottie();
    TEST_ASSERT_NULL(lv_lottie_get_anim(lottie));

    lv_lottie_set_buffer(lottie, buf, sizeof(buf), 50, 50);
    TEST_ASSERT_NULL(lv_lottie_get_anim(lottie));

    g_draw_buf = lv_draw_buf_create_image(display_ifc(), 50, 50,
                                          LV_COLOR_FORMAT_ARGB8888_PREMULTIPLIED);
    TEST_ASSERT_NOT_NULL(g_draw_buf);
    lv_lottie_set_draw_buf(lottie, g_draw_buf);
    TEST_ASSERT_NULL(lv_lottie_get_anim(lottie));

    /*Hidden widgets use a different path when their buffers change.*/
    lv_obj_set_hidden(lottie, true);
    lv_lottie_set_buffer(lottie, buf, sizeof(buf), 100, 100);
    TEST_ASSERT_NULL(lv_lottie_get_anim(lottie));
}

static void animation_deleted_cb(lv_anim_t * anim)
{
    bool * deleted = lv_anim_get_user_data(anim);
    *deleted = true;
}

void test_lottie_reload_after_animation_deleted(void)
{
    lv_obj_t * lottie = lv_lottie_create(lv_screen_active());
    bool deleted = false;
    lv_anim_t * anim = lv_lottie_get_anim(lottie);
    lv_anim_set_user_data(anim, &deleted);
    lv_anim_set_deleted_cb(anim, animation_deleted_cb);
    lv_anim_delete(lottie, NULL);
    TEST_ASSERT_TRUE(deleted);
    TEST_ASSERT_NULL(lv_lottie_get_anim(lottie));

    lv_lottie_set_src_data(lottie, lottie_30_fps, sizeof(lottie_30_fps) - 1);
    anim = lv_lottie_get_anim(lottie);
    TEST_ASSERT_NOT_NULL(anim);
    TEST_ASSERT_EQUAL_UINT32(2000, lv_anim_get_time(anim));
}

static void reload_on_completion_cb(lv_anim_t * anim)
{
    lv_lottie_set_src_data(anim->var, test_lottie_approve, test_lottie_approve_size);
}

void test_lottie_reload_in_completed_callback(void)
{
    lv_obj_t * lottie = lv_lottie_create(lv_screen_active());
    lv_lottie_set_buffer(lottie, buf, sizeof(buf), 100, 100);
    lv_lottie_set_src_data(lottie, test_lottie_approve, test_lottie_approve_size);
    lv_obj_center(lottie);

    lv_anim_t * anim = lv_lottie_get_anim(lottie);
    lv_anim_set_repeat_count(anim, 1);
    lv_anim_set_completed_cb(anim, reload_on_completion_cb);
    lv_test_fast_forward(lv_anim_get_time(anim) + 200);

    anim = lv_lottie_get_anim(lottie);
    TEST_ASSERT_NOT_NULL(anim);
    TEST_ASSERT_EQUAL_UINT32(LV_ANIM_REPEAT_INFINITE, lv_anim_get_repeat_count(anim));
}

void test_lottie_reload_preserves_animation_settings(void)
{
    lv_obj_t * lottie = lv_lottie_create(lv_screen_active());
    lv_lottie_set_src_data(lottie, lottie_30_fps, sizeof(lottie_30_fps) - 1);
    lv_anim_t * anim = lv_lottie_get_anim(lottie);
    lv_anim_set_repeat_count(anim, 3);
    lv_anim_set_completed_cb(anim, reload_on_completion_cb);

    lv_lottie_set_src_data(lottie, test_lottie_approve, test_lottie_approve_size);
    TEST_ASSERT_EQUAL_PTR(anim, lv_lottie_get_anim(lottie));
    TEST_ASSERT_EQUAL_UINT32(3, lv_anim_get_repeat_count(anim));
    TEST_ASSERT_TRUE(anim->completed_cb == reload_on_completion_cb);

    lv_lottie_set_src_file(lottie, "src/test_assets/test_lottie_approve.json");
    TEST_ASSERT_EQUAL_PTR(anim, lv_lottie_get_anim(lottie));
    TEST_ASSERT_EQUAL_UINT32(3, lv_anim_get_repeat_count(anim));
    TEST_ASSERT_TRUE(anim->completed_cb == reload_on_completion_cb);
}

void test_lottie_restart_copied_animation_while_hidden(void)
{
    lv_obj_t * lottie = lv_lottie_create(lv_screen_active());
    lv_lottie_set_buffer(lottie, buf, sizeof(buf), 100, 100);
    lv_lottie_set_src_data(lottie, test_lottie_approve, test_lottie_approve_size);
    lv_obj_center(lottie);
    lv_test_fast_forward(200);

    lv_anim_t copy = *lv_lottie_get_anim(lottie);
    lv_anim_delete(lottie, NULL);
    lv_obj_set_hidden(lottie, true);
    lv_anim_t * restarted = lv_anim_start(&copy);
    TEST_ASSERT_NOT_NULL(restarted);

    lv_test_fast_forward(200);
    TEST_ASSERT_EQUAL_PTR(restarted, lv_lottie_get_anim(lottie));
    lv_obj_set_hidden(lottie, false);
    lv_test_fast_forward(200);
    TEST_ASSERT_EQUAL_PTR(restarted, lv_lottie_get_anim(lottie));
}

void test_lottie_missing_settings(void)
{
    uint32_t tmp_buf[LV_TEST_WIDTH_TO_STRIDE(100, 4) * 100 + LV_DRAW_BUF_ALIGN];

    lv_obj_t * lottie1 = lv_lottie_create(lv_screen_active());
    lv_lottie_set_buffer(lottie1, tmp_buf, sizeof(tmp_buf), 100, 100);

    /*Shouldn't crash without source*/
    lv_timer_handler();

    lv_obj_t * lottie2 = lv_lottie_create(lv_screen_active());
    /*Set the source first*/
    lv_lottie_set_src_data(lottie2, test_lottie_approve, test_lottie_approve_size);

    /*Shouldn't crash without buffer*/
    lv_timer_handler();

    lv_lottie_set_buffer(lottie2, buf, sizeof(buf), 100, 100);

    lv_obj_center(lottie2);
    lv_test_fast_forward(950);
    TEST_ASSERT_EQUAL_SCREENSHOT("widgets/lottie_3.png");
}

void test_lottie_rescale(void)
{
    lv_obj_t * lottie = lv_lottie_create(lv_screen_active());
    lv_lottie_set_buffer(lottie, buf, sizeof(buf), 100, 100);
    lv_lottie_set_src_data(lottie, test_lottie_approve, test_lottie_approve_size);
    lv_obj_center(lottie);

    /*Wait a little*/
    lv_test_fast_forward(200);
    TEST_ASSERT_EQUAL_SCREENSHOT("widgets/lottie_2.png");

    lv_lottie_set_buffer(lottie, buf, sizeof(buf), 50, 50);
    TEST_ASSERT_EQUAL_SCREENSHOT("widgets/lottie_2_small.png");

    /*Should be the last frame*/
    lv_test_fast_forward(750);
    TEST_ASSERT_EQUAL_SCREENSHOT("widgets/lottie_3_small.png");
}


void test_lottie_non_uniform_shape(void)
{
    lv_obj_t * lottie = lv_lottie_create(lv_screen_active());
    lv_lottie_set_buffer(lottie, buf, sizeof(buf), 50, 200);
    lv_lottie_set_src_data(lottie, test_lottie_approve, test_lottie_approve_size);
    lv_obj_center(lottie);

    lv_test_fast_forward(950);
    TEST_ASSERT_EQUAL_SCREENSHOT("widgets/lottie_4.png");
}

void test_lottie_memory_leak(void)
{
    size_t mem_before = lv_test_get_free_mem();

    uint32_t i;
    for(i = 0; i < 32; i++) {
        lv_obj_t * lottie = lv_lottie_create(lv_screen_active());
        lv_lottie_set_buffer(lottie, buf, sizeof(buf), 100, 100);
        lv_lottie_set_src_data(lottie, test_lottie_approve, test_lottie_approve_size);
        lv_obj_center(lottie);
        lv_test_fast_forward(753 * i); /*Render a random frame*/
        lv_timer_handler();
        lv_obj_delete(lottie);
    }
    TEST_ASSERT_MEM_LEAK_LESS_THAN(mem_before, 32);
}

void test_lottie_no_jump_when_visible_again(void)
{
    lv_obj_t * lottie = lv_lottie_create(lv_screen_active());
    lv_lottie_set_buffer(lottie, buf, sizeof(buf), 100, 100);
    lv_lottie_set_src_data(lottie, test_lottie_approve, test_lottie_approve_size);
    lv_obj_center(lottie);

    /*Wait a little*/
    lv_test_fast_forward(200);
    TEST_ASSERT_EQUAL_SCREENSHOT("widgets/lottie_2.png");

    lv_obj_set_hidden(lottie, true);
    lv_test_fast_forward(300);
    TEST_ASSERT_EQUAL_SCREENSHOT("widgets/lottie_1.png"); /*Empty screen*/

    /*Should be on the same frame*/
    lv_obj_set_hidden(lottie, false);
    TEST_ASSERT_EQUAL_SCREENSHOT("widgets/lottie_2.png");

    lv_test_fast_forward(750);
    TEST_ASSERT_EQUAL_SCREENSHOT("widgets/lottie_3.png");

}

void test_lottie_create_draw_buf(void)
{
    lv_obj_t * lottie = lv_lottie_create(lv_screen_active());
    lv_draw_buf_t * draw_buf = lv_lottie_create_draw_buf(lottie, 64, 48);

    TEST_ASSERT_NOT_NULL(draw_buf);
    TEST_ASSERT_EQUAL_PTR(draw_buf, lv_canvas_get_draw_buf(lottie));
    TEST_ASSERT_EQUAL_UINT32(64, lv_draw_buf_get_header(draw_buf)->w);
    TEST_ASSERT_EQUAL_UINT32(48, lv_draw_buf_get_header(draw_buf)->h);
    TEST_ASSERT_EQUAL_UINT32(LV_COLOR_FORMAT_ARGB8888_PREMULTIPLIED, lv_draw_buf_get_header(draw_buf)->cf);
    TEST_ASSERT_TRUE(lv_draw_buf_has_flag(draw_buf, LV_IMAGE_FLAGS_PREMULTIPLIED));
}

void test_lottie_create_draw_buf_again_frees_the_previous_one(void)
{
    size_t allocs_before = lv_test_get_allocation_count();

    lv_obj_t * lottie = lv_lottie_create(lv_screen_active());
    TEST_ASSERT_NOT_NULL(lv_lottie_create_draw_buf(lottie, 64, 48));
    lv_draw_buf_t * draw_buf = lv_lottie_create_draw_buf(lottie, 32, 40);

    TEST_ASSERT_NOT_NULL(draw_buf);
    TEST_ASSERT_EQUAL_PTR(draw_buf, lv_canvas_get_draw_buf(lottie));
    TEST_ASSERT_EQUAL_UINT32(32, lv_draw_buf_get_header(draw_buf)->w);
    TEST_ASSERT_EQUAL_UINT32(40, lv_draw_buf_get_header(draw_buf)->h);

    lv_obj_delete(lottie);
    TEST_ASSERT_NO_MEM_LEAK(allocs_before);
}

void test_lottie_set_draw_buf_frees_the_created_one_but_not_the_users(void)
{
    size_t allocs_before = lv_test_get_allocation_count();

    lv_obj_t * lottie = lv_lottie_create(lv_screen_active());
    TEST_ASSERT_NOT_NULL(lv_lottie_create_draw_buf(lottie, 64, 48));
    g_draw_buf = lv_draw_buf_create_image(display_ifc(), 32, 40,
                                          LV_COLOR_FORMAT_ARGB8888_PREMULTIPLIED);
    TEST_ASSERT_NOT_NULL(g_draw_buf);
    lv_lottie_set_draw_buf(lottie, g_draw_buf);
    TEST_ASSERT_EQUAL_PTR(g_draw_buf, lv_canvas_get_draw_buf(lottie));

    /*The widget doesn't free a buffer it was given*/
    lv_obj_delete(lottie);
    TEST_ASSERT_EQUAL_UINT32(32, lv_draw_buf_get_header(g_draw_buf)->w);

    lv_draw_buf_destroy(g_draw_buf);
    g_draw_buf = NULL;
    TEST_ASSERT_NO_MEM_LEAK(allocs_before);
}

void test_lottie_set_buffer_frees_the_created_one(void)
{
    size_t allocs_before = lv_test_get_allocation_count();

    lv_obj_t * lottie = lv_lottie_create(lv_screen_active());
    TEST_ASSERT_NOT_NULL(lv_lottie_create_draw_buf(lottie, 64, 48));
    lv_lottie_set_buffer(lottie, buf, sizeof(buf), 100, 100);
    TEST_ASSERT_EQUAL_UINT32(100, lv_draw_buf_get_header(lv_canvas_get_draw_buf(lottie))->w);

    lv_obj_delete(lottie);
    TEST_ASSERT_NO_MEM_LEAK(allocs_before);
}

/*Where the widget's buffer starts: its first pixel, as a mapping sees it*/
static void * first_px(lv_obj_t * lottie)
{
    lv_draw_buf_mapping_t mapping;
    TEST_ASSERT_EQUAL(LV_RESULT_OK, lv_draw_buf_map(lv_canvas_get_draw_buf(lottie), NULL, LV_DRAW_BUF_ACCESS_READ,
                                                    &mapping));
    void * px = mapping.data;
    lv_draw_buf_unmap(&mapping);
    return px;
}

/*The first address at or after `p` that the default display's interface imports from*/
static uint8_t * aligned_start(void * p)
{
    lv_uintptr_t align = lv_draw_buf_get_align(display_ifc());
    return (uint8_t *)LV_ROUND_UP((lv_uintptr_t)p, align);
}

void test_lottie_set_buffer_renders_into_an_unaligned_buffer(void)
{
    if(lv_draw_buf_get_align(display_ifc()) <= 1) {
        TEST_IGNORE_MESSAGE("every address is aligned");
    }

    /*One byte past an aligned address: the animation is rendered from the next aligned address*/
    uint8_t * unaligned = aligned_start(buf) + 1;
    uint32_t size = sizeof(buf) - (uint32_t)(unaligned - (uint8_t *)buf);

    lv_obj_t * lottie = lv_lottie_create(lv_screen_active());
    TEST_ASSERT_EQUAL(LV_RESULT_OK, lv_lottie_set_buffer(lottie, unaligned, size, 100, 100));
    TEST_ASSERT_EQUAL_PTR(aligned_start(unaligned), first_px(lottie));
    lv_lottie_set_src_data(lottie, test_lottie_approve, test_lottie_approve_size);
    lv_obj_center(lottie);

    TEST_ASSERT_EQUAL_SCREENSHOT("widgets/lottie_1.png");
}

void test_lottie_set_buffer_refuses_a_buffer_too_small(void)
{
    const lv_draw_buf_interface_t * ifc = display_ifc();
    uint8_t * start = aligned_start(buf);
    uint32_t size = lv_draw_buf_get_stride(ifc, 100, LV_COLOR_FORMAT_ARGB8888_PREMULTIPLIED) * 100;
    size_t allocs_before = lv_test_get_allocation_count();

    lv_obj_t * lottie = lv_lottie_create(lv_screen_active());
    lv_draw_buf_t * previous = lv_lottie_create_draw_buf(lottie, 64, 48);
    TEST_ASSERT_NOT_NULL(previous);

    /*One byte short: the widget keeps its previous buffer*/
    TEST_ASSERT_EQUAL(LV_RESULT_INVALID, lv_lottie_set_buffer(lottie, start, size - 1, 100, 100));
    TEST_ASSERT_EQUAL_PTR(previous, lv_canvas_get_draw_buf(lottie));
    TEST_ASSERT_EQUAL_UINT32(64, lv_draw_buf_get_header(lv_canvas_get_draw_buf(lottie))->w);

    /*Exactly the size it needs is enough*/
    TEST_ASSERT_EQUAL(LV_RESULT_OK, lv_lottie_set_buffer(lottie, start, size, 100, 100));
    TEST_ASSERT_EQUAL_PTR(start, first_px(lottie));

    lv_obj_delete(lottie);
    TEST_ASSERT_NO_MEM_LEAK(allocs_before);
}

#endif
