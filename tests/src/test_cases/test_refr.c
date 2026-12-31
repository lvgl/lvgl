#if LV_BUILD_TEST
#include "../lvgl.h"
#include "../../lvgl_private.h"

#include "unity/unity.h"

#define FLUSHED_AREA_MAX 8

typedef struct {
    uint32_t cnt;
    lv_area_t areas[FLUSHED_AREA_MAX];
} flushed_areas_t;

void setUp(void)
{
    /* Refresh what the previous test left pending so only our areas get flushed */
    lv_refr_now(NULL);
}

void tearDown(void)
{
    lv_obj_clean(lv_screen_active());
}

static void flush_start_cb(lv_event_t * e)
{
    flushed_areas_t * flushed = lv_event_get_user_data(e);
    const lv_area_t * area = lv_event_get_param(e);

    if(flushed->cnt < FLUSHED_AREA_MAX) {
        flushed->areas[flushed->cnt] = *area;
    }
    flushed->cnt++;
}

/* In direct mode every area left after joining is flushed exactly once */
static void refr_areas(const lv_area_t * areas, uint32_t cnt, flushed_areas_t * flushed)
{
    lv_display_t * disp = lv_display_get_default();

    /* In full render mode every invalidation becomes the whole screen, so the
     * areas are never joined (e.g. the NanoVG EGL pbuffer display) */
    if(lv_display_get_render_mode(disp) != LV_DISPLAY_RENDER_MODE_DIRECT) {
        TEST_IGNORE_MESSAGE("Area joining is only observable in direct render mode");
    }

    lv_memzero(flushed, sizeof(*flushed));

    /* Invalidate on the display directly: lv_obj_invalidate_area() may enlarge
     * the area (e.g. by 5 px with LV_DRAW_TRANSFORM_USE_MATRIX) */
    for(uint32_t i = 0; i < cnt; i++) {
        lv_area_t area = areas[i];
        lv_inv_area(disp, &area);
    }

    lv_display_add_event_cb(disp, flush_start_cb, LV_EVENT_FLUSH_START, flushed);
    lv_refr_now(disp);
    lv_display_remove_event_cb_with_user_data(disp, flush_start_cb, flushed);

    TEST_ASSERT_LESS_OR_EQUAL_UINT32(FLUSHED_AREA_MAX, flushed->cnt);
}

static void assert_area_equal(const lv_area_t * expected, const lv_area_t * actual)
{
    TEST_ASSERT_EQUAL_INT32(expected->x1, actual->x1);
    TEST_ASSERT_EQUAL_INT32(expected->y1, actual->y1);
    TEST_ASSERT_EQUAL_INT32(expected->x2, actual->x2);
    TEST_ASSERT_EQUAL_INT32(expected->y2, actual->y2);
}

/* The first area touches neither of the others, only their joined box, which
 * is formed after the first area was already compared. */
void test_refr_join_area_rejoins_area_that_grew(void)
{
    const lv_area_t areas[] = {
        {0, 0, 5, 5},
        {10, 0, 99, 89},
        {0, 10, 89, 99},
    };
    const lv_area_t expected = {0, 0, 99, 99};
    flushed_areas_t flushed;

    refr_areas(areas, sizeof(areas) / sizeof(areas[0]), &flushed);

    TEST_ASSERT_EQUAL_UINT32(1, flushed.cnt);
    assert_area_equal(&expected, &flushed.areas[0]);
}

/* Each join here enables the next one only on a later pass, so two passes
 * are not enough. */
void test_refr_join_area_repeats_until_stable(void)
{
    const lv_area_t areas[] = {
        {110, 20, 119, 69},
        {20, 20, 69, 69},
        {20, 50, 119, 119},
        {40, 40, 119, 119},
    };
    const lv_area_t expected = {20, 20, 119, 119};
    flushed_areas_t flushed;

    refr_areas(areas, sizeof(areas) / sizeof(areas[0]), &flushed);

    TEST_ASSERT_EQUAL_UINT32(1, flushed.cnt);
    assert_area_equal(&expected, &flushed.areas[0]);
}

void test_refr_join_area_keeps_disjoint_areas(void)
{
    const lv_area_t areas[] = {
        {0, 0, 49, 49},
        {60, 0, 109, 49},
        {0, 60, 49, 109},
    };
    const uint32_t cnt = sizeof(areas) / sizeof(areas[0]);
    flushed_areas_t flushed;

    refr_areas(areas, cnt, &flushed);

    TEST_ASSERT_EQUAL_UINT32(cnt, flushed.cnt);
    for(uint32_t i = 0; i < cnt; i++) {
        assert_area_equal(&areas[i], &flushed.areas[i]);
    }
}

/* The bounding box of a cross is larger than its two bars together */
void test_refr_join_area_keeps_overlap_not_worth_joining(void)
{
    const lv_area_t areas[] = {
        {0, 40, 99, 59},
        {40, 0, 59, 99},
    };
    const uint32_t cnt = sizeof(areas) / sizeof(areas[0]);
    flushed_areas_t flushed;

    refr_areas(areas, cnt, &flushed);

    TEST_ASSERT_EQUAL_UINT32(cnt, flushed.cnt);
    for(uint32_t i = 0; i < cnt; i++) {
        assert_area_equal(&areas[i], &flushed.areas[i]);
    }
}

#endif
