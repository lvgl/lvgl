/**
 * Drawing the screens and the layers
 */
#if LV_BUILD_TEST

#include "refr/lv_test_refr.h"

#define NEST_DEPTH  24

/*Measured with the sanitizers of the test build, which make the frames larger*/
#define REFR_NEST_MAX_STACK_PER_LEVEL   768

typedef struct {
    uint32_t main_cnt[NEST_DEPTH];
    uint32_t post_cnt[NEST_DEPTH];
    int32_t main_order[NEST_DEPTH];
    int32_t post_order[NEST_DEPTH];
    uintptr_t main_sp[NEST_DEPTH];
    int32_t main_seq;
    int32_t post_seq;
} nest_log_t;

static nest_log_t nest_log;
static lv_obj_t * nest_objs[NEST_DEPTH];

void setUp(void)
{
    refr_ctx_reset();
}

void tearDown(void)
{
    refr_disp_delete();
}

void test_refr_bottom_layer_is_drawn_when_nothing_covers(void)
{
    refr_disp_create(64, 64, LV_COLOR_FORMAT_XRGB8888, LV_DISPLAY_RENDER_MODE_DIRECT, 1, 64);

    lv_obj_t * scr = refr_screen();
    lv_obj_remove_style_all(scr);
    lv_obj_set_style_bg_opa(scr, LV_OPA_TRANSP, 0);

    lv_obj_t * bottom = lv_display_get_layer_bottom(refr_ctx.disp);
    lv_obj_set_style_bg_opa(bottom, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(bottom, lv_color_hex(REFR_COLOR_BLUE), 0);

    lv_obj_invalidate(scr);
    refr_frame();
    ASSERT_PX_EQ(REFR_COLOR_BLUE, refr_screen_px(30, 30));

    /*An opaque screen covers the bottom layer, so it is not drawn at all*/
    lv_obj_set_style_bg_opa(scr, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(scr, lv_color_hex(REFR_COLOR_RED), 0);
    lv_obj_invalidate(scr);
    refr_frame();
    ASSERT_PX_EQ(REFR_COLOR_RED, refr_screen_px(30, 30));
}

void test_refr_top_and_sys_layers_are_always_drawn(void)
{
    refr_disp_create(64, 64, LV_COLOR_FORMAT_XRGB8888, LV_DISPLAY_RENDER_MODE_DIRECT, 1, 64);
    refr_screen_set_color(REFR_COLOR_BLACK);
    /*The screen covers everything below, but the top and sys layers are above it*/
    refr_rect_create(refr_screen(), 0, 0, 64, 64, REFR_COLOR_RED);
    refr_rect_create(lv_display_get_layer_top(refr_ctx.disp), 0, 0, 20, 20, REFR_COLOR_GREEN);
    refr_rect_create(lv_display_get_layer_sys(refr_ctx.disp), 30, 0, 20, 20, REFR_COLOR_BLUE);

    lv_obj_invalidate(refr_screen());
    refr_frame();

    ASSERT_PX_EQ(REFR_COLOR_GREEN, refr_screen_px(10, 10));
    ASSERT_PX_EQ(REFR_COLOR_BLUE, refr_screen_px(40, 10));
    ASSERT_PX_EQ(REFR_COLOR_RED, refr_screen_px(10, 40));
}

void test_refr_previous_screen_drawn_below_the_active_one(void)
{
    refr_disp_create(64, 64, LV_COLOR_FORMAT_XRGB8888, LV_DISPLAY_RENDER_MODE_DIRECT, 1, 64);
    lv_display_t * disp_def = lv_display_get_default();
    lv_display_set_default(refr_ctx.disp);
    lv_obj_t * prev = lv_obj_create(NULL);
    lv_display_set_default(disp_def);

    lv_obj_remove_style_all(prev);
    lv_obj_set_style_bg_opa(prev, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(prev, lv_color_hex(REFR_COLOR_GREEN), 0);

    refr_screen_set_color(REFR_COLOR_RED);

    /*Both screens cover the display. The active one is drawn last, so it wins.*/
    refr_ctx.disp->prev_scr = prev;
    refr_ctx.disp->draw_prev_over_act = 0;
    lv_obj_invalidate(refr_screen());
    refr_frame();
    ASSERT_PX_EQ(REFR_COLOR_RED, refr_screen_px(30, 30));

    /*With draw_prev_over_act the previous screen is drawn on top*/
    refr_ctx.disp->draw_prev_over_act = 1;
    lv_obj_invalidate(refr_screen());
    refr_frame();
    ASSERT_PX_EQ(REFR_COLOR_GREEN, refr_screen_px(30, 30));

    refr_ctx.disp->prev_scr = NULL;
    refr_ctx.disp->draw_prev_over_act = 0;
    lv_obj_delete(prev);
}

void test_refr_screen_load_animation(void)
{
    refr_disp_create(64, 64, LV_COLOR_FORMAT_XRGB8888, LV_DISPLAY_RENDER_MODE_DIRECT, 1, 64);
    lv_display_t * disp_def = lv_display_get_default();
    lv_display_set_default(refr_ctx.disp);

    refr_screen_set_color(REFR_COLOR_RED);
    lv_obj_t * next = lv_obj_create(NULL);
    lv_obj_remove_style_all(next);
    lv_obj_set_style_bg_opa(next, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(next, lv_color_hex(REFR_COLOR_GREEN), 0);

    lv_screen_load_anim(next, LV_SCREEN_LOAD_ANIM_MOVE_LEFT, 100, 0, false);

    /*Half way through the animation both screens are on the display*/
    lv_tick_inc(50);
    lv_timer_handler();
    refr_frame();
    TEST_ASSERT_NOT_NULL(lv_display_get_screen_prev(refr_ctx.disp));

    bool red_seen = false;
    bool green_seen = false;
    int32_t x;
    for(x = 0; x < 64; x++) {
        uint32_t px = refr_screen_px(x, 30);
        if(px == REFR_COLOR_RED) red_seen = true;
        if(px == REFR_COLOR_GREEN) green_seen = true;
    }
    ASSERT_PX_TRUE(red_seen);
    ASSERT_PX_TRUE(green_seen);

    /*At the end only the new screen is left*/
    lv_tick_inc(100);
    lv_timer_handler();
    refr_frame();
    TEST_ASSERT_NULL(lv_display_get_screen_prev(refr_ctx.disp));
    ASSERT_PX_EQ(REFR_COLOR_GREEN, refr_screen_px(30, 30));

    lv_display_set_default(disp_def);
}

void test_refr_hidden_object_is_not_drawn(void)
{
    refr_disp_create(64, 64, LV_COLOR_FORMAT_XRGB8888, LV_DISPLAY_RENDER_MODE_DIRECT, 1, 64);
    refr_screen_set_color(REFR_COLOR_BLACK);
    lv_obj_t * obj = refr_rect_create(refr_screen(), 10, 10, 20, 20, REFR_COLOR_RED);

    uint32_t draw_cnt = 0;
    lv_obj_add_event_cb(obj, refr_draw_main_counter_cb, LV_EVENT_DRAW_MAIN, &draw_cnt);
    lv_obj_set_hidden(obj, true);

    lv_obj_invalidate(refr_screen());
    refr_frame();

    TEST_ASSERT_EQUAL_UINT32(0, draw_cnt);
    ASSERT_PX_EQ(REFR_COLOR_BLACK, refr_screen_px(15, 15));
}

void test_refr_fully_transparent_layer_is_not_drawn(void)
{
    refr_disp_create(64, 64, LV_COLOR_FORMAT_XRGB8888, LV_DISPLAY_RENDER_MODE_DIRECT, 1, 64);
    refr_screen_set_color(REFR_COLOR_BLACK);
    lv_obj_t * obj = refr_rect_create(refr_screen(), 10, 10, 20, 20, REFR_COLOR_RED);

    uint32_t draw_cnt = 0;
    lv_obj_add_event_cb(obj, refr_draw_main_counter_cb, LV_EVENT_DRAW_MAIN, &draw_cnt);
    lv_obj_set_style_opa_layered(obj, LV_OPA_TRANSP, 0);

    lv_obj_invalidate(refr_screen());
    refr_frame();

    TEST_ASSERT_EQUAL_UINT32(0, draw_cnt);
    ASSERT_PX_EQ(REFR_COLOR_BLACK, refr_screen_px(15, 15));
}

void test_refr_layered_opacity_is_blended(void)
{
    refr_disp_create(64, 64, LV_COLOR_FORMAT_XRGB8888, LV_DISPLAY_RENDER_MODE_DIRECT, 1, 64);
    refr_screen_set_color(REFR_COLOR_BLACK);
    lv_obj_t * obj = refr_rect_create(refr_screen(), 10, 10, 20, 20, REFR_COLOR_WHITE);
    lv_obj_set_style_opa_layered(obj, 128, 0);

    lv_obj_invalidate(refr_screen());
    refr_frame();

    uint32_t px = refr_screen_px(15, 15);
    uint32_t r = (px >> 16) & 0xFF;
    /*White over black with 50% opacity*/
    ASSERT_PX_WITHIN(4, 128, r);
}

void test_refr_simple_layer_is_split_into_chunks(void)
{
    /*A simple layer is rendered in chunks that fit into LV_DRAW_LAYER_SIMPLE_BUF_SIZE*/
    const int32_t w = 200;
    const int32_t h = 100;
    refr_disp_create(w + 20, h + 20, LV_COLOR_FORMAT_RGB565, LV_DISPLAY_RENDER_MODE_DIRECT, 1, h + 20);
    refr_screen_set_color(REFR_COLOR_BLACK);

    lv_obj_t * obj = refr_rect_create(refr_screen(), 0, 0, w, h, REFR_COLOR_WHITE);
    lv_obj_set_style_opa_layered(obj, 128, 0);
    uint32_t draw_cnt = 0;
    lv_obj_add_event_cb(obj, refr_draw_main_counter_cb, LV_EVENT_DRAW_MAIN, &draw_cnt);

    lv_obj_invalidate(refr_screen());
    refr_frame();

    /*The object is opaque, so the chunks are rendered without an alpha channel*/
    uint32_t px_size = lv_color_format_get_size(LV_COLOR_FORMAT_RGB565);
    uint32_t max_rgb_rows = LV_DRAW_LAYER_SIMPLE_BUF_SIZE / (uint32_t)w / px_size;
    uint32_t expected_rgb = ((uint32_t)h + max_rgb_rows - 1) / max_rgb_rows;
    TEST_ASSERT_EQUAL_UINT32(expected_rgb, draw_cnt);

    /*Every chunk is blended the same way*/
    uint32_t reference = refr_screen_px(w / 2, 0);
    ASSERT_PX_WITHIN(12, 128, (reference >> 16) & 0xFF);
    int32_t y;
    for(y = 0; y < h; y += 7) {
        ASSERT_PX_EQ(reference, refr_screen_px(w / 2, y));
    }

    /*With a rounded corner the layer needs an alpha channel, so the chunks are smaller*/
    draw_cnt = 0;
    lv_obj_set_style_radius(obj, 20, 0);
    lv_obj_invalidate(refr_screen());
    refr_frame();

    uint32_t max_argb_rows = LV_DRAW_LAYER_SIMPLE_BUF_SIZE / (uint32_t)w / sizeof(lv_color32_t);
    uint32_t expected_argb = ((uint32_t)h + max_argb_rows - 1) / max_argb_rows;
    TEST_ASSERT_EQUAL_UINT32(expected_argb, draw_cnt);
    TEST_ASSERT_TRUE(expected_argb >= expected_rgb);
}

void test_refr_bitmap_mask_forces_an_alpha_layer(void)
{
    /*An object with a bitmap mask always needs an alpha channel, even if it is
     *opaque. So its layer is split into the smaller, ARGB sized chunks.*/
    const int32_t w = 200;
    const int32_t h = 100;
    refr_disp_create(w + 20, h + 20, LV_COLOR_FORMAT_RGB565, LV_DISPLAY_RENDER_MODE_DIRECT, 1, h + 20);
    refr_screen_set_color(REFR_COLOR_BLACK);

    lv_obj_t * obj = refr_rect_create(refr_screen(), 0, 0, w, h, REFR_COLOR_WHITE);
    /*Keep the object on a layer of its own in every configuration*/
    lv_obj_set_style_opa_layered(obj, 128, 0);
    uint32_t draw_cnt = 0;
    lv_obj_add_event_cb(obj, refr_draw_main_counter_cb, LV_EVENT_DRAW_MAIN, &draw_cnt);

    lv_obj_invalidate(refr_screen());
    refr_frame();

    uint32_t px_size = lv_color_format_get_size(LV_COLOR_FORMAT_RGB565);
    uint32_t max_rgb_rows = LV_DRAW_LAYER_SIMPLE_BUF_SIZE / (uint32_t)w / px_size;
    TEST_ASSERT_EQUAL_UINT32(((uint32_t)h + max_rgb_rows - 1) / max_rgb_rows, draw_cnt);

    LV_IMAGE_DECLARE(test_image_cogwheel_a8);
    lv_obj_set_style_bitmap_mask_src(obj, &test_image_cogwheel_a8, 0);
    TEST_ASSERT_EQUAL(LV_LAYER_TYPE_SIMPLE, lv_obj_get_layer_type(obj));

    draw_cnt = 0;
    lv_obj_invalidate(refr_screen());
    refr_frame();

    uint32_t max_argb_rows = LV_DRAW_LAYER_SIMPLE_BUF_SIZE / (uint32_t)w / sizeof(lv_color32_t);
    TEST_ASSERT_EQUAL_UINT32(((uint32_t)h + max_argb_rows - 1) / max_argb_rows, draw_cnt);
}

void test_refr_children_of_a_transparent_parent_are_skipped(void)
{
    refr_disp_create(100, 100, LV_COLOR_FORMAT_XRGB8888, LV_DISPLAY_RENDER_MODE_DIRECT, 1, 100);
    refr_screen_set_color(REFR_COLOR_BLACK);
    lv_obj_t * parent = refr_rect_create(refr_screen(), 10, 10, 60, 60, REFR_COLOR_BLUE);
    lv_obj_t * child = refr_rect_create(parent, 0, 0, 20, 20, REFR_COLOR_RED);

    uint32_t child_draw_cnt = 0;
    lv_obj_add_event_cb(child, refr_draw_main_counter_cb, LV_EVENT_DRAW_MAIN, &child_draw_cnt);

    /*A completely transparent parent makes the whole subtree invisible*/
    lv_obj_set_style_opa(parent, LV_OPA_TRANSP, 0);
    lv_obj_invalidate(refr_screen());
    refr_frame();

    TEST_ASSERT_EQUAL_UINT32(0, child_draw_cnt);
    ASSERT_PX_EQ(REFR_COLOR_BLACK, refr_screen_px(15, 15));
}

void test_refr_without_active_screen(void)
{
    lv_display_t * disp = lv_display_get_default();
    lv_obj_t * scr = disp->act_scr;

    disp->act_scr = NULL;
    lv_refr_now(disp);
    disp->act_scr = scr;
    /* if no assertion fired we're good*/
    TEST_PASS();
}

static void nest_draw_main_cb(lv_event_t * e)
{
    int32_t depth = (int32_t)(lv_uintptr_t)lv_event_get_user_data(e);
    if(nest_log.main_cnt[depth] == 0) {
        nest_log.main_order[depth] = nest_log.main_seq++;
#if defined(__GNUC__) || defined(__clang__)
        nest_log.main_sp[depth] = (uintptr_t)__builtin_frame_address(0);
#endif
    }
    nest_log.main_cnt[depth]++;
}

static void nest_draw_post_cb(lv_event_t * e)
{
    int32_t depth = (int32_t)(lv_uintptr_t)lv_event_get_user_data(e);
    if(nest_log.post_cnt[depth] == 0) nest_log.post_order[depth] = nest_log.post_seq++;
    nest_log.post_cnt[depth]++;
}

/*Each widget is the only child of the one before it and 1 px smaller on every side*/
static void nest_tree_create(void)
{
    static const uint32_t colors[] = {REFR_COLOR_RED, REFR_COLOR_GREEN, REFR_COLOR_BLUE};
    lv_obj_t * parent = refr_screen();
    lv_memzero(&nest_log, sizeof(nest_log));
    int32_t i;
    for(i = 0; i < NEST_DEPTH; i++) {
        int32_t size = 64 - 2 * i;
        nest_objs[i] = refr_rect_create(parent, i == 0 ? 0 : 1, i == 0 ? 0 : 1, size, size, colors[i % 3]);
        lv_obj_add_event_cb(nest_objs[i], nest_draw_main_cb, LV_EVENT_DRAW_MAIN, (void *)(lv_uintptr_t)i);
        lv_obj_add_event_cb(nest_objs[i], nest_draw_post_cb, LV_EVENT_DRAW_POST, (void *)(lv_uintptr_t)i);
        parent = nest_objs[i];
    }
    lv_obj_update_layout(refr_screen());
}

void test_refr_nested_tree_is_drawn_parent_first_and_posted_child_first(void)
{
    refr_disp_create(64, 64, LV_COLOR_FORMAT_XRGB8888, LV_DISPLAY_RENDER_MODE_DIRECT, 1, 64);
    refr_screen_set_color(REFR_COLOR_BLACK);
    nest_tree_create();

    lv_obj_invalidate(refr_screen());
    refr_frame();

    int32_t i;
    for(i = 0; i < NEST_DEPTH; i++) {
        TEST_ASSERT_EQUAL_UINT32(1, nest_log.main_cnt[i]);
        TEST_ASSERT_EQUAL_UINT32(1, nest_log.post_cnt[i]);
        TEST_ASSERT_EQUAL_INT32(i, nest_log.main_order[i]);
        TEST_ASSERT_EQUAL_INT32(NEST_DEPTH - 1 - i, nest_log.post_order[i]);
    }

    /*The ring of every level and the innermost widget are visible*/
    static const uint32_t colors[] = {REFR_COLOR_RED, REFR_COLOR_GREEN, REFR_COLOR_BLUE};
    for(i = 0; i < NEST_DEPTH; i++) {
        ASSERT_PX_EQ(colors[i % 3], refr_screen_px(i, 32));
    }
    ASSERT_PX_EQ(colors[(NEST_DEPTH - 1) % 3], refr_screen_px(32, 32));
}

void test_refr_nested_tree_with_layers_and_clip_corner(void)
{
    refr_disp_create(64, 64, LV_COLOR_FORMAT_XRGB8888, LV_DISPLAY_RENDER_MODE_DIRECT, 1, 64);
    refr_screen_set_color(REFR_COLOR_BLACK);
    nest_tree_create();

    /*Mix in the levels that are drawn through a layer or a corner clip*/
    int32_t i;
    for(i = 0; i < NEST_DEPTH; i++) {
        switch(i % 4) {
            case 1:
                lv_obj_set_style_radius(nest_objs[i], 4, 0);
                lv_obj_set_style_clip_corner(nest_objs[i], true, 0);
                break;
            case 3:
                lv_obj_set_style_opa_layered(nest_objs[i], LV_OPA_90, 0);
                break;
            default:
                break;
        }
    }
    TEST_ASSERT_EQUAL(LV_LAYER_TYPE_SIMPLE, lv_obj_get_layer_type(nest_objs[3]));

    lv_obj_invalidate(refr_screen());
    refr_frame();

    /*A clip_corner level draws its children once per strip, so the counts can be above 1*/
    for(i = 0; i < NEST_DEPTH; i++) {
        TEST_ASSERT_GREATER_OR_EQUAL_UINT32(1, nest_log.main_cnt[i]);
        TEST_ASSERT_GREATER_OR_EQUAL_UINT32(1, nest_log.post_cnt[i]);
        TEST_ASSERT_EQUAL_INT32(i, nest_log.main_order[i]);
    }

    /*The innermost widget reaches the screen through all the layers*/
    uint32_t px = refr_screen_px(32, 32);
    ASSERT_PX_TRUE(px != REFR_COLOR_BLACK);
}

void test_refr_nested_tree_stack_use_per_level(void)
{
#if defined(__GNUC__) || defined(__clang__)
    refr_disp_create(64, 64, LV_COLOR_FORMAT_XRGB8888, LV_DISPLAY_RENDER_MODE_DIRECT, 1, 64);
    refr_screen_set_color(REFR_COLOR_BLACK);
    nest_tree_create();

    lv_obj_invalidate(refr_screen());
    refr_frame();

    /*The stack grows down, so a deeper level has a lower frame address*/
    intptr_t total = (intptr_t)(nest_log.main_sp[0] - nest_log.main_sp[NEST_DEPTH - 1]);
    int32_t per_level = (int32_t)(total / (NEST_DEPTH - 1));
    char msg[64];
    lv_snprintf(msg, sizeof(msg), "stack per nesting level: %" LV_PRId32 " bytes", per_level);
    TEST_MESSAGE(msg);
    TEST_ASSERT_GREATER_THAN_INT32(0, per_level);
    TEST_ASSERT_LESS_OR_EQUAL_INT32(REFR_NEST_MAX_STACK_PER_LEVEL, per_level);
#else
    TEST_IGNORE_MESSAGE("needs __builtin_frame_address()");
#endif
}

#endif /*LV_BUILD_TEST*/
