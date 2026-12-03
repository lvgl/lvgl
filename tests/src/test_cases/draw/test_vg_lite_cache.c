#if LV_BUILD_TEST
#include "../lvgl.h"
#include "../../lvgl_private.h"

#include "unity/unity.h"

#if LV_USE_DRAW_VG_LITE

/* The VG-Lite unit invalidates the CPU cache of what the GPU wrote once the GPU has finished. The canvases' draw
 * buffers record the invalidations. There is one canvas more than the unit tracks between two finishes. */

#define CANVAS_CNT      (LV_VG_LITE_WRITTEN_BUF_MAX + 1)
#define CANVAS_SIZE     40
#define LOG_MAX         16

typedef struct {
    const lv_draw_buf_t * draw_buf;
    lv_area_t area;
} invalidate_t;

static invalidate_t invalidates[LOG_MAX];
static uint32_t invalidate_cnt;

static lv_draw_buf_handlers_t recording_handlers;
static lv_obj_t * canvases[CANVAS_CNT];
static lv_draw_buf_t * bufs[CANVAS_CNT];

static const lv_area_t full_area = {0, 0, CANVAS_SIZE - 1, CANVAS_SIZE - 1};

static void record_invalidate_cache(const lv_draw_buf_t * draw_buf, const lv_area_t * area)
{
    if(invalidate_cnt < LOG_MAX) {
        invalidates[invalidate_cnt].draw_buf = draw_buf;
        invalidates[invalidate_cnt].area = *area;
    }
    invalidate_cnt++;
}

#endif /*LV_USE_DRAW_VG_LITE*/

void setUp(void)
{
#if LV_USE_DRAW_VG_LITE
    uint32_t i;
    for(i = 0; i < CANVAS_CNT; i++) {
        bufs[i] = lv_draw_buf_create(CANVAS_SIZE, CANVAS_SIZE, LV_COLOR_FORMAT_ARGB8888, LV_STRIDE_AUTO);
        TEST_ASSERT_NOT_NULL(bufs[i]);
        if(i == 0) {
            recording_handlers = *bufs[0]->handlers;
            recording_handlers.invalidate_cache_cb = record_invalidate_cache;
        }
        bufs[i]->handlers = &recording_handlers;

        canvases[i] = lv_canvas_create(lv_screen_active());
        lv_canvas_set_draw_buf(canvases[i], bufs[i]);
    }

    lv_draw_wait_for_finish();
    invalidate_cnt = 0;
#endif
}

void tearDown(void)
{
    lv_obj_clean(lv_screen_active());
#if LV_USE_DRAW_VG_LITE
    uint32_t i;
    for(i = 0; i < CANVAS_CNT; i++) {
        lv_draw_buf_destroy(bufs[i]);
        bufs[i] = NULL;
        canvases[i] = NULL;
    }
#endif
}

#if LV_USE_DRAW_VG_LITE

static void fill(lv_layer_t * layer, const lv_area_t * clip)
{
    layer->_clip_area = *clip;
    lv_draw_fill_dsc_t dsc;
    lv_draw_fill_dsc_init(&dsc);
    dsc.color = lv_color_hex(0xff0000);
    lv_draw_fill(layer, &dsc, &full_area);
}

static void assert_invalidated(uint32_t idx, const lv_draw_buf_t * draw_buf, const lv_area_t * area)
{
    TEST_ASSERT_LESS_THAN_UINT32(invalidate_cnt, idx);
    TEST_ASSERT_EQUAL_PTR(draw_buf, invalidates[idx].draw_buf);
    TEST_ASSERT_EQUAL_INT32(area->x1, invalidates[idx].area.x1);
    TEST_ASSERT_EQUAL_INT32(area->y1, invalidates[idx].area.y1);
    TEST_ASSERT_EQUAL_INT32(area->x2, invalidates[idx].area.x2);
    TEST_ASSERT_EQUAL_INT32(area->y2, invalidates[idx].area.y2);
}

#endif /*LV_USE_DRAW_VG_LITE*/

void test_vg_lite_cache_invalidated_after_gpu_finished(void)
{
#if !LV_USE_DRAW_VG_LITE
    TEST_IGNORE_MESSAGE("VG-Lite only");
#else
    lv_layer_t layer;
    lv_canvas_init_layer(canvases[0], &layer);

    const lv_area_t clip1 = {0, 0, 9, 9};
    const lv_area_t clip2 = {20, 15, 29, 24};
    fill(&layer, &clip1);
    fill(&layer, &clip2);

    /* Not before the GPU has finished: the CPU could reload stale lines meanwhile */
    TEST_ASSERT_EQUAL_UINT32(0, invalidate_cnt);

    lv_canvas_finish_layer(canvases[0], &layer);

    /* Once, the bounding box of the draws */
    const lv_area_t expected = {0, 0, 29, 24};
    TEST_ASSERT_EQUAL_UINT32(1, invalidate_cnt);
    assert_invalidated(0, bufs[0], &expected);
#endif
}

void test_vg_lite_cache_more_targets_than_tracked(void)
{
#if !LV_USE_DRAW_VG_LITE
    TEST_IGNORE_MESSAGE("VG-Lite only");
#else
    lv_layer_t layers[CANVAS_CNT];
    const lv_area_t clip = {3, 4, 13, 14};

    uint32_t i;
    for(i = 0; i < CANVAS_CNT; i++) {
        lv_canvas_init_layer(canvases[i], &layers[i]);
        fill(&layers[i], &clip);
    }

    /* The GPU was finished to make room for the last target */
    TEST_ASSERT_EQUAL_UINT32(LV_VG_LITE_WRITTEN_BUF_MAX, invalidate_cnt);
    for(i = 0; i < LV_VG_LITE_WRITTEN_BUF_MAX; i++) {
        assert_invalidated(i, bufs[i], &clip);
    }

    lv_draw_wait_for_finish();
    TEST_ASSERT_EQUAL_UINT32(CANVAS_CNT, invalidate_cnt);
    assert_invalidated(CANVAS_CNT - 1, bufs[CANVAS_CNT - 1], &clip);

    for(i = 0; i < CANVAS_CNT; i++) {
        lv_canvas_finish_layer(canvases[i], &layers[i]);
    }
#endif
}

void test_vg_lite_cache_untracked_without_invalidate_cb(void)
{
#if !LV_USE_DRAW_VG_LITE
    TEST_IGNORE_MESSAGE("VG-Lite only");
#else
    recording_handlers.invalidate_cache_cb = NULL;

    lv_layer_t layer;
    lv_canvas_init_layer(canvases[0], &layer);
    fill(&layer, &full_area);

    lv_draw_vg_lite_unit_t * u = (lv_draw_vg_lite_unit_t *)lv_draw_unit_get_next(NULL);
    TEST_ASSERT_EQUAL_STRING("VG_LITE", lv_draw_unit_get_name(&u->base_unit));
    TEST_ASSERT_EQUAL_UINT8(0, u->written_cnt);

    lv_canvas_finish_layer(canvases[0], &layer);
#endif
}

#endif
