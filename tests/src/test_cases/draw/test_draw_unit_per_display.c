#if LV_BUILD_TEST
#include "../lvgl.h"
#include "../../lvgl_private.h"

#include "unity/unity.h"

/* Two fake draw units count the fills they get. `unit_a` is created first, `unit_b` last, so `unit_b` is the main
 * unit. `disp_a` gets `unit_a`; `disp_main` has no unit set, so the main unit draws it. Both are created here, as
 * the default display may have its own unit.
 * Both refuse the fills of `REFUSED_COLOR` and fall back to the software unit.
 * Each unit has its own buffer interface, a copy of the CPU one, so a buffer's `ifc` tells which unit it's for. */

#define CANVAS_SIZE     20

#define DRAWN_COLOR     lv_color_hex(0xff0000)
#define REFUSED_COLOR   lv_color_hex(0x00ff00)

typedef struct {
    lv_draw_unit_t base;
    uint32_t fill_cnt;
    uint32_t layer_cnt;
    lv_layer_t * last_layer;
} fake_unit_t;

static fake_unit_t * unit_a;
static fake_unit_t * unit_b;
static fake_unit_t * unit_explicit;
static lv_draw_buf_interface_t ifc_a;
static lv_draw_buf_interface_t ifc_b;

static lv_display_t * disp_a;
static lv_display_t * disp_main;
static lv_display_t * disp_default;
static uint8_t disp_a_buf[CANVAS_SIZE * CANVAS_SIZE * 4];
static uint8_t disp_main_buf[CANVAS_SIZE * CANVAS_SIZE * 4];

static lv_obj_t * canvas_a;
static lv_obj_t * canvas_main;
static lv_draw_buf_t * canvas_a_buf;
static lv_draw_buf_t * canvas_main_buf;
static lv_display_t * disp_sw;
static lv_draw_buf_t * canvas_sw_buf;

static void fake_draw_fill(lv_draw_unit_t * draw_unit, lv_layer_t * layer, const lv_area_t * clip_area,
                           const lv_draw_fill_dsc_t * dsc, const lv_area_t * coords)
{
    LV_UNUSED(clip_area);
    LV_UNUSED(dsc);
    LV_UNUSED(coords);
    fake_unit_t * u = (fake_unit_t *)draw_unit;
    u->fill_cnt++;
    u->last_layer = layer;
}

static bool fake_can_draw_fill(lv_draw_unit_t * draw_unit, lv_layer_t * layer, const lv_draw_fill_dsc_t * dsc)
{
    LV_UNUSED(draw_unit);
    LV_UNUSED(layer);
    return !lv_color_eq(dsc->color, REFUSED_COLOR);
}

static void fake_draw_layer(lv_draw_unit_t * draw_unit, lv_layer_t * layer, const lv_area_t * clip_area,
                            const lv_draw_image_dsc_t * dsc, const lv_area_t * coords)
{
    LV_UNUSED(clip_area);
    LV_UNUSED(dsc);
    LV_UNUSED(coords);
    fake_unit_t * u = (fake_unit_t *)draw_unit;
    u->layer_cnt++;
    u->last_layer = layer;
}

static const lv_draw_unit_draw_cbs_t fake_draw_cbs = {
    .draw_fill_cb = fake_draw_fill,
    .can_draw_fill_cb = fake_can_draw_fill,
    .draw_layer_cb = fake_draw_layer,
};

static fake_unit_t * fake_unit_create(const char * name, lv_color_format_t layer_alpha_cf)
{
    fake_unit_t * u = lv_draw_create_unit(sizeof(fake_unit_t));
    u->base.name = name;
    u->base.draw_cbs = &fake_draw_cbs;
    u->base.fallback = lv_draw_sw_get_draw_unit();
    u->base.layer_alpha_cf = layer_alpha_cf;
    return u;
}

static void fake_unit_delete(fake_unit_t * fake)
{
    if(fake == NULL) return;
    lv_draw_global_info_t * info = &LV_GLOBAL_DEFAULT()->draw_info;
    lv_draw_unit_t ** u = &info->unit_head;
    while(*u && *u != &fake->base) u = &(*u)->next;
    TEST_ASSERT_NOT_NULL(*u);
    *u = fake->base.next;
    info->unit_cnt--;
    lv_free(fake);
}

static void flush_cb(lv_display_t * disp, const lv_area_t * area, uint8_t * px_map)
{
    LV_UNUSED(area);
    LV_UNUSED(px_map);
    lv_display_flush_ready(disp);
}

static lv_obj_t * canvas_create(lv_display_t * disp, lv_draw_buf_t ** buf)
{
    *buf = lv_draw_buf_create_image(lv_draw_buf_get_cpu_interface(), CANVAS_SIZE, CANVAS_SIZE,
                                    LV_COLOR_FORMAT_ARGB8888);
    lv_obj_t * canvas = lv_canvas_create(lv_display_get_screen_active(disp));
    lv_canvas_set_draw_buf(canvas, *buf);
    lv_canvas_fill_bg(canvas, lv_color_black(), LV_OPA_COVER);
    return canvas;
}

void setUp(void)
{
    disp_default = lv_display_get_default();

    ifc_a = *lv_draw_buf_get_cpu_interface();
    ifc_b = *lv_draw_buf_get_cpu_interface();
    unit_a = fake_unit_create("FAKE_A", LV_COLOR_FORMAT_ARGB8565);
    unit_a->base.buf_ifc = &ifc_a;
    unit_b = fake_unit_create("FAKE_B", LV_COLOR_FORMAT_ARGB8888);
    unit_b->base.buf_ifc = &ifc_b;

    disp_a = lv_display_create(CANVAS_SIZE, CANVAS_SIZE);
    lv_display_set_default(disp_default);
    TEST_ASSERT_EQUAL(LV_RESULT_OK, lv_display_set_draw_unit(disp_a, &unit_a->base));
    lv_display_set_buffers(disp_a, disp_a_buf, NULL, sizeof(disp_a_buf), LV_DISPLAY_RENDER_MODE_PARTIAL);
    lv_display_set_flush_cb(disp_a, flush_cb);

    disp_main = lv_display_create(CANVAS_SIZE, CANVAS_SIZE);
    lv_display_set_default(disp_default);
    lv_display_set_buffers(disp_main, disp_main_buf, NULL, sizeof(disp_main_buf), LV_DISPLAY_RENDER_MODE_PARTIAL);
    lv_display_set_flush_cb(disp_main, flush_cb);

    canvas_a = canvas_create(disp_a, &canvas_a_buf);
    canvas_main = canvas_create(disp_main, &canvas_main_buf);

    unit_a->fill_cnt = unit_a->layer_cnt = 0;
    unit_b->fill_cnt = unit_b->layer_cnt = 0;
}

void tearDown(void)
{
    lv_display_delete(disp_sw);
    disp_sw = NULL;
    lv_draw_buf_destroy(canvas_sw_buf);
    canvas_sw_buf = NULL;

    lv_display_delete(disp_a);
    disp_a = NULL;
    canvas_a = NULL;
    lv_display_delete(disp_main);
    disp_main = NULL;
    canvas_main = NULL;

    lv_draw_buf_destroy(canvas_a_buf);
    canvas_a_buf = NULL;
    lv_draw_buf_destroy(canvas_main_buf);
    canvas_main_buf = NULL;

    fake_unit_delete(unit_explicit);
    unit_explicit = NULL;
    fake_unit_delete(unit_b);
    unit_b = NULL;
    fake_unit_delete(unit_a);
    unit_a = NULL;
}

static void fill(lv_layer_t * layer, lv_color_t color)
{
    const lv_area_t area = {0, 0, CANVAS_SIZE - 1, CANVAS_SIZE - 1};
    lv_draw_fill_dsc_t dsc;
    lv_draw_fill_dsc_init(&dsc);
    dsc.color = color;
    lv_draw_fill(layer, &dsc, &area);
}

static void assert_center_px(lv_obj_t * canvas, lv_color_t expected)
{
    lv_color32_t px = lv_canvas_get_px(canvas, CANVAS_SIZE / 2, CANVAS_SIZE / 2);
    TEST_ASSERT_EQUAL_HEX8(expected.red, px.red);
    TEST_ASSERT_EQUAL_HEX8(expected.green, px.green);
    TEST_ASSERT_EQUAL_HEX8(expected.blue, px.blue);
}

void test_draw_unit_per_display_default_is_main_unit(void)
{
    TEST_ASSERT_EQUAL_PTR(&unit_b->base, lv_display_get_draw_unit(disp_main));

    lv_layer_t layer;
    lv_canvas_init_layer(canvas_main, &layer);
    fill(&layer, DRAWN_COLOR);
    lv_canvas_finish_layer(canvas_main, &layer);

    TEST_ASSERT_EQUAL_UINT32(1, unit_b->fill_cnt);
    TEST_ASSERT_EQUAL_UINT32(0, unit_a->fill_cnt);
}

void test_draw_unit_per_display_default_follows_new_main_unit(void)
{
    /* A unit created after the display becomes the main unit and draws for it (e.g. NanoVG from the driver) */
    fake_unit_t * unit_c = fake_unit_create("FAKE_C", LV_COLOR_FORMAT_ARGB8888);

    lv_layer_t layer;
    lv_canvas_init_layer(canvas_main, &layer);
    fill(&layer, DRAWN_COLOR);
    lv_canvas_finish_layer(canvas_main, &layer);

    TEST_ASSERT_EQUAL_UINT32(1, unit_c->fill_cnt);
    TEST_ASSERT_EQUAL_UINT32(0, unit_b->fill_cnt);

    fake_unit_delete(unit_c);
}

void test_draw_unit_per_display_explicit_only_is_not_main_unit(void)
{
    /* A unit created later with explicit_only (e.g. NanoVG) doesn't draw the displays that didn't select it */
    unit_explicit = fake_unit_create("FAKE_EXPLICIT", LV_COLOR_FORMAT_ARGB8888);
    unit_explicit->base.explicit_only = true;

    TEST_ASSERT_EQUAL_PTR(&unit_b->base, lv_display_get_draw_unit(disp_main));

    lv_layer_t layer;
    lv_canvas_init_layer(canvas_main, &layer);
    fill(&layer, DRAWN_COLOR);
    lv_canvas_finish_layer(canvas_main, &layer);

    TEST_ASSERT_EQUAL_UINT32(1, unit_b->fill_cnt);
    TEST_ASSERT_EQUAL_UINT32(0, unit_explicit->fill_cnt);

    /* It's still listed */
    TEST_ASSERT_EQUAL_PTR(&unit_explicit->base, lv_draw_unit_get_next(NULL));
}

void test_draw_unit_per_display_draws_with_display_unit(void)
{
    lv_layer_t layer;
    lv_canvas_init_layer(canvas_a, &layer);
    fill(&layer, DRAWN_COLOR);
    lv_canvas_finish_layer(canvas_a, &layer);

    TEST_ASSERT_EQUAL_UINT32(1, unit_a->fill_cnt);
    TEST_ASSERT_EQUAL_PTR(&layer, unit_a->last_layer);
    TEST_ASSERT_EQUAL_UINT32(0, unit_b->fill_cnt);
}

void test_draw_unit_per_display_software_unit(void)
{
#if !LV_USE_DRAW_SW
    TEST_IGNORE_MESSAGE("needs the software unit");
#endif
    /* The software unit can be a display's unit while a GPU is the main unit */
    disp_sw = lv_display_create(CANVAS_SIZE, CANVAS_SIZE);
    lv_display_set_default(disp_default);
    TEST_ASSERT_EQUAL(LV_RESULT_OK, lv_display_set_draw_unit(disp_sw, lv_draw_sw_get_draw_unit()));

    lv_obj_t * canvas = canvas_create(disp_sw, &canvas_sw_buf);
    lv_layer_t layer;
    lv_canvas_init_layer(canvas, &layer);
    fill(&layer, DRAWN_COLOR);
    lv_canvas_finish_layer(canvas, &layer);

    TEST_ASSERT_EQUAL_UINT32(0, unit_a->fill_cnt);
    TEST_ASSERT_EQUAL_UINT32(0, unit_b->fill_cnt);
    assert_center_px(canvas, DRAWN_COLOR);
}

void test_draw_unit_per_display_fallback_of_display_unit(void)
{
#if !LV_USE_DRAW_SW
    TEST_IGNORE_MESSAGE("needs the software unit");
#endif
    /* unit_a refuses the fill: its fallback draws it, the main unit isn't asked */
    lv_layer_t layer;
    lv_canvas_init_layer(canvas_a, &layer);
    fill(&layer, REFUSED_COLOR);
    lv_canvas_finish_layer(canvas_a, &layer);

    TEST_ASSERT_EQUAL_UINT32(0, unit_a->fill_cnt);
    TEST_ASSERT_EQUAL_UINT32(0, unit_b->fill_cnt);
    assert_center_px(canvas_a, REFUSED_COLOR);
}

void test_draw_unit_per_display_no_fallback_drops(void)
{
    /* Without a fallback the refused fill is dropped, not handed to the main unit */
    unit_a->base.fallback = NULL;

    lv_layer_t layer;
    lv_canvas_init_layer(canvas_a, &layer);
    fill(&layer, REFUSED_COLOR);
    lv_canvas_finish_layer(canvas_a, &layer);

    TEST_ASSERT_EQUAL_UINT32(0, unit_a->fill_cnt);
    TEST_ASSERT_EQUAL_UINT32(0, unit_b->fill_cnt);
    assert_center_px(canvas_a, lv_color_black());
}

void test_draw_unit_per_display_child_layer(void)
{
    lv_layer_t layer;
    lv_canvas_init_layer(canvas_a, &layer);

    const lv_area_t area = {2, 2, CANVAS_SIZE - 3, CANVAS_SIZE - 3};
    lv_layer_t * child = lv_draw_layer_create(&layer, lv_draw_layer_get_alpha_cf(&layer), &area);
    TEST_ASSERT_NOT_NULL(child);
    TEST_ASSERT_EQUAL_PTR(disp_a, child->display);
    TEST_ASSERT_EQUAL(LV_COLOR_FORMAT_ARGB8565, child->color_format);

    fill(child, DRAWN_COLOR);
    TEST_ASSERT_EQUAL_PTR(child, unit_a->last_layer);

    lv_draw_image_dsc_t dsc;
    lv_draw_image_dsc_init(&dsc);
    dsc.src = child;
    lv_draw_layer(&layer, &dsc, &area);
    lv_canvas_finish_layer(canvas_a, &layer);

    TEST_ASSERT_EQUAL_UINT32(1, unit_a->fill_cnt);
    TEST_ASSERT_EQUAL_UINT32(1, unit_a->layer_cnt);
    TEST_ASSERT_EQUAL_UINT32(0, unit_b->fill_cnt);
    TEST_ASSERT_EQUAL_UINT32(0, unit_b->layer_cnt);
}

void test_draw_unit_per_display_alpha_cf(void)
{
    lv_layer_t layer_a;
    lv_canvas_init_layer(canvas_a, &layer_a);
    lv_layer_t layer_main;
    lv_canvas_init_layer(canvas_main, &layer_main);

    TEST_ASSERT_EQUAL(LV_COLOR_FORMAT_ARGB8565, lv_draw_layer_get_alpha_cf(&layer_a));
    TEST_ASSERT_EQUAL(LV_COLOR_FORMAT_ARGB8888, lv_draw_layer_get_alpha_cf(&layer_main));

    lv_canvas_finish_layer(canvas_a, &layer_a);
    lv_canvas_finish_layer(canvas_main, &layer_main);
}

void test_draw_unit_per_display_refresh(void)
{
    lv_obj_t * obj = lv_obj_create(lv_display_get_screen_active(disp_a));
    lv_obj_set_style_bg_color(obj, DRAWN_COLOR, 0);
    lv_obj_set_style_bg_opa(obj, LV_OPA_COVER, 0);
    lv_obj_set_size(obj, CANVAS_SIZE, CANVAS_SIZE);

    lv_refr_now(disp_a);

    TEST_ASSERT_GREATER_THAN_UINT32(0, unit_a->fill_cnt);
    TEST_ASSERT_EQUAL_UINT32(0, unit_b->fill_cnt);
}

/* Buffers follow the display's unit */

static lv_layer_t * child_layer_create(lv_layer_t * parent)
{
    const lv_area_t area = {2, 2, CANVAS_SIZE - 3, CANVAS_SIZE - 3};
    lv_layer_t * child = lv_draw_layer_create(parent, LV_COLOR_FORMAT_ARGB8888, &area);
    TEST_ASSERT_NOT_NULL(child);
    return child;
}

static void child_layer_delete(lv_layer_t * parent, lv_layer_t * child)
{
    /* Drawing the child into its parent frees it */
    const lv_area_t area = child->buf_area;
    lv_draw_image_dsc_t dsc;
    lv_draw_image_dsc_init(&dsc);
    dsc.src = child;
    lv_draw_layer(parent, &dsc, &area);
}

void test_draw_unit_per_display_layer_buffer_from_display_unit(void)
{
    lv_layer_t layer_a;
    lv_canvas_init_layer(canvas_a, &layer_a);
    lv_layer_t * child_a = child_layer_create(&layer_a);
    const lv_draw_buf_interface_t * child_a_ifc = child_a->draw_buf->ifc;
    child_layer_delete(&layer_a, child_a);
    lv_canvas_finish_layer(canvas_a, &layer_a);

    lv_layer_t layer_main;
    lv_canvas_init_layer(canvas_main, &layer_main);
    lv_layer_t * child_main = child_layer_create(&layer_main);
    const lv_draw_buf_interface_t * child_main_ifc = child_main->draw_buf->ifc;
    child_layer_delete(&layer_main, child_main);
    lv_canvas_finish_layer(canvas_main, &layer_main);

    TEST_ASSERT_EQUAL_PTR(&ifc_a, child_a_ifc);
    TEST_ASSERT_EQUAL_PTR(&ifc_b, child_main_ifc);
}

void test_draw_unit_per_display_layer_buffer_cpu_without_interface(void)
{
    /* A display unit without an interface draws into CPU memory, even if the main unit has an interface */
    unit_a->base.buf_ifc = NULL;

    lv_layer_t layer;
    lv_canvas_init_layer(canvas_a, &layer);
    lv_layer_t * child = child_layer_create(&layer);
    const lv_draw_buf_interface_t * child_ifc = child->draw_buf->ifc;
    child_layer_delete(&layer, child);
    lv_canvas_finish_layer(canvas_a, &layer);

    TEST_ASSERT_EQUAL_PTR(lv_draw_buf_get_cpu_interface(), child_ifc);
}

void test_draw_unit_per_display_imported_display_buffers(void)
{
    /* setUp gave disp_a its memory with lv_display_set_buffers() */
    TEST_ASSERT_EQUAL_PTR(&ifc_a, disp_a->buf_1->ifc);
}

void test_draw_unit_per_display_created_display_buffers(void)
{
    lv_display_t * disp = lv_display_create(CANVAS_SIZE, CANVAS_SIZE);
    lv_display_set_default(disp_default);
    TEST_ASSERT_EQUAL(LV_RESULT_OK, lv_display_set_draw_unit(disp, &unit_a->base));

    TEST_ASSERT_EQUAL(LV_RESULT_OK, lv_display_create_draw_buffers(disp, 2, 0, LV_DISPLAY_RENDER_MODE_FULL));
    TEST_ASSERT_EQUAL_PTR(&ifc_a, disp->buf_1->ifc);
    TEST_ASSERT_EQUAL_PTR(&ifc_a, disp->buf_2->ifc);

    lv_display_delete(disp);
}

void test_draw_unit_per_display_created_display_buffers_default(void)
{
    lv_display_t * disp = lv_display_create(CANVAS_SIZE, CANVAS_SIZE);
    lv_display_set_default(disp_default);

    TEST_ASSERT_EQUAL(LV_RESULT_OK, lv_display_create_draw_buffers(disp, 1, 0, LV_DISPLAY_RENDER_MODE_FULL));
    TEST_ASSERT_EQUAL_PTR(&ifc_b, disp->buf_1->ifc);

    lv_display_delete(disp);
}

void test_draw_unit_per_display_canvas_buffer(void)
{
    lv_obj_t * canvas = lv_canvas_create(lv_display_get_screen_active(disp_a));
    lv_draw_buf_t * buf = lv_canvas_create_draw_buf(canvas, CANVAS_SIZE, CANVAS_SIZE, LV_COLOR_FORMAT_ARGB8888);
    TEST_ASSERT_NOT_NULL(buf);
    TEST_ASSERT_EQUAL_PTR(&ifc_a, buf->ifc);
    /* The canvas owns the buffer: tearDown deletes the display with the canvas */
}

#if LV_USE_LOTTIE
void test_draw_unit_per_display_lottie_buffer(void)
{
    lv_obj_t * lottie = lv_lottie_create(lv_display_get_screen_active(disp_a));
    lv_draw_buf_t * buf = lv_lottie_create_draw_buf(lottie, CANVAS_SIZE, CANVAS_SIZE);
    TEST_ASSERT_NOT_NULL(buf);
    TEST_ASSERT_EQUAL_PTR(&ifc_a, buf->ifc);
}
#endif

#if LV_USE_SNAPSHOT
void test_draw_unit_per_display_snapshot_buffer(void)
{
    lv_obj_t * obj = lv_obj_create(lv_display_get_screen_active(disp_a));
    lv_obj_set_size(obj, CANVAS_SIZE / 2, CANVAS_SIZE / 2);

    lv_draw_buf_t * created = lv_snapshot_create_draw_buf(obj, LV_COLOR_FORMAT_ARGB8888);
    TEST_ASSERT_NOT_NULL(created);
    TEST_ASSERT_EQUAL_PTR(&ifc_a, created->ifc);
    lv_draw_buf_destroy(created);

    lv_draw_buf_t * taken = lv_snapshot_take(obj, LV_COLOR_FORMAT_ARGB8888);
    TEST_ASSERT_NOT_NULL(taken);
    TEST_ASSERT_EQUAL_PTR(&ifc_a, taken->ifc);
    lv_draw_buf_destroy(taken);
}
#endif

/* The display's draw unit API */

static lv_display_t * display_without_buffers_create(void)
{
    lv_display_t * disp = lv_display_create(CANVAS_SIZE, CANVAS_SIZE);
    lv_display_set_default(disp_default);
    return disp;
}

void test_draw_unit_per_display_get_returns_set_unit(void)
{
    TEST_ASSERT_EQUAL_PTR(&unit_a->base, lv_display_get_draw_unit(disp_a));
}

void test_draw_unit_per_display_get_follows_new_main_unit(void)
{
    fake_unit_t * unit_c = fake_unit_create("FAKE_C", LV_COLOR_FORMAT_ARGB8888);

    TEST_ASSERT_EQUAL_PTR(&unit_c->base, lv_display_get_draw_unit(disp_main));
    TEST_ASSERT_EQUAL_PTR(&unit_a->base, lv_display_get_draw_unit(disp_a));

    fake_unit_delete(unit_c);
}

void test_draw_unit_per_display_set_null_restores_main_unit(void)
{
    lv_display_t * disp = display_without_buffers_create();

    TEST_ASSERT_EQUAL(LV_RESULT_OK, lv_display_set_draw_unit(disp, &unit_a->base));
    TEST_ASSERT_EQUAL_PTR(&unit_a->base, lv_display_get_draw_unit(disp));
    TEST_ASSERT_EQUAL(LV_RESULT_OK, lv_display_set_draw_unit(disp, NULL));
    TEST_ASSERT_EQUAL_PTR(&unit_b->base, lv_display_get_draw_unit(disp));

    lv_display_delete(disp);
}

void test_draw_unit_per_display_set_refused_after_set_buffers(void)
{
    /* disp_a got its buffers with lv_display_set_buffers() in setUp */
    TEST_ASSERT_EQUAL(LV_RESULT_INVALID, lv_display_set_draw_unit(disp_a, &unit_b->base));
    TEST_ASSERT_EQUAL_PTR(&unit_a->base, lv_display_get_draw_unit(disp_a));

    TEST_ASSERT_EQUAL(LV_RESULT_INVALID, lv_display_set_draw_unit(disp_a, NULL));
    TEST_ASSERT_EQUAL_PTR(&unit_a->base, lv_display_get_draw_unit(disp_a));
}

void test_draw_unit_per_display_set_refused_after_create_draw_buffers(void)
{
    lv_display_t * disp = display_without_buffers_create();
    TEST_ASSERT_EQUAL(LV_RESULT_OK, lv_display_create_draw_buffers(disp, 1, 0, LV_DISPLAY_RENDER_MODE_FULL));

    TEST_ASSERT_EQUAL(LV_RESULT_INVALID, lv_display_set_draw_unit(disp, &unit_a->base));
    TEST_ASSERT_EQUAL_PTR(&unit_b->base, lv_display_get_draw_unit(disp));

    lv_display_delete(disp);
}

void test_draw_unit_per_display_set_refused_after_set_draw_buffers(void)
{
    lv_display_t * disp = display_without_buffers_create();
    lv_draw_buf_t * buf = lv_draw_buf_create_display(lv_draw_buf_get_cpu_interface(), CANVAS_SIZE, CANVAS_SIZE,
                                                     lv_display_get_color_format(disp));
    TEST_ASSERT_NOT_NULL(buf);
    lv_display_set_draw_buffers(disp, buf, NULL, NULL);

    TEST_ASSERT_EQUAL(LV_RESULT_INVALID, lv_display_set_draw_unit(disp, &unit_a->base));
    TEST_ASSERT_EQUAL_PTR(&unit_b->base, lv_display_get_draw_unit(disp));

    lv_display_delete(disp);
    lv_draw_buf_destroy(buf);
}

void test_draw_unit_per_display_interface_of_display_unit(void)
{
    TEST_ASSERT_EQUAL_PTR(&ifc_a, lv_display_get_draw_buf_interface(disp_a));
    TEST_ASSERT_EQUAL_PTR(&ifc_b, lv_display_get_draw_buf_interface(disp_main));
}

void test_draw_unit_per_display_interface_cpu_without_unit_interface(void)
{
    /* Without its own interface the display unit draws into CPU memory, whatever the main unit's is */
    unit_a->base.buf_ifc = NULL;
    TEST_ASSERT_EQUAL_PTR(lv_draw_buf_get_cpu_interface(), lv_display_get_draw_buf_interface(disp_a));
}

#endif
