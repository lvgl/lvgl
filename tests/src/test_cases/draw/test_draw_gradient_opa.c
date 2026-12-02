#if LV_BUILD_TEST
#include "../lvgl.h"
#include "../../lvgl_private.h"

#include "unity/unity.h"

/* Translucent gradients drawn on a canvas, checked against source-over computed here. The stops have one color, so
 * the expected pixel is exact wherever the shape covers the canvas. */

#define CANVAS_SIZE 40

/* The simulator can stand in for a GPU with and without hardware premultiplication and the extended linear
 * gradient API: GC555 has both, GC255 neither */
#define VG_LITE_SIMULATED (LV_USE_DRAW_VG_LITE && LV_USE_VG_LITE_THORVG)

typedef enum {
    SHAPE_FILL_HOR,
    SHAPE_FILL_LINEAR,
    SHAPE_FILL_RADIAL,
    SHAPE_TRIANGLE,
    SHAPE_VECTOR_LINEAR,
    SHAPE_VECTOR_RADIAL,
} shape_t;

typedef struct {
    lv_opa_t stop_opa;
    lv_opa_t opa;       /**< The draw descriptor's opa; LV_OPA_MAX and above count as opaque */
} opa_case_t;

static const opa_case_t opa_cases[] = {
    {LV_OPA_COVER, LV_OPA_COVER},
    {LV_OPA_COVER, LV_OPA_50},
    {LV_OPA_50, LV_OPA_COVER},
    {LV_OPA_50, LV_OPA_50},
    {LV_OPA_50, 254},
};

static const lv_color_format_t color_formats[] = {
    LV_COLOR_FORMAT_ARGB8888,
    LV_COLOR_FORMAT_ARGB8888_PREMULTIPLIED,
};

#define STOP_COLOR 0xC86432
#define BG_COLOR   0xAAAAFF

static lv_draw_buf_t * canvas_buf;

#if VG_LITE_SIMULATED
static void set_gpu(bool hw_premultiply, bool linear_grad_ext)
{
    vg_lite_tvg_set_hw_premultiply(hw_premultiply);
    vg_lite_tvg_set_linear_grad_ext(linear_grad_ext);
    lv_vg_lite_utils_init();
    /* Decoded images and gradients are cached for the GPU they were created for */
    lv_image_cache_drop(NULL);
    for(lv_draw_unit_t * u = lv_draw_unit_get_next(NULL); u; u = lv_draw_unit_get_next(u)) {
        if(lv_strcmp(lv_draw_unit_get_name(u), "VG_LITE") == 0) {
            lv_cache_drop_all(lv_vg_lite_grad_ctx_get_cache(((lv_draw_vg_lite_unit_t *)u)->grad_ctx), NULL);
        }
    }
}
#endif

void setUp(void)
{
}

void tearDown(void)
{
    lv_obj_clean(lv_screen_active());
    if(canvas_buf) {
        lv_draw_buf_destroy(canvas_buf);
        canvas_buf = NULL;
    }
#if VG_LITE_SIMULATED
    set_gpu(LV_VG_LITE_THORVG_HW_PREMULTIPLY_SUPPORT, LV_VG_LITE_THORVG_LINEAR_GRADIENT_EXT_SUPPORT);
#endif
}

static void init_stops(lv_grad_dsc_t * grad, lv_opa_t stop_opa)
{
    const lv_color_t colors[2] = {lv_color_hex(STOP_COLOR), lv_color_hex(STOP_COLOR)};
    const lv_opa_t opas[2] = {stop_opa, stop_opa};
    lv_grad_init_stops(grad, colors, opas, NULL, 2);
}

static void draw_shape(lv_layer_t * layer, shape_t shape, const opa_case_t * c)
{
    lv_area_t area = {0, 0, CANVAS_SIZE - 1, CANVAS_SIZE - 1};

    switch(shape) {
        case SHAPE_FILL_HOR:
        case SHAPE_FILL_LINEAR:
        case SHAPE_FILL_RADIAL: {
                lv_draw_fill_dsc_t dsc;
                lv_draw_fill_dsc_init(&dsc);
                dsc.opa = c->opa;
                init_stops(&dsc.grad, c->stop_opa);
                const int32_t mid = CANVAS_SIZE / 2;
                if(shape == SHAPE_FILL_HOR) {
                    lv_grad_horizontal_init(&dsc.grad);
                }
                else if(shape == SHAPE_FILL_LINEAR) {
                    lv_grad_linear_init(&dsc.grad, 0, 0, CANVAS_SIZE, CANVAS_SIZE, LV_GRAD_EXTEND_PAD);
                }
                else {
                    lv_grad_radial_init(&dsc.grad, mid, mid, CANVAS_SIZE, mid, LV_GRAD_EXTEND_PAD);
                }
                lv_draw_fill(layer, &dsc, &area);
                break;
            }
        case SHAPE_TRIANGLE: {
                lv_draw_triangle_dsc_t dsc;
                lv_draw_triangle_dsc_init(&dsc);
                dsc.p[0].x = 0;
                dsc.p[0].y = 0;
                dsc.p[1].x = 2 * CANVAS_SIZE;
                dsc.p[1].y = 0;
                dsc.p[2].x = 0;
                dsc.p[2].y = 2 * CANVAS_SIZE;
                dsc.color = lv_color_hex(STOP_COLOR);
                dsc.opa = c->opa;
                init_stops(&dsc.grad, c->stop_opa);
                lv_grad_horizontal_init(&dsc.grad);
                lv_draw_triangle(layer, &dsc);
                break;
            }
        case SHAPE_VECTOR_LINEAR:
        case SHAPE_VECTOR_RADIAL: {
#if LV_USE_VECTOR_GRAPHIC
                lv_draw_vector_dsc_t * dsc = lv_draw_vector_dsc_create(layer);
                lv_vector_path_t * path = lv_vector_path_create(LV_VECTOR_PATH_QUALITY_MEDIUM);
                lv_vector_path_append_rectangle(path, 0, 0, CANVAS_SIZE, CANVAS_SIZE, 0, 0);
                lv_grad_stop_t stops[2] = {
                    {.color = lv_color_hex(STOP_COLOR), .opa = c->stop_opa, .frac = 0},
                    {.color = lv_color_hex(STOP_COLOR), .opa = c->stop_opa, .frac = 255},
                };
                lv_draw_vector_dsc_set_fill_units(dsc, LV_VECTOR_FILL_UNITS_USER_SPACE_ON_USE);
                lv_draw_vector_dsc_set_fill_gradient_color_stops(dsc, stops, 2);
                if(shape == SHAPE_VECTOR_LINEAR) {
                    lv_draw_vector_dsc_set_fill_linear_gradient(dsc, 0, 0, CANVAS_SIZE, CANVAS_SIZE);
                }
                else {
                    lv_draw_vector_dsc_set_fill_radial_gradient(dsc, CANVAS_SIZE / 2, CANVAS_SIZE / 2, CANVAS_SIZE);
                }
                lv_draw_vector_dsc_set_stroke_opa(dsc, LV_OPA_TRANSP);
                lv_draw_vector_dsc_add_path(dsc, path);
                lv_draw_vector(dsc);
                lv_vector_path_delete(path);
                lv_draw_vector_dsc_delete(dsc);
#endif
                break;
            }
    }
}

/* Straight source-over, rounded to 8 bits */
static lv_color32_t expected_straight(double src_alpha, bool opaque_bg)
{
    lv_color32_t s = lv_color32_make(STOP_COLOR >> 16, (STOP_COLOR >> 8) & 0xff, STOP_COLOR & 0xff, 0);
    lv_color32_t d = lv_color32_make(BG_COLOR >> 16, (BG_COLOR >> 8) & 0xff, BG_COLOR & 0xff, 0);
    double da = opaque_bg ? 1.0 : 0.0;
    double oa = src_alpha + da * (1 - src_alpha);
    lv_color32_t o = lv_color32_make(0, 0, 0, (uint8_t)(oa * 255 + 0.5));
    if(oa > 0) {
        o.red = (uint8_t)((s.red * src_alpha + d.red * da * (1 - src_alpha)) / oa + 0.5);
        o.green = (uint8_t)((s.green * src_alpha + d.green * da * (1 - src_alpha)) / oa + 0.5);
        o.blue = (uint8_t)((s.blue * src_alpha + d.blue * da * (1 - src_alpha)) / oa + 0.5);
    }
    return o;
}

static void assert_case(shape_t shape, const opa_case_t * c, lv_color_format_t cf, bool opaque_bg, const char * gpu)
{
    canvas_buf = lv_draw_buf_create(CANVAS_SIZE, CANVAS_SIZE, cf, LV_STRIDE_AUTO);
    TEST_ASSERT_NOT_NULL(canvas_buf);
    lv_draw_buf_clear(canvas_buf, NULL);
    /* lv_canvas_fill_bg() can't fill ARGB8888_PREMULTIPLIED; opaque pixels are the same in both formats */
    if(opaque_bg) {
        lv_color32_t bg = lv_color32_make(BG_COLOR >> 16, (BG_COLOR >> 8) & 0xff, BG_COLOR & 0xff, LV_OPA_COVER);
        for(int32_t y = 0; y < CANVAS_SIZE; y++) {
            for(int32_t x = 0; x < CANVAS_SIZE; x++) {
                *(lv_color32_t *)lv_draw_buf_goto_xy(canvas_buf, x, y) = bg;
            }
        }
    }
    lv_obj_t * canvas = lv_canvas_create(lv_screen_active());
    lv_canvas_set_draw_buf(canvas, canvas_buf);

    lv_layer_t layer;
    lv_canvas_init_layer(canvas, &layer);
    draw_shape(&layer, shape, c);
    lv_canvas_finish_layer(canvas, &layer);

    lv_opa_t opa = c->opa >= LV_OPA_MAX ? LV_OPA_COVER : c->opa;
    lv_color32_t e = expected_straight(c->stop_opa / 255.0 * opa / 255.0, opaque_bg);
    bool premultiplied = cf == LV_COLOR_FORMAT_ARGB8888_PREMULTIPLIED;
    if(premultiplied) {
        e.red = (uint8_t)(e.red * e.alpha / 255.0 + 0.5);
        e.green = (uint8_t)(e.green * e.alpha / 255.0 + 0.5);
        e.blue = (uint8_t)(e.blue * e.alpha / 255.0 + 0.5);
    }

    lv_color32_t px = *(const lv_color32_t *)lv_draw_buf_goto_xy(canvas_buf, CANVAS_SIZE / 2, CANVAS_SIZE / 2);

    char msg[160];
    lv_snprintf(msg, sizeof(msg), "shape %d, stop opa %d, opa %d, %s, %s background, %s: got %02X%02X%02X/%02X,"
                " expected %02X%02X%02X/%02X", (int)shape, c->stop_opa, c->opa,
                premultiplied ? "premultiplied" : "straight", opaque_bg ? "opaque" : "no", gpu,
                px.red, px.green, px.blue, px.alpha, e.red, e.green, e.blue, e.alpha);
    uint8_t color_tolerance = 2;
#if !LV_USE_DRAW_VG_LITE
    /* SW premultiplies with `>> 8`, not /255, when it blends into a premultiplied buffer */
    if(premultiplied) color_tolerance = 4;
#endif
    TEST_ASSERT_UINT8_WITHIN_MESSAGE(color_tolerance, e.red, px.red, msg);
    TEST_ASSERT_UINT8_WITHIN_MESSAGE(color_tolerance, e.green, px.green, msg);
    TEST_ASSERT_UINT8_WITHIN_MESSAGE(color_tolerance, e.blue, px.blue, msg);
    TEST_ASSERT_UINT8_WITHIN_MESSAGE(1, e.alpha, px.alpha, msg);

    lv_obj_delete(canvas);
    lv_draw_buf_destroy(canvas_buf);
    canvas_buf = NULL;
}

static void assert_shape_on_gpu(shape_t shape, const char * gpu)
{
    bool vector = shape == SHAPE_VECTOR_LINEAR || shape == SHAPE_VECTOR_RADIAL;
    for(uint32_t i = 0; i < sizeof(opa_cases) / sizeof(opa_cases[0]); i++) {
        /* A vector fill has no opa of its own here: the stops' opacity is the only one */
        if(vector && opa_cases[i].opa != LV_OPA_COVER) continue;
        for(uint32_t f = 0; f < sizeof(color_formats) / sizeof(color_formats[0]); f++) {
            assert_case(shape, &opa_cases[i], color_formats[f], true, gpu);
            assert_case(shape, &opa_cases[i], color_formats[f], false, gpu);
        }
    }
}

static void assert_shape(shape_t shape)
{
#if LV_USE_DRAW_NANOVG
    LV_UNUSED(shape);
    TEST_IGNORE_MESSAGE("NanoVG's readback replaces the canvas' content");
#elif VG_LITE_SIMULATED
    set_gpu(true, true);
    assert_shape_on_gpu(shape, "hw premultiply, linear ext");
    set_gpu(true, false);
    assert_shape_on_gpu(shape, "hw premultiply");
    set_gpu(false, true);
    assert_shape_on_gpu(shape, "linear ext");
    set_gpu(false, false);
    assert_shape_on_gpu(shape, "neither");
#else
    assert_shape_on_gpu(shape, "-");
#endif
}

void test_draw_gradient_opa_fill_hor(void)
{
    assert_shape(SHAPE_FILL_HOR);
}

void test_draw_gradient_opa_fill_linear(void)
{
#if LV_USE_DRAW_SW_COMPLEX_GRADIENTS
    assert_shape(SHAPE_FILL_LINEAR);
#else
    TEST_IGNORE_MESSAGE("Needs LV_USE_DRAW_SW_COMPLEX_GRADIENTS");
#endif
}

void test_draw_gradient_opa_fill_radial(void)
{
#if LV_USE_DRAW_SW_COMPLEX_GRADIENTS
    assert_shape(SHAPE_FILL_RADIAL);
#else
    TEST_IGNORE_MESSAGE("Needs LV_USE_DRAW_SW_COMPLEX_GRADIENTS");
#endif
}

void test_draw_gradient_opa_triangle(void)
{
    assert_shape(SHAPE_TRIANGLE);
}

static void assert_vector_shape(shape_t shape)
{
#if LV_USE_VECTOR_GRAPHIC
    assert_shape(shape);
#else
    LV_UNUSED(shape);
    TEST_IGNORE_MESSAGE("Needs LV_USE_VECTOR_GRAPHIC");
#endif
}

void test_draw_gradient_opa_vector_linear(void)
{
    assert_vector_shape(SHAPE_VECTOR_LINEAR);
}

void test_draw_gradient_opa_vector_radial(void)
{
    assert_vector_shape(SHAPE_VECTOR_RADIAL);
}

#endif
