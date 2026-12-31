#if LV_BUILD_TEST
#include "../lvgl.h"
#include "../../lvgl_private.h"

#include "unity/unity.h"

/*A display without its own draw unit, so the main unit draws it*/
static lv_display_t * disp;

/*The interface of the buffers that `disp` draws*/
static inline const lv_draw_buf_interface_t * display_ifc(void)
{
    return lv_display_get_draw_buf_interface(disp);
}

#define UNITS_MAX 16

static lv_draw_unit_t * fake_unit;
static lv_draw_buf_t * g_buf;

static void fake_unit_create(void)
{
    fake_unit = lv_draw_create_unit(sizeof(lv_draw_unit_t));
    fake_unit->name = "FAKE";
}

static void fake_unit_delete(void)
{
    lv_draw_global_info_t * info = &LV_GLOBAL_DEFAULT()->draw_info;
    lv_draw_unit_t ** u = &info->unit_head;
    while(*u && *u != fake_unit) u = &(*u)->next;
    TEST_ASSERT_NOT_NULL(*u);
    *u = fake_unit->next;
    info->unit_cnt--;
    lv_free(fake_unit);
    fake_unit = NULL;
}

void setUp(void)
{
    lv_display_t * disp_default = lv_display_get_default();
    disp = lv_display_create(8, 8);
    lv_display_set_default(disp_default);
    fake_unit_create();
}

void tearDown(void)
{
    lv_draw_buf_destroy(g_buf);
    g_buf = NULL;
    fake_unit_delete();
    lv_display_delete(disp);
    disp = NULL;
}

/*An interface that allocates CPU images and records the allocations*/
static uint32_t g_alloc_count;

static lv_draw_buf_t * fake_alloc_image_cb(const lv_draw_buf_interface_t * ifc, uint32_t w, uint32_t h,
                                           lv_color_format_t cf)
{
    g_alloc_count++;
    lv_draw_buf_t * buf = lv_draw_buf_cpu_interface.alloc_image_cb(&lv_draw_buf_cpu_interface, w, h, cf);
    if(buf) buf->ifc = ifc;
    return buf;
}

static void fake_free_cb(const lv_draw_buf_interface_t * ifc, lv_draw_buf_t * buf)
{
    LV_UNUSED(ifc);
    lv_draw_buf_cpu_interface.free_cb(&lv_draw_buf_cpu_interface, buf);
}

static const lv_draw_buf_interface_t g_fake_ifc = {
    .alloc_image_cb = fake_alloc_image_cb,
    .free_cb = fake_free_cb,
};

void test_draw_unit_main_unit_without_an_interface_gives_displays_the_cpu_interface(void)
{
    TEST_ASSERT_NULL(fake_unit->buf_ifc);
    TEST_ASSERT_EQUAL_PTR(lv_draw_buf_get_cpu_interface(), display_ifc());
}

void test_draw_unit_main_units_interface_is_the_displays_interface(void)
{
    fake_unit->buf_ifc = &g_fake_ifc;
    TEST_ASSERT_EQUAL_PTR(&g_fake_ifc, display_ifc());
}

void test_draw_unit_other_units_interface_is_not_the_displays_interface(void)
{
    lv_draw_unit_t * other = fake_unit->next;
    TEST_ASSERT_NOT_NULL(other);
    const lv_draw_buf_interface_t * other_ifc = other->buf_ifc;

    other->buf_ifc = &g_fake_ifc;
    const lv_draw_buf_interface_t * ifc = display_ifc();
    other->buf_ifc = other_ifc;

    TEST_ASSERT_EQUAL_PTR(lv_draw_buf_get_cpu_interface(), ifc);
}

void test_draw_unit_display_buffers_come_from_the_main_units_interface(void)
{
    fake_unit->buf_ifc = &g_fake_ifc;
    g_alloc_count = 0;

    g_buf = lv_draw_buf_create_image(display_ifc(), 8, 4, LV_COLOR_FORMAT_ARGB8888);
    TEST_ASSERT_NOT_NULL(g_buf);
    TEST_ASSERT_EQUAL_UINT32(1, g_alloc_count);
    TEST_ASSERT_EQUAL_PTR(&g_fake_ifc, g_buf->ifc);
}

void test_draw_unit_get_next_starts_with_the_main_unit(void)
{
    TEST_ASSERT_EQUAL_PTR(fake_unit, lv_draw_unit_get_next(NULL));
}

void test_draw_unit_get_next_visits_every_unit_once(void)
{
    lv_draw_global_info_t * info = &LV_GLOBAL_DEFAULT()->draw_info;
    lv_draw_unit_t * seen[UNITS_MAX];
    uint32_t seen_cnt = 0;
    bool sw_seen = false;

    lv_draw_unit_t * u;
    for(u = lv_draw_unit_get_next(NULL); u; u = lv_draw_unit_get_next(u)) {
        TEST_ASSERT_LESS_THAN_UINT32(UNITS_MAX, seen_cnt);
        uint32_t i;
        for(i = 0; i < seen_cnt; i++) TEST_ASSERT_NOT_EQUAL(seen[i], u);
        seen[seen_cnt++] = u;
        if(u == lv_draw_sw_get_draw_unit()) sw_seen = true;
    }

    TEST_ASSERT_EQUAL_UINT32(info->unit_cnt, seen_cnt);
    TEST_ASSERT_EQUAL(LV_USE_DRAW_SW, sw_seen);
}

void test_draw_unit_get_next_ends_with_null(void)
{
    lv_draw_unit_t * last = NULL;
    lv_draw_unit_t * u;
    for(u = lv_draw_unit_get_next(NULL); u; u = lv_draw_unit_get_next(u)) last = u;

    TEST_ASSERT_NOT_NULL(last);
    TEST_ASSERT_NULL(lv_draw_unit_get_next(last));
}

void test_draw_unit_get_next_no_longer_returns_a_removed_unit(void)
{
    fake_unit_delete();

    lv_draw_unit_t * u;
    for(u = lv_draw_unit_get_next(NULL); u; u = lv_draw_unit_get_next(u)) {
        TEST_ASSERT_NOT_EQUAL_INT32(0, lv_strcmp("FAKE", lv_draw_unit_get_name(u)));
    }

    /* tearDown removes it again */
    fake_unit_create();
}

void test_draw_unit_get_name(void)
{
    TEST_ASSERT_EQUAL_STRING("FAKE", lv_draw_unit_get_name(fake_unit));

    lv_draw_unit_t * other = lv_draw_unit_get_next(fake_unit);
    TEST_ASSERT_NOT_NULL(lv_draw_unit_get_name(other));
    TEST_ASSERT_EQUAL_STRING(other->name, lv_draw_unit_get_name(other));
}

void test_draw_unit_sw_get_draw_unit(void)
{
    lv_draw_unit_t * sw = lv_draw_sw_get_draw_unit();
#if LV_USE_DRAW_SW
    /* Found in the list although it isn't the main unit */
    TEST_ASSERT_NOT_NULL(sw);
    TEST_ASSERT_NOT_EQUAL(fake_unit, sw);
    TEST_ASSERT_EQUAL_STRING_LEN("SW", lv_draw_unit_get_name(sw), 2);

    lv_draw_unit_t * u = lv_draw_unit_get_next(NULL);
    while(u && u != sw) u = lv_draw_unit_get_next(u);
    TEST_ASSERT_EQUAL_PTR(sw, u);
#else
    TEST_ASSERT_NULL(sw);
#endif
}

#endif
