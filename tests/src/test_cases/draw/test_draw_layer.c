#if LV_BUILD_TEST
#include "../lvgl.h"
#include "../../lvgl_private.h"

#include "unity/unity.h"

/*The interface of the buffers that the default display draws*/
static inline const lv_draw_buf_interface_t * display_ifc(void)
{
    return lv_display_get_draw_buf_interface(lv_display_get_default());
}

static lv_layer_t * g_layer;
static lv_draw_buf_interface_t g_fail_layer_ifc;
static const lv_draw_buf_interface_t * g_original_main_ifc;
static bool g_main_ifc_replaced;
static uint32_t g_draw_cnt;
static uint32_t g_layer_memory_while_drawing;
static uint32_t g_tile_cnt;

static uint32_t layer_memory(void)
{
    return LV_GLOBAL_DEFAULT()->draw_info.used_memory_for_layers;
}

void setUp(void)
{
    /* Function run before every test */
    g_draw_cnt = 0;
    g_layer_memory_while_drawing = 0;
    g_tile_cnt = lv_display_get_tile_cnt(lv_display_get_default());
}

void tearDown(void)
{
    /* Function run after every test */
    if(g_main_ifc_replaced) {
        LV_GLOBAL_DEFAULT()->draw_info.unit_head->buf_ifc = g_original_main_ifc;
        g_main_ifc_replaced = false;
    }
    if(g_layer) {
        lv_draw_layer_delete(g_layer);
        g_layer = NULL;
    }
    lv_display_set_tile_cnt(lv_display_get_default(), g_tile_cnt);
    lv_obj_clean(lv_screen_active());
}

static void draw_main_cb(lv_event_t * e)
{
    LV_UNUSED(e);
    g_draw_cnt++;
    g_layer_memory_while_drawing = LV_MAX(g_layer_memory_while_drawing, layer_memory());
}


lv_obj_t * test_obj_create(const void * mask_src, int32_t scale, int32_t angle)
{
    lv_obj_t * obj = lv_obj_create(lv_screen_active());
    lv_obj_set_size(obj, 200, 200);
    lv_obj_set_style_bg_color(obj, lv_color_hex3(0xf88), 0);
    lv_obj_set_style_bitmap_mask_src(obj, mask_src, 0);
    lv_obj_set_style_transform_scale(obj, scale, 0);
    lv_obj_set_style_transform_rotation(obj, angle, 0);
    lv_obj_center(obj);

    lv_obj_t * label = lv_label_create(obj);
    lv_obj_set_width(label, lv_pct(100));
    lv_label_set_text(label,
                      "Lorem ipsum dolor sit amet, consectetur adipiscing elit. Quisque suscipit risus nec pharetra pulvinar. In hac habitasse platea dictumst. Proin placerat congue massa eu luctus. Suspendisse risus nulla, consectetur eget odio ut, mollis sollicitudin magna. Suspendisse volutpat consequat laoreet. Aenean sodales suscipit leo, vitae pulvinar lorem pulvinar eu. Nullam molestie hendrerit est sit amet imperdiet.");
    lv_obj_center(label);

    return obj;
}


void test_draw_layer_bitmap_mask_from_variable(void)
{
    lv_obj_set_flex_flow(lv_screen_active(), LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(lv_screen_active(), LV_FLEX_ALIGN_SPACE_EVENLY, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);

    LV_IMAGE_DECLARE(test_image_cogwheel_a8);
    test_obj_create(&test_image_cogwheel_a8, LV_SCALE_NONE, 0);
    test_obj_create(&test_image_cogwheel_a8, 300, 0);
    test_obj_create(&test_image_cogwheel_a8, LV_SCALE_NONE, 200);
    test_obj_create(&test_image_cogwheel_a8, 80, 600);

#ifndef NON_AMD64_BUILD
    TEST_ASSERT_EQUAL_SCREENSHOT("draw/draw_layer_bitmap_mask.png");
#endif
}

void test_draw_layer_bitmap_mask_from_image(void)
{
    lv_obj_set_flex_flow(lv_screen_active(), LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(lv_screen_active(), LV_FLEX_ALIGN_SPACE_EVENLY, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);

    const char * mask_src = "A:src/test_files/binimages/cogwheel.A8.bin";
    test_obj_create(mask_src, LV_SCALE_NONE, 0);
    test_obj_create(mask_src, 300, 0);
    test_obj_create(mask_src, LV_SCALE_NONE, 200);
    test_obj_create(mask_src, 80, 600);

#ifndef NON_AMD64_BUILD
    TEST_ASSERT_EQUAL_SCREENSHOT("draw/draw_layer_bitmap_mask.png");
#endif
}


void test_draw_layer_bitmap_mask_from_image_not_found(void)
{
    lv_obj_set_flex_flow(lv_screen_active(), LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(lv_screen_active(), LV_FLEX_ALIGN_SPACE_EVENLY, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);

    const char * mask_src = "A:nonexistent/file";
    test_obj_create(mask_src, LV_SCALE_NONE, 0);
    test_obj_create(mask_src, 300, 0);
    test_obj_create(mask_src, LV_SCALE_NONE, 200);
    test_obj_create(mask_src, 80, 600);

#ifndef NON_AMD64_BUILD
    TEST_ASSERT_EQUAL_SCREENSHOT("draw/draw_layer_bitmap_mask_not_masked.png");
#endif
}

void test_draw_layer_dispatch(void)
{
    lv_obj_t * obj = lv_obj_create(lv_screen_active());
    lv_obj_set_style_opa_layered(obj, LV_OPA_50, 0);
    lv_obj_set_style_opa(obj, LV_OPA_0, 0);
    lv_obj_center(obj);

    /*Verify whether this scenario will result in a busy loop.*/
    TEST_ASSERT_EQUAL_SCREENSHOT("draw/draw_layer_dispatch.png");
}

/**
 * Test that rendering completes without deadlock when layer buffer
 * allocation fails due to memory exhaustion, and that the rest of the
 * screen is still drawn.
 *
 * Strategy: give the main draw unit an interface whose layer allocation always fails,
 * create a rotated widget to trigger layer allocation, then call
 * lv_refr_now(). The layer can't be created, so that widget is skipped.
 */
static lv_draw_buf_t * fail_alloc_layer_cb(const lv_draw_buf_interface_t * ifc, uint32_t w, uint32_t h,
                                           lv_color_format_t cf)
{
    LV_UNUSED(ifc);
    LV_UNUSED(w);
    LV_UNUSED(h);
    LV_UNUSED(cf);
    return NULL;
}

void test_draw_layer_alloc_failed_no_deadlock(void)
{
    /*Create a widget with transform_rotation to force LV_LAYER_TYPE_TRANSFORM path*/
    lv_obj_t * obj = lv_obj_create(lv_screen_active());
    lv_obj_set_size(obj, 200, 200);
    lv_obj_center(obj);
    lv_obj_set_style_transform_rotation(obj, 450, 0); /*45 degrees*/
    lv_obj_set_style_opa_layered(obj, LV_OPA_50, 0); /*Force layer even with matrix path*/

    /*A widget next to it that needs no layer*/
    lv_obj_t * sibling = lv_obj_create(lv_screen_active());
    lv_obj_set_size(sibling, 50, 50);
    lv_obj_add_event_cb(sibling, draw_main_cb, LV_EVENT_DRAW_MAIN, NULL);

    /*Give the main draw unit an interface whose layers always fail to allocate*/
    lv_draw_unit_t * main_unit = LV_GLOBAL_DEFAULT()->draw_info.unit_head;
    g_original_main_ifc = main_unit->buf_ifc;
    g_fail_layer_ifc = *display_ifc();
    g_fail_layer_ifc.alloc_layer_cb = fail_alloc_layer_cb;
    main_unit->buf_ifc = &g_fail_layer_ifc;
    g_main_ifc_replaced = true;

    /*This must return without deadlock: the layer isn't created and the widget is skipped*/
    lv_refr_now(NULL);

    /*The rest of the screen is still drawn, and no layer memory is left counted*/
    TEST_ASSERT_GREATER_THAN_UINT32(0, g_draw_cnt);
    TEST_ASSERT_EQUAL_UINT32(0, layer_memory());
}

void test_draw_layer_alloc_failed_clip_corner(void)
{
    /*With clip_corner the children are drawn on a layer for the top and the bottom strip*/
    lv_obj_t * parent = lv_obj_create(lv_screen_active());
    lv_obj_set_size(parent, 200, 200);
    lv_obj_center(parent);
    lv_obj_set_style_pad_all(parent, 0, 0);
    lv_obj_set_style_radius(parent, 30, 0);
    lv_obj_set_style_clip_corner(parent, true, 0);

    lv_obj_t * child = lv_obj_create(parent);
    lv_obj_remove_style_all(child);
    lv_obj_set_size(child, lv_pct(100), lv_pct(100));
    lv_obj_add_event_cb(child, draw_main_cb, LV_EVENT_DRAW_MAIN, NULL);

    lv_obj_invalidate(lv_screen_active());
    lv_refr_now(NULL);
    uint32_t draw_cnt_with_layers = g_draw_cnt;

    lv_draw_unit_t * main_unit = LV_GLOBAL_DEFAULT()->draw_info.unit_head;
    g_original_main_ifc = main_unit->buf_ifc;
    g_fail_layer_ifc = *lv_draw_buf_get_default_interface();
    g_fail_layer_ifc.alloc_layer_cb = fail_alloc_layer_cb;
    main_unit->buf_ifc = &g_fail_layer_ifc;
    g_main_ifc_replaced = true;

    g_draw_cnt = 0;
    lv_obj_invalidate(lv_screen_active());
    lv_refr_now(NULL);

    /*The strips without a layer are skipped, the middle strip needs no layer and is still drawn*/
    TEST_ASSERT_GREATER_THAN_UINT32(0, g_draw_cnt);
    TEST_ASSERT_LESS_THAN_UINT32(draw_cnt_with_layers, g_draw_cnt);
    TEST_ASSERT_EQUAL_UINT32(0, layer_memory());
}

void test_draw_layer_display_and_tiles_allocate_no_layer_memory(void)
{
    lv_display_set_tile_cnt(lv_display_get_default(), 4);

    lv_obj_t * obj = lv_obj_create(lv_screen_active());
    lv_obj_set_size(obj, 100, 100);
    lv_obj_center(obj);
    lv_obj_add_event_cb(obj, draw_main_cb, LV_EVENT_DRAW_MAIN, NULL);

    lv_obj_invalidate(lv_screen_active());
    lv_refr_now(NULL);

    /*The display's layer and its tiles draw into the display's buffer*/
    TEST_ASSERT_GREATER_THAN_UINT32(0, g_draw_cnt);
    TEST_ASSERT_EQUAL_UINT32(0, g_layer_memory_while_drawing);
    TEST_ASSERT_EQUAL_UINT32(0, layer_memory());
}

void test_draw_layer_create_allocates_the_buffer(void)
{
    lv_layer_t parent;
    lv_layer_init(&parent);
    parent.display = lv_display_get_default();

    lv_area_t area = {10, 20, 29, 34};
    g_layer = lv_draw_layer_create(&parent, LV_COLOR_FORMAT_ARGB8888, &area);
    TEST_ASSERT_NOT_NULL(g_layer);

    /*The buffer exists right away, covers the area, is cleared and is counted*/
    TEST_ASSERT_NOT_NULL(g_layer->draw_buf);
    TEST_ASSERT_TRUE(g_layer->buffer_owned);
    TEST_ASSERT_EQUAL_INT32(20, g_layer->draw_buf->header.w);
    TEST_ASSERT_EQUAL_INT32(15, g_layer->draw_buf->header.h);
    TEST_ASSERT_EQUAL_UINT32(15 * g_layer->draw_buf->header.stride, layer_memory());

    lv_draw_buf_mapping_t mapping;
    TEST_ASSERT_EQUAL(LV_RESULT_OK, lv_draw_buf_map(g_layer->draw_buf, NULL, LV_DRAW_BUF_ACCESS_READ, &mapping));
    uint32_t i;
    for(i = 0; i < 20 * 4; i++) TEST_ASSERT_EQUAL_UINT8(0, mapping.data[i]);
    lv_draw_buf_unmap(&mapping);

    /*Deleting it gives the memory back*/
    lv_draw_layer_delete(g_layer);
    g_layer = NULL;
    TEST_ASSERT_EQUAL_UINT32(0, layer_memory());
}

#endif
