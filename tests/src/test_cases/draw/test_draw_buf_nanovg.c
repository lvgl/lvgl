#if LV_BUILD_TEST
#include "../lvgl.h"
#include "../../lvgl_private.h"

#include "unity/unity.h"

/*The interface of the buffers that the default display draws*/
static inline const lv_draw_buf_interface_t * display_ifc(void)
{
    return lv_display_get_draw_buf_interface(lv_display_get_default());
}

/* Unity's runner generator ignores #if, so the test functions always exist and only their bodies are guarded */

#define BUF_W 10
#define BUF_H 4

static lv_draw_buf_t * g_buf;
static lv_draw_buf_t * g_buf2;
static lv_draw_buf_t * g_image_buf;
static lv_draw_buf_t * g_image;
static void * g_image_mem;

void setUp(void)
{
#if !LV_USE_DRAW_NANOVG
    TEST_IGNORE_MESSAGE("needs the NanoVG unit");
#endif
}

void tearDown(void)
{
    /* Canvases are children of the active screen; they don't own their buffer */
    lv_obj_clean(lv_screen_active());
    lv_draw_buf_destroy(g_buf);
    g_buf = NULL;
    lv_draw_buf_destroy(g_buf2);
    g_buf2 = NULL;
    lv_draw_buf_destroy(g_image_buf);
    g_image_buf = NULL;
    lv_draw_buf_destroy(g_image);
    g_image = NULL;
    lv_free(g_image_mem);
    g_image_mem = NULL;
}

#if LV_USE_DRAW_NANOVG

static lv_draw_nanovg_unit_t * nanovg_unit(void)
{
    lv_draw_unit_t * main_unit = LV_GLOBAL_DEFAULT()->draw_info.unit_head;
    TEST_ASSERT_EQUAL_STRING("NANOVG", main_unit->name);
    return (lv_draw_nanovg_unit_t *)main_unit;
}

static lv_draw_buf_t * create_layer_buf(lv_color_format_t cf)
{
    lv_draw_buf_t * buf = lv_draw_buf_create_layer(display_ifc(), BUF_W, BUF_H, cf);
    TEST_ASSERT_NOT_NULL(buf);
    return buf;
}

static lv_draw_buf_t * create_image_buf(uint32_t w, uint32_t h, lv_color_format_t cf)
{
    lv_draw_buf_t * buf = lv_draw_buf_create_image(display_ifc(), w, h, cf);
    TEST_ASSERT_NOT_NULL(buf);
    return buf;
}

/* A different value in every byte of every pixel, so a swapped channel, row or column shows */
static uint8_t pattern_byte(int32_t x, int32_t y, uint32_t i)
{
    return (uint8_t)(0x10 + x * 0x11 + y * 0x30 + i * 0x45);
}

/* The bytes of a pixel the GPU keeps: XRGB8888's X byte isn't kept */
static uint32_t kept_bytes(lv_color_format_t cf)
{
    return cf == LV_COLOR_FORMAT_XRGB8888 ? 3 : lv_color_format_get_size(cf);
}

static uint8_t * mapping_px(const lv_draw_buf_mapping_t * mapping, int32_t x, int32_t y)
{
    return mapping->data + y * mapping->stride + x * lv_color_format_get_size(mapping->cf);
}

/* Writes the pattern into `area` (buffer coordinates), mapped WRITE */
static void write_pattern(lv_draw_buf_t * buf, const lv_area_t * area)
{
    lv_draw_buf_mapping_t mapping;
    TEST_ASSERT_EQUAL(LV_RESULT_OK, lv_draw_buf_map(buf, area, LV_DRAW_BUF_ACCESS_WRITE, &mapping));
    const uint32_t px_size = lv_color_format_get_size(buf->header.cf);
    for(int32_t y = 0; y < lv_area_get_height(area); y++) {
        for(int32_t x = 0; x < lv_area_get_width(area); x++) {
            uint8_t * px = mapping_px(&mapping, x, y);
            for(uint32_t i = 0; i < px_size; i++) px[i] = pattern_byte(area->x1 + x, area->y1 + y, i);
        }
    }
    lv_draw_buf_unmap(&mapping);
}

/* Sets every byte of the buffer to `value`, mapped WRITE */
static void fill(lv_draw_buf_t * buf, uint8_t value)
{
    lv_draw_buf_mapping_t mapping;
    TEST_ASSERT_EQUAL(LV_RESULT_OK, lv_draw_buf_map(buf, NULL, LV_DRAW_BUF_ACCESS_WRITE, &mapping));
    for(uint32_t y = 0; y < buf->header.h; y++) {
        lv_memset(mapping.data + y * mapping.stride, value, buf->header.w * lv_color_format_get_size(buf->header.cf));
    }
    lv_draw_buf_unmap(&mapping);
}

/* Asserts the pattern inside `area` and `outside` in every byte of the other pixels, mapped READ */
static void assert_pattern_in(lv_draw_buf_t * buf, const lv_area_t * area, uint8_t outside)
{
    const lv_color_format_t cf = buf->header.cf;
    lv_draw_buf_mapping_t mapping;
    TEST_ASSERT_EQUAL(LV_RESULT_OK, lv_draw_buf_map(buf, NULL, LV_DRAW_BUF_ACCESS_READ, &mapping));
    for(int32_t y = 0; y < (int32_t)buf->header.h; y++) {
        for(int32_t x = 0; x < (int32_t)buf->header.w; x++) {
            const bool inside = area && x >= area->x1 && x <= area->x2 && y >= area->y1 && y <= area->y2;
            const uint8_t * px = mapping_px(&mapping, x, y);
            for(uint32_t i = 0; i < kept_bytes(cf); i++) {
                const uint8_t expected = inside ? pattern_byte(x, y, i) : outside;
                TEST_ASSERT_EQUAL_HEX8_MESSAGE(expected, px[i], inside ? "inside" : "outside");
            }
        }
    }
    lv_draw_buf_unmap(&mapping);
}

/* Anti-aliasing may shade the pixels at the edges of what NanoVG draws a little */
#define DRAW_TOLERANCE 0x20

/* Asserts the bytes of an ARGB8888 pixel (B, G, R, A in memory) within DRAW_TOLERANCE */
static void assert_px_near(const uint8_t * expected, const uint8_t * px, int32_t x, int32_t y)
{
    for(uint32_t i = 0; i < 4; i++) {
        if(LV_ABS((int32_t)expected[i] - (int32_t)px[i]) > DRAW_TOLERANCE) {
            char msg[64];
            lv_snprintf(msg, sizeof(msg), "pixel (%d, %d) byte %d", (int)x, (int)y, (int)i);
            TEST_ASSERT_EQUAL_HEX8_MESSAGE(expected[i], px[i], msg);
        }
    }
}

/* Asserts `color` (opaque) inside `area` and transparent black elsewhere, in an ARGB8888 buffer */
static void assert_color_in(lv_draw_buf_t * buf, const lv_area_t * area, lv_color_t color)
{
    const uint8_t opaque[4] = {color.blue, color.green, color.red, 0xff};
    const uint8_t transparent[4] = {0, 0, 0, 0};
    lv_draw_buf_mapping_t mapping;
    TEST_ASSERT_EQUAL(LV_RESULT_OK, lv_draw_buf_map(buf, NULL, LV_DRAW_BUF_ACCESS_READ, &mapping));
    for(int32_t y = 0; y < (int32_t)buf->header.h; y++) {
        for(int32_t x = 0; x < (int32_t)buf->header.w; x++) {
            const bool inside = x >= area->x1 && x <= area->x2 && y >= area->y1 && y <= area->y2;
            assert_px_near(inside ? opaque : transparent, mapping_px(&mapping, x, y), x, y);
        }
    }
    lv_draw_buf_unmap(&mapping);
}

/* Fills `area` of `buf` with opaque `color` through NanoVG, on a canvas layer left open: the draw may still be queued */
static void nanovg_fill(lv_draw_buf_t * buf, lv_layer_t * layer, const lv_area_t * area, lv_color_t color)
{
    lv_obj_t * canvas = lv_canvas_create(lv_screen_active());
    lv_canvas_set_draw_buf(canvas, buf);
    lv_canvas_init_layer(canvas, layer);

    lv_draw_fill_dsc_t dsc;
    lv_draw_fill_dsc_init(&dsc);
    dsc.color = color;
    dsc.opa = LV_OPA_COVER;
    lv_draw_fill(layer, &dsc, area);
}

static void assert_round_trip(lv_draw_buf_t * buf)
{
    lv_area_t all = {0, 0, BUF_W - 1, BUF_H - 1};
    write_pattern(buf, &all);
    assert_pattern_in(buf, &all, 0);
}

static void assert_layer_round_trip(lv_color_format_t cf)
{
    g_buf = create_layer_buf(cf);
    assert_round_trip(g_buf);
}

static void assert_image_round_trip(lv_color_format_t cf)
{
    g_image_buf = create_image_buf(BUF_W, BUF_H, cf);
    assert_round_trip(g_image_buf);
}

/* Writes `value` into `*byte`, or asserts it's there */
static void raw_byte(uint8_t * byte, uint8_t value, bool check)
{
    if(check) TEST_ASSERT_EQUAL_HEX8(value, *byte);
    else *byte = value;
}

/* Writes the pattern into every byte the CPU sees of `buf` (palette, pixel rows, alpha plane), or asserts it's
 * there. Works on any color format, sub-byte ones included */
static void raw_pattern(lv_draw_buf_t * buf, bool check)
{
    const lv_color_format_t cf = buf->header.cf;
    lv_draw_buf_mapping_t mapping;
    TEST_ASSERT_EQUAL(LV_RESULT_OK, lv_draw_buf_map(buf, NULL, check ? LV_DRAW_BUF_ACCESS_READ : LV_DRAW_BUF_ACCESS_WRITE,
                                                    &mapping));

    if(LV_COLOR_FORMAT_IS_INDEXED(cf)) {
        TEST_ASSERT_NOT_NULL(mapping.palette);
        uint8_t * palette = (uint8_t *)mapping.palette;
        for(uint32_t i = 0; i < LV_COLOR_INDEXED_PALETTE_SIZE(cf) * sizeof(lv_color32_t); i++) {
            raw_byte(&palette[i], pattern_byte((int32_t)i, 7, 0), check);
        }
    }

    const uint32_t row_bytes = (buf->header.w * lv_color_format_get_bpp(cf) + 7) / 8;
    for(int32_t y = 0; y < (int32_t)buf->header.h; y++) {
        for(int32_t x = 0; x < (int32_t)row_bytes; x++) {
            raw_byte(mapping.data + y * mapping.stride + x, pattern_byte(x, y, 0), check);
        }
    }

    if(cf == LV_COLOR_FORMAT_RGB565A8) {
        TEST_ASSERT_NOT_NULL(mapping.alpha);
        for(int32_t y = 0; y < (int32_t)buf->header.h; y++) {
            for(int32_t x = 0; x < (int32_t)buf->header.w; x++) {
                raw_byte(mapping.alpha + y * (mapping.stride / 2) + x, pattern_byte(x, y, 3), check);
            }
        }
    }
    lv_draw_buf_unmap(&mapping);
}

static void assert_raw_image_round_trip(lv_color_format_t cf)
{
    g_image_buf = create_image_buf(BUF_W, BUF_H, cf);
    raw_pattern(g_image_buf, false);
    raw_pattern(g_image_buf, true);
}

/* Writes the pattern into the whole buffer, then asserts that a mapping of an area starts at the area */
static void assert_map_of_an_area(lv_draw_buf_t * buf)
{
    lv_area_t all = {0, 0, BUF_W - 1, BUF_H - 1};
    write_pattern(buf, &all);

    /* Rows 1..2 of 4, from column 3: a bottom-up readback of the wrong rows, or an offset in the wrong place,
     * shows here */
    lv_area_t area = {3, 1, 6, 2};
    lv_draw_buf_mapping_t mapping;
    TEST_ASSERT_EQUAL(LV_RESULT_OK, lv_draw_buf_map(buf, &area, LV_DRAW_BUF_ACCESS_READ, &mapping));
    for(int32_t y = 0; y < lv_area_get_height(&area); y++) {
        for(int32_t x = 0; x < lv_area_get_width(&area); x++) {
            const uint8_t * px = mapping_px(&mapping, x, y);
            for(uint32_t i = 0; i < 4; i++) {
                TEST_ASSERT_EQUAL_HEX8(pattern_byte(area.x1 + x, area.y1 + y, i), px[i]);
            }
        }
    }
    lv_draw_buf_unmap(&mapping);
}

static void nanovg_draw_image(lv_draw_buf_t * buf, const lv_draw_buf_t * src, const lv_area_t * area);

/* Sets every pixel of a 32-bit buffer to `px`, mapped WRITE */
static void fill_px(lv_draw_buf_t * buf, lv_color32_t px)
{
    lv_draw_buf_mapping_t mapping;
    TEST_ASSERT_EQUAL(LV_RESULT_OK, lv_draw_buf_map(buf, NULL, LV_DRAW_BUF_ACCESS_WRITE, &mapping));
    for(uint32_t y = 0; y < buf->header.h; y++) {
        lv_color32_t * row = (lv_color32_t *)(mapping.data + y * mapping.stride);
        for(uint32_t x = 0; x < buf->header.w; x++) row[x] = px;
    }
    lv_draw_buf_unmap(&mapping);
}

/* Fills an ARGB8888 buffer with `color` at `opa` (straight alpha), mapped WRITE */
static void fill_color(lv_draw_buf_t * buf, lv_color_t color, lv_opa_t opa)
{
    fill_px(buf, lv_color_to_32(color, opa));
}

/* `color` at `opa`, premultiplied, as the bytes of an ARGB8888 pixel (B, G, R, A in memory) */
static void premultiplied_bytes(lv_color_t color, lv_opa_t opa, uint8_t * bytes)
{
    lv_color32_t px = lv_color_to_32(color, opa);
    lv_color_premultiply(&px);
    lv_memcpy(bytes, &px, 4);
}

/* The CPU writes semi-transparent red with straight alpha into `buf`, then NanoVG fills an area with opaque
 * green. NanoVG blends premultiplied, so the buffer must turn premultiplied first: the red that's left reads
 * back premultiplied and the header says so. With `read_between`, a READ mapping comes between the two */
static void assert_nanovg_premultiplies_what_the_cpu_wrote(lv_draw_buf_t * buf, bool read_between)
{
    fill_color(buf, lv_color_hex(0xff0000), LV_OPA_50);
    if(read_between) {
        lv_draw_buf_mapping_t mapping;
        TEST_ASSERT_EQUAL(LV_RESULT_OK, lv_draw_buf_map(buf, NULL, LV_DRAW_BUF_ACCESS_READ, &mapping));
        lv_draw_buf_unmap(&mapping);
    }

    lv_layer_t layer;
    lv_area_t area = {1, 0, 2, 1};
    nanovg_fill(buf, &layer, &area, lv_color_hex(0x00ff00));
    lv_canvas_finish_layer(lv_obj_get_child(lv_screen_active(), 0), &layer);

    TEST_ASSERT_TRUE_MESSAGE(lv_draw_buf_has_flag(buf, LV_IMAGE_FLAGS_PREMULTIPLIED), "not marked premultiplied");
    uint8_t red[4];
    premultiplied_bytes(lv_color_hex(0xff0000), LV_OPA_50, red);
    const uint8_t green[4] = {0x00, 0xff, 0x00, 0xff};
    lv_draw_buf_mapping_t mapping;
    TEST_ASSERT_EQUAL(LV_RESULT_OK, lv_draw_buf_map(buf, NULL, LV_DRAW_BUF_ACCESS_READ, &mapping));
    for(int32_t y = 0; y < (int32_t)buf->header.h; y++) {
        for(int32_t x = 0; x < (int32_t)buf->header.w; x++) {
            const bool inside = x >= area.x1 && x <= area.x2 && y >= area.y1 && y <= area.y2;
            assert_px_near(inside ? green : red, mapping_px(&mapping, x, y), x, y);
        }
    }
    lv_draw_buf_unmap(&mapping);
}

/* Draws a 4 x 2 image of semi-transparent red the CPU wrote already premultiplied: in a `cf` buffer, with
 * `flags` set. The layer must show it premultiplied once, not twice */
static void assert_premultiplied_image_drawn_once(lv_color_format_t cf, lv_image_flags_t flags)
{
    g_image_buf = create_image_buf(4, 2, cf);
    if(flags) lv_draw_buf_set_flag(g_image_buf, flags);
    lv_color32_t px = lv_color_to_32(lv_color_hex(0xff0000), LV_OPA_50);
    lv_color_premultiply(&px);
    fill_px(g_image_buf, px);

    g_buf = create_layer_buf(LV_COLOR_FORMAT_ARGB8888);
    lv_draw_buf_clear(g_buf, NULL);
    lv_area_t area = {2, 1, 5, 2};
    nanovg_draw_image(g_buf, g_image_buf, &area);

    /* Over transparent black, a premultiplied source comes out as it is */
    const uint8_t * expected = (const uint8_t *)&px;
    const uint8_t transparent[4] = {0, 0, 0, 0};
    lv_draw_buf_mapping_t mapping;
    TEST_ASSERT_EQUAL(LV_RESULT_OK, lv_draw_buf_map(g_buf, NULL, LV_DRAW_BUF_ACCESS_READ, &mapping));
    for(int32_t y = 0; y < BUF_H; y++) {
        for(int32_t x = 0; x < BUF_W; x++) {
            const bool inside = x >= area.x1 && x <= area.x2 && y >= area.y1 && y <= area.y2;
            assert_px_near(inside ? expected : transparent, mapping_px(&mapping, x, y), x, y);
        }
    }
    lv_draw_buf_unmap(&mapping);
}

/* Imports CPU memory holding a `w` x `h` ARGB8888 image of `color` at `opa` (straight alpha) into g_image,
 * through the default display's interface. Returns the start of the pixels */
static uint8_t * import_image(int32_t w, int32_t h, lv_color_t color, lv_opa_t opa)
{
    const lv_draw_buf_interface_t * ifc = display_ifc();
    const uint32_t stride = lv_draw_buf_get_stride(ifc, w, LV_COLOR_FORMAT_ARGB8888);
    const uint32_t align = lv_draw_buf_get_align(ifc);
    const uint32_t size = stride * h;
    g_image_mem = lv_malloc(size + align - 1);
    TEST_ASSERT_NOT_NULL(g_image_mem);
    uint8_t * pixels = (uint8_t *)LV_ROUND_UP((lv_uintptr_t)g_image_mem, align);
    for(int32_t y = 0; y < h; y++) {
        lv_color32_t * row = (lv_color32_t *)(pixels + y * stride);
        for(int32_t x = 0; x < w; x++) row[x] = lv_color_to_32(color, opa);
    }

    g_image = lv_draw_buf_import(ifc, pixels, size, w, h, LV_COLOR_FORMAT_ARGB8888, stride,
                                 LV_DRAW_BUF_IMPORT_FLAG_NONE);
    TEST_ASSERT_NOT_NULL(g_image);
    return pixels;
}

/* Import A8 memory with value 0 into g_image */
static void import_a8(lv_draw_buf_import_flag_t flags)
{
    const lv_draw_buf_interface_t * ifc = display_ifc();
    const uint32_t stride = lv_draw_buf_get_stride(ifc, BUF_W, LV_COLOR_FORMAT_A8);
    const uint32_t align = lv_draw_buf_get_align(ifc);
    const uint32_t size = stride * BUF_H;
    g_image_mem = lv_calloc(1, size + align - 1);
    TEST_ASSERT_NOT_NULL(g_image_mem);
    uint8_t * pixels = (uint8_t *)LV_ROUND_UP((lv_uintptr_t)g_image_mem, align);
    g_image = lv_draw_buf_import(ifc, pixels, size, BUF_W, BUF_H, LV_COLOR_FORMAT_A8, stride, flags);
    TEST_ASSERT_NOT_NULL(g_image);
}

/* Draws the image `src` at `area` of `buf` through NanoVG and finishes the layer */
static void nanovg_draw_image(lv_draw_buf_t * buf, const lv_draw_buf_t * src, const lv_area_t * area)
{
    lv_obj_t * canvas = lv_canvas_create(lv_screen_active());
    lv_canvas_set_draw_buf(canvas, buf);
    lv_layer_t layer;
    lv_canvas_init_layer(canvas, &layer);

    lv_draw_image_dsc_t dsc;
    lv_draw_image_dsc_init(&dsc);
    dsc.src = src;
    lv_draw_image(&layer, &dsc, area);

    lv_canvas_finish_layer(canvas, &layer);
    lv_obj_delete(canvas);
}

/* Asserts opaque `inside` in `area` and opaque `outside` elsewhere, in an ARGB8888 mapping */
static void assert_two_colors(const lv_draw_buf_mapping_t * mapping, const lv_area_t * area, lv_color_t inside,
                              lv_color_t outside)
{
    const uint8_t in[4] = {inside.blue, inside.green, inside.red, 0xff};
    const uint8_t out[4] = {outside.blue, outside.green, outside.red, 0xff};
    for(int32_t y = mapping->area.y1; y <= mapping->area.y2; y++) {
        for(int32_t x = mapping->area.x1; x <= mapping->area.x2; x++) {
            const bool is_in = x >= area->x1 && x <= area->x2 && y >= area->y1 && y <= area->y2;
            assert_px_near(is_in ? in : out, mapping_px(mapping, x - mapping->area.x1, y - mapping->area.y1), x, y);
        }
    }
}

#endif /*LV_USE_DRAW_NANOVG*/

void test_draw_buf_nanovg_interface_is_the_displays_interface(void)
{
#if LV_USE_DRAW_NANOVG
    lv_draw_nanovg_unit_t * u = nanovg_unit();
    TEST_ASSERT_EQUAL_PTR(&u->buf_ifc, u->base_unit.buf_ifc);
    TEST_ASSERT_EQUAL_PTR(&u->buf_ifc, display_ifc());
#endif
}

void test_draw_buf_nanovg_layer_keeps_what_the_cpu_wrote_argb8888(void)
{
#if LV_USE_DRAW_NANOVG
    assert_layer_round_trip(LV_COLOR_FORMAT_ARGB8888);
#endif
}

void test_draw_buf_nanovg_layer_keeps_what_the_cpu_wrote_xrgb8888(void)
{
#if LV_USE_DRAW_NANOVG
    assert_layer_round_trip(LV_COLOR_FORMAT_XRGB8888);
#endif
}

void test_draw_buf_nanovg_layer_keeps_what_the_cpu_wrote_rgb565(void)
{
#if LV_USE_DRAW_NANOVG
    assert_layer_round_trip(LV_COLOR_FORMAT_RGB565);
#endif
}

void test_draw_buf_nanovg_map_of_an_area_starts_at_the_area(void)
{
#if LV_USE_DRAW_NANOVG
    g_buf = create_layer_buf(LV_COLOR_FORMAT_ARGB8888);
    assert_map_of_an_area(g_buf);
#endif
}

void test_draw_buf_nanovg_write_to_an_area_keeps_the_rest(void)
{
#if LV_USE_DRAW_NANOVG
    g_buf = create_layer_buf(LV_COLOR_FORMAT_ARGB8888);
    fill(g_buf, 0x5a);

    lv_area_t area = {2, 1, 4, 2};
    write_pattern(g_buf, &area);

    assert_pattern_in(g_buf, &area, 0x5a);
#endif
}

void test_draw_buf_nanovg_map_shows_what_nanovg_drew(void)
{
#if LV_USE_DRAW_NANOVG
    g_buf = create_layer_buf(LV_COLOR_FORMAT_ARGB8888);
    lv_draw_buf_clear(g_buf, NULL);

    /* The top two rows only: a readback upside down shows here */
    lv_layer_t layer;
    lv_area_t area = {1, 0, 4, 1};
    nanovg_fill(g_buf, &layer, &area, lv_color_hex(0xff0000));

    /* Before the layer is finished: map waits for the queued draw */
    assert_color_in(g_buf, &area, lv_color_hex(0xff0000));

    lv_canvas_finish_layer(lv_obj_get_child(lv_screen_active(), 0), &layer);
#endif
}

void test_draw_buf_nanovg_nanovg_draws_over_what_the_cpu_wrote(void)
{
#if LV_USE_DRAW_NANOVG
    g_buf = create_layer_buf(LV_COLOR_FORMAT_ARGB8888);
    lv_area_t all = {0, 0, BUF_W - 1, BUF_H - 1};
    write_pattern(g_buf, &all);

    lv_layer_t layer;
    lv_area_t area = {6, 2, 8, 3};
    nanovg_fill(g_buf, &layer, &area, lv_color_hex(0x00ff00));
    lv_canvas_finish_layer(lv_obj_get_child(lv_screen_active(), 0), &layer);

    lv_draw_buf_mapping_t mapping;
    TEST_ASSERT_EQUAL(LV_RESULT_OK, lv_draw_buf_map(g_buf, NULL, LV_DRAW_BUF_ACCESS_READ, &mapping));
    for(int32_t y = 0; y < BUF_H; y++) {
        for(int32_t x = 0; x < BUF_W; x++) {
            const bool inside = x >= area.x1 && x <= area.x2 && y >= area.y1 && y <= area.y2;
            const uint8_t green[4] = {0x00, 0xff, 0x00, 0xff};
            /* NanoVG blends premultiplied: the straight pixels the CPU wrote turn premultiplied */
            lv_color32_t cpu = {pattern_byte(x, y, 0), pattern_byte(x, y, 1), pattern_byte(x, y, 2), pattern_byte(x, y, 3)};
            lv_color_premultiply(&cpu);
            assert_px_near(inside ? green : (const uint8_t *)&cpu, mapping_px(&mapping, x, y), x, y);
        }
    }
    lv_draw_buf_unmap(&mapping);
#endif
}

void test_draw_buf_nanovg_clear_clears_only_the_area(void)
{
#if LV_USE_DRAW_NANOVG
    g_buf = create_layer_buf(LV_COLOR_FORMAT_ARGB8888);
    lv_area_t all = {0, 0, BUF_W - 1, BUF_H - 1};
    write_pattern(g_buf, &all);

    lv_area_t area = {2, 1, 5, 2};
    lv_draw_buf_clear(g_buf, &area);

    lv_draw_buf_mapping_t mapping;
    TEST_ASSERT_EQUAL(LV_RESULT_OK, lv_draw_buf_map(g_buf, NULL, LV_DRAW_BUF_ACCESS_READ, &mapping));
    for(int32_t y = 0; y < BUF_H; y++) {
        for(int32_t x = 0; x < BUF_W; x++) {
            const bool inside = x >= area.x1 && x <= area.x2 && y >= area.y1 && y <= area.y2;
            const uint8_t * px = mapping_px(&mapping, x, y);
            for(uint32_t i = 0; i < 4; i++) {
                TEST_ASSERT_EQUAL_HEX8(inside ? 0 : pattern_byte(x, y, i), px[i]);
            }
        }
    }
    lv_draw_buf_unmap(&mapping);
#endif
}

void test_draw_buf_nanovg_destroy_after_a_draw_and_a_write(void)
{
#if LV_USE_DRAW_NANOVG
    /* A layer buffer NanoVG drew into, then the CPU wrote: freeing it must free its GPU side too
     * (the leak check and ASan catch what's left behind) */
    lv_draw_buf_t * buf = create_layer_buf(LV_COLOR_FORMAT_ARGB8888);
    lv_draw_buf_clear(buf, NULL);
    lv_layer_t layer;
    lv_area_t area = {0, 0, 3, 3};
    nanovg_fill(buf, &layer, &area, lv_color_hex(0x0000ff));
    lv_canvas_finish_layer(lv_obj_get_child(lv_screen_active(), 0), &layer);
    lv_obj_clean(lv_screen_active());
    fill(buf, 0x22);
    lv_draw_buf_destroy(buf);

    /* The unit still works on a new buffer */
    g_buf = create_layer_buf(LV_COLOR_FORMAT_ARGB8888);
    lv_area_t all = {0, 0, BUF_W - 1, BUF_H - 1};
    write_pattern(g_buf, &all);
    assert_pattern_in(g_buf, &all, 0);
#endif
}

void test_draw_buf_nanovg_layer_keeps_what_the_cpu_wrote_rgb888(void)
{
#if LV_USE_DRAW_NANOVG
    assert_layer_round_trip(LV_COLOR_FORMAT_RGB888);
#endif
}

/* Images of a format an FBO holds are GPU memory, like layers: NanoVG draws into them (canvas, snapshot) and
 * draws them from their FBO. Images of the other formats, imported memory and glyphs are CPU memory a cache
 * turns into a GPU handle (a texture, a place in an atlas). That's why the interface has a callback per
 * purpose */
void test_draw_buf_nanovg_image_of_a_gpu_format_has_an_fbo(void)
{
#if LV_USE_DRAW_NANOVG
    const lv_color_format_t formats[] = {
        LV_COLOR_FORMAT_ARGB8888, LV_COLOR_FORMAT_ARGB8888_PREMULTIPLIED, LV_COLOR_FORMAT_XRGB8888,
        LV_COLOR_FORMAT_RGB888, LV_COLOR_FORMAT_RGB565,
    };
    for(uint32_t i = 0; i < sizeof(formats) / sizeof(formats[0]); i++) {
        g_image_buf = create_image_buf(BUF_W, BUF_H, formats[i]);
        TEST_ASSERT_NOT_NULL_MESSAGE(lv_draw_nanovg_buf_get_fbo(g_image_buf), "no FBO");
        lv_draw_buf_destroy(g_image_buf);
        g_image_buf = NULL;
    }
#endif
}

void test_draw_buf_nanovg_image_of_another_format_is_cpu_memory(void)
{
#if LV_USE_DRAW_NANOVG
    const lv_color_format_t formats[] = {
        LV_COLOR_FORMAT_A8, LV_COLOR_FORMAT_L8, LV_COLOR_FORMAT_I1, LV_COLOR_FORMAT_I8, LV_COLOR_FORMAT_RGB565A8,
        LV_COLOR_FORMAT_ARGB8565,
    };
    for(uint32_t i = 0; i < sizeof(formats) / sizeof(formats[0]); i++) {
        g_image_buf = create_image_buf(BUF_W, BUF_H, formats[i]);
        TEST_ASSERT_NULL_MESSAGE(lv_draw_nanovg_buf_get_fbo(g_image_buf), "has an FBO");
        lv_draw_buf_destroy(g_image_buf);
        g_image_buf = NULL;
    }
#endif
}

void test_draw_buf_nanovg_image_keeps_what_the_cpu_wrote_argb8888(void)
{
#if LV_USE_DRAW_NANOVG
    assert_image_round_trip(LV_COLOR_FORMAT_ARGB8888);
#endif
}

void test_draw_buf_nanovg_image_keeps_what_the_cpu_wrote_xrgb8888(void)
{
#if LV_USE_DRAW_NANOVG
    assert_image_round_trip(LV_COLOR_FORMAT_XRGB8888);
#endif
}

void test_draw_buf_nanovg_image_keeps_what_the_cpu_wrote_rgb888(void)
{
#if LV_USE_DRAW_NANOVG
    assert_image_round_trip(LV_COLOR_FORMAT_RGB888);
#endif
}

void test_draw_buf_nanovg_image_keeps_what_the_cpu_wrote_rgb565(void)
{
#if LV_USE_DRAW_NANOVG
    assert_image_round_trip(LV_COLOR_FORMAT_RGB565);
#endif
}

void test_draw_buf_nanovg_image_keeps_what_the_cpu_wrote_a8(void)
{
#if LV_USE_DRAW_NANOVG
    assert_raw_image_round_trip(LV_COLOR_FORMAT_A8);
#endif
}

void test_draw_buf_nanovg_image_keeps_what_the_cpu_wrote_i1(void)
{
#if LV_USE_DRAW_NANOVG
    assert_raw_image_round_trip(LV_COLOR_FORMAT_I1);
#endif
}

void test_draw_buf_nanovg_image_keeps_what_the_cpu_wrote_rgb565a8(void)
{
#if LV_USE_DRAW_NANOVG
    assert_raw_image_round_trip(LV_COLOR_FORMAT_RGB565A8);
#endif
}

void test_draw_buf_nanovg_map_of_an_area_of_an_image_starts_at_the_area(void)
{
#if LV_USE_DRAW_NANOVG
    g_image_buf = create_image_buf(BUF_W, BUF_H, LV_COLOR_FORMAT_ARGB8888);
    assert_map_of_an_area(g_image_buf);
#endif
}

void test_draw_buf_nanovg_write_to_an_area_of_an_image_keeps_the_rest(void)
{
#if LV_USE_DRAW_NANOVG
    g_image_buf = create_image_buf(BUF_W, BUF_H, LV_COLOR_FORMAT_ARGB8888);
    fill(g_image_buf, 0x5a);

    lv_area_t area = {2, 1, 4, 2};
    write_pattern(g_image_buf, &area);

    assert_pattern_in(g_image_buf, &area, 0x5a);
#endif
}

void test_draw_buf_nanovg_draws_an_image_the_cpu_wrote(void)
{
#if LV_USE_DRAW_NANOVG
    g_image_buf = create_image_buf(4, 2, LV_COLOR_FORMAT_ARGB8888);
    fill_color(g_image_buf, lv_color_hex(0x0000ff), LV_OPA_COVER);
    g_buf = create_layer_buf(LV_COLOR_FORMAT_ARGB8888);
    lv_draw_buf_clear(g_buf, NULL);

    lv_area_t area = {2, 1, 5, 2};
    nanovg_draw_image(g_buf, g_image_buf, &area);

    assert_color_in(g_buf, &area, lv_color_hex(0x0000ff));
#endif
}

void test_draw_buf_nanovg_draws_an_image_nanovg_drew_into(void)
{
#if LV_USE_DRAW_NANOVG
    /* A canvas NanoVG drew into, then drawn as an image: straight from its FBO */
    g_image_buf = create_image_buf(4, 2, LV_COLOR_FORMAT_ARGB8888);
    lv_layer_t canvas_layer;
    lv_area_t all = {0, 0, 3, 1};
    nanovg_fill(g_image_buf, &canvas_layer, &all, lv_color_hex(0xff0000));
    lv_canvas_finish_layer(lv_obj_get_child(lv_screen_active(), 0), &canvas_layer);
    lv_obj_clean(lv_screen_active());

    g_buf = create_layer_buf(LV_COLOR_FORMAT_ARGB8888);
    lv_draw_buf_clear(g_buf, NULL);
    lv_area_t area = {2, 1, 5, 2};
    nanovg_draw_image(g_buf, g_image_buf, &area);

    assert_color_in(g_buf, &area, lv_color_hex(0xff0000));
#endif
}

void test_draw_buf_nanovg_draws_a_semi_transparent_image_like_an_imported_one(void)
{
#if LV_USE_DRAW_NANOVG
    /* The same straight-alpha pixels, once in CPU memory the image cache uploads and once in an image buffer
     * with an FBO, must blend the same */
    import_image(4, 2, lv_color_hex(0xff0000), LV_OPA_50);
    g_image_buf = create_image_buf(4, 2, LV_COLOR_FORMAT_ARGB8888);
    fill_color(g_image_buf, lv_color_hex(0xff0000), LV_OPA_50);

    lv_area_t area = {2, 1, 5, 2};
    g_buf = create_layer_buf(LV_COLOR_FORMAT_ARGB8888);
    lv_draw_buf_clear(g_buf, NULL);
    nanovg_draw_image(g_buf, g_image, &area);
    g_buf2 = create_layer_buf(LV_COLOR_FORMAT_ARGB8888);
    lv_draw_buf_clear(g_buf2, NULL);
    nanovg_draw_image(g_buf2, g_image_buf, &area);

    lv_draw_buf_mapping_t imported;
    lv_draw_buf_mapping_t gpu;
    TEST_ASSERT_EQUAL(LV_RESULT_OK, lv_draw_buf_map(g_buf, NULL, LV_DRAW_BUF_ACCESS_READ, &imported));
    TEST_ASSERT_EQUAL(LV_RESULT_OK, lv_draw_buf_map(g_buf2, NULL, LV_DRAW_BUF_ACCESS_READ, &gpu));
    for(int32_t y = 0; y < BUF_H; y++) {
        for(int32_t x = 0; x < BUF_W; x++) {
            assert_px_near(mapping_px(&imported, x, y), mapping_px(&gpu, x, y), x, y);
        }
    }
    lv_draw_buf_unmap(&gpu);
    lv_draw_buf_unmap(&imported);
#endif
}

/* The caller's memory stays the CPU copy of an imported buffer: a mapping gives the caller's pointer */
void test_draw_buf_nanovg_import_wraps_the_cpu_memory(void)
{
#if LV_USE_DRAW_NANOVG
    uint8_t * pixels = import_image(4, 2, lv_color_hex(0x0000ff), LV_OPA_COVER);

    lv_draw_buf_mapping_t mapping;
    TEST_ASSERT_EQUAL(LV_RESULT_OK, lv_draw_buf_map(g_image, NULL, LV_DRAW_BUF_ACCESS_READ, &mapping));
    TEST_ASSERT_EQUAL_PTR(pixels, mapping.data);
    lv_draw_buf_unmap(&mapping);
#endif
}

void test_draw_buf_nanovg_draws_an_imported_cpu_image(void)
{
#if LV_USE_DRAW_NANOVG
    import_image(4, 2, lv_color_hex(0x0000ff), LV_OPA_COVER);
    g_buf = create_layer_buf(LV_COLOR_FORMAT_ARGB8888);
    lv_draw_buf_clear(g_buf, NULL);

    lv_area_t area = {2, 1, 5, 2};
    nanovg_draw_image(g_buf, g_image, &area);

    assert_color_in(g_buf, &area, lv_color_hex(0x0000ff));
#endif
}

void test_draw_buf_nanovg_draws_an_image_again_after_the_cpu_changed_it(void)
{
#if LV_USE_DRAW_NANOVG
    import_image(4, 2, lv_color_hex(0x0000ff), LV_OPA_COVER);
    g_buf = create_layer_buf(LV_COLOR_FORMAT_ARGB8888);
    lv_draw_buf_clear(g_buf, NULL);
    lv_area_t area = {2, 1, 5, 2};
    nanovg_draw_image(g_buf, g_image, &area);

    /* The cached texture is out of date once the CPU wrote the image through a mapping */
    lv_draw_buf_mapping_t mapping;
    TEST_ASSERT_EQUAL(LV_RESULT_OK, lv_draw_buf_map(g_image, NULL, LV_DRAW_BUF_ACCESS_WRITE, &mapping));
    for(int32_t y = 0; y < 2; y++) {
        lv_color32_t * row = (lv_color32_t *)(mapping.data + y * mapping.stride);
        for(int32_t x = 0; x < 4; x++) row[x] = lv_color_to_32(lv_color_hex(0xff0000), LV_OPA_COVER);
    }
    lv_draw_buf_unmap(&mapping);

    lv_draw_buf_clear(g_buf, NULL);
    nanovg_draw_image(g_buf, g_image, &area);

    assert_color_in(g_buf, &area, lv_color_hex(0xff0000));
#endif
}

void test_draw_buf_nanovg_nanovg_premultiplies_a_layer_the_cpu_wrote_before_drawing(void)
{
#if LV_USE_DRAW_NANOVG
    g_buf = create_layer_buf(LV_COLOR_FORMAT_ARGB8888);
    assert_nanovg_premultiplies_what_the_cpu_wrote(g_buf, false);
#endif
}

void test_draw_buf_nanovg_nanovg_premultiplies_an_image_the_cpu_wrote_before_drawing(void)
{
#if LV_USE_DRAW_NANOVG
    g_image_buf = create_image_buf(BUF_W, BUF_H, LV_COLOR_FORMAT_ARGB8888);
    assert_nanovg_premultiplies_what_the_cpu_wrote(g_image_buf, false);
#endif
}

void test_draw_buf_nanovg_a_read_mapping_keeps_the_pending_premultiplication(void)
{
#if LV_USE_DRAW_NANOVG
    g_image_buf = create_image_buf(BUF_W, BUF_H, LV_COLOR_FORMAT_ARGB8888);
    assert_nanovg_premultiplies_what_the_cpu_wrote(g_image_buf, true);
#endif
}

void test_draw_buf_nanovg_draws_an_image_flagged_premultiplied_once(void)
{
#if LV_USE_DRAW_NANOVG
    assert_premultiplied_image_drawn_once(LV_COLOR_FORMAT_ARGB8888, LV_IMAGE_FLAGS_PREMULTIPLIED);
#endif
}

void test_draw_buf_nanovg_draws_a_premultiplied_format_image_once(void)
{
#if LV_USE_DRAW_NANOVG
    assert_premultiplied_image_drawn_once(LV_COLOR_FORMAT_ARGB8888_PREMULTIPLIED, 0);
#endif
}

void test_draw_buf_nanovg_premultiply_an_image_the_cpu_wrote(void)
{
#if LV_USE_DRAW_NANOVG
    /* What the image decoder does with a straight-alpha image it decoded */
    g_image_buf = create_image_buf(4, 2, LV_COLOR_FORMAT_ARGB8888);
    fill_color(g_image_buf, lv_color_hex(0xff0000), LV_OPA_50);
    TEST_ASSERT_EQUAL(LV_RESULT_OK, lv_draw_buf_premultiply(g_image_buf));
    TEST_ASSERT_TRUE(lv_draw_buf_has_flag(g_image_buf, LV_IMAGE_FLAGS_PREMULTIPLIED));

    uint8_t expected[4];
    premultiplied_bytes(lv_color_hex(0xff0000), LV_OPA_50, expected);
    lv_draw_buf_mapping_t mapping;
    TEST_ASSERT_EQUAL(LV_RESULT_OK, lv_draw_buf_map(g_image_buf, NULL, LV_DRAW_BUF_ACCESS_READ, &mapping));
    for(int32_t y = 0; y < 2; y++) {
        for(int32_t x = 0; x < 4; x++) assert_px_near(expected, mapping_px(&mapping, x, y), x, y);
    }
    lv_draw_buf_unmap(&mapping);
#endif
}

void test_draw_buf_nanovg_draws_an_image_premultiplied_after_the_cpu_wrote_it(void)
{
#if LV_USE_DRAW_NANOVG
    g_image_buf = create_image_buf(4, 2, LV_COLOR_FORMAT_ARGB8888);
    fill_color(g_image_buf, lv_color_hex(0x0000ff), LV_OPA_COVER);
    TEST_ASSERT_EQUAL(LV_RESULT_OK, lv_draw_buf_premultiply(g_image_buf));
    g_buf = create_layer_buf(LV_COLOR_FORMAT_ARGB8888);
    lv_draw_buf_clear(g_buf, NULL);

    lv_area_t area = {2, 1, 5, 2};
    nanovg_draw_image(g_buf, g_image_buf, &area);

    assert_color_in(g_buf, &area, lv_color_hex(0x0000ff));
#endif
}

/* Imported memory gets an FBO, so NanoVG can draw into it (`lv_canvas_set_buffer`, `lv_display_set_buffers`) */
void test_draw_buf_nanovg_import_has_an_fbo(void)
{
#if LV_USE_DRAW_NANOVG
    import_image(BUF_W, BUF_H, lv_color_hex(0x0000ff), LV_OPA_COVER);
    TEST_ASSERT_NOT_NULL(lv_draw_nanovg_buf_get_fbo(g_image));
#endif
}

/* NanoVG draws over what the caller's memory held at import, and a mapping shows both in the caller's memory */
void test_draw_buf_nanovg_draws_into_an_imported_buffer(void)
{
#if LV_USE_DRAW_NANOVG
    uint8_t * pixels = import_image(BUF_W, BUF_H, lv_color_hex(0x0000ff), LV_OPA_COVER);

    lv_layer_t layer;
    lv_area_t area = {1, 0, 4, 1};
    nanovg_fill(g_image, &layer, &area, lv_color_hex(0x00ff00));
    lv_canvas_finish_layer(lv_obj_get_child(lv_screen_active(), 0), &layer);

    lv_draw_buf_mapping_t mapping;
    TEST_ASSERT_EQUAL(LV_RESULT_OK, lv_draw_buf_map(g_image, NULL, LV_DRAW_BUF_ACCESS_READ, &mapping));
    TEST_ASSERT_EQUAL_PTR(pixels, mapping.data);
    assert_two_colors(&mapping, &area, lv_color_hex(0x00ff00), lv_color_hex(0x0000ff));
    lv_draw_buf_unmap(&mapping);
#endif
}

/* A READ mapping taken while the layer is still open waits for the queued draw */
void test_draw_buf_nanovg_map_shows_what_nanovg_drew_into_an_imported_buffer(void)
{
#if LV_USE_DRAW_NANOVG
    import_image(BUF_W, BUF_H, lv_color_hex(0x0000ff), LV_OPA_COVER);

    lv_layer_t layer;
    lv_area_t area = {1, 0, 4, 1};
    nanovg_fill(g_image, &layer, &area, lv_color_hex(0xff0000));

    lv_draw_buf_mapping_t mapping;
    TEST_ASSERT_EQUAL(LV_RESULT_OK, lv_draw_buf_map(g_image, NULL, LV_DRAW_BUF_ACCESS_READ, &mapping));
    assert_two_colors(&mapping, &area, lv_color_hex(0xff0000), lv_color_hex(0x0000ff));
    lv_draw_buf_unmap(&mapping);

    lv_canvas_finish_layer(lv_obj_get_child(lv_screen_active(), 0), &layer);
#endif
}

/* What the CPU writes through a mapping is what NanoVG draws over */
void test_draw_buf_nanovg_draws_over_what_the_cpu_wrote_into_an_imported_buffer(void)
{
#if LV_USE_DRAW_NANOVG
    import_image(BUF_W, BUF_H, lv_color_hex(0x0000ff), LV_OPA_COVER);
    fill_color(g_image, lv_color_hex(0xffff00), LV_OPA_COVER);

    lv_layer_t layer;
    lv_area_t area = {6, 2, 8, 3};
    nanovg_fill(g_image, &layer, &area, lv_color_hex(0x00ff00));
    lv_canvas_finish_layer(lv_obj_get_child(lv_screen_active(), 0), &layer);

    lv_draw_buf_mapping_t mapping;
    TEST_ASSERT_EQUAL(LV_RESULT_OK, lv_draw_buf_map(g_image, NULL, LV_DRAW_BUF_ACCESS_READ, &mapping));
    assert_two_colors(&mapping, &area, lv_color_hex(0x00ff00), lv_color_hex(0xffff00));
    lv_draw_buf_unmap(&mapping);
#endif
}

/* A write to an area of an imported buffer keeps what NanoVG drew in the rest */
void test_draw_buf_nanovg_cpu_write_to_an_area_keeps_what_nanovg_drew(void)
{
#if LV_USE_DRAW_NANOVG
    import_image(BUF_W, BUF_H, lv_color_hex(0x0000ff), LV_OPA_COVER);

    lv_layer_t layer;
    lv_area_t all = {0, 0, BUF_W - 1, BUF_H - 1};
    nanovg_fill(g_image, &layer, &all, lv_color_hex(0x00ff00));
    lv_canvas_finish_layer(lv_obj_get_child(lv_screen_active(), 0), &layer);

    lv_area_t area = {2, 1, 3, 2};
    const lv_color32_t red = lv_color_to_32(lv_color_hex(0xff0000), LV_OPA_COVER);
    lv_draw_buf_mapping_t mapping;
    TEST_ASSERT_EQUAL(LV_RESULT_OK, lv_draw_buf_map(g_image, &area, LV_DRAW_BUF_ACCESS_WRITE, &mapping));
    for(int32_t y = 0; y < lv_area_get_height(&area); y++) {
        lv_color32_t * row = (lv_color32_t *)(mapping.data + y * mapping.stride);
        for(int32_t x = 0; x < lv_area_get_width(&area); x++) row[x] = red;
    }
    lv_draw_buf_unmap(&mapping);

    TEST_ASSERT_EQUAL(LV_RESULT_OK, lv_draw_buf_map(g_image, NULL, LV_DRAW_BUF_ACCESS_READ, &mapping));
    assert_two_colors(&mapping, &area, lv_color_hex(0xff0000), lv_color_hex(0x00ff00));
    lv_draw_buf_unmap(&mapping);
#endif
}

/* An imported buffer NanoVG drew into can be drawn as an image */
void test_draw_buf_nanovg_draws_an_imported_buffer_it_drew_into(void)
{
#if LV_USE_DRAW_NANOVG
    import_image(4, 2, lv_color_hex(0x0000ff), LV_OPA_COVER);
    lv_layer_t layer;
    lv_area_t src_all = {0, 0, 3, 1};
    nanovg_fill(g_image, &layer, &src_all, lv_color_hex(0xff0000));
    lv_canvas_finish_layer(lv_obj_get_child(lv_screen_active(), 0), &layer);
    lv_obj_clean(lv_screen_active());

    g_buf = create_layer_buf(LV_COLOR_FORMAT_ARGB8888);
    lv_draw_buf_clear(g_buf, NULL);
    lv_area_t area = {2, 1, 5, 2};
    nanovg_draw_image(g_buf, g_image, &area);

    assert_color_in(g_buf, &area, lv_color_hex(0xff0000));
#endif
}

/* The case of `lv_canvas_set_buffer`: a canvas on the caller's memory shows what was drawn on it */
void test_draw_buf_nanovg_canvas_on_the_callers_memory(void)
{
#if LV_USE_DRAW_NANOVG
    const uint32_t mem_size = LV_CANVAS_BUF_SIZE(BUF_W, BUF_H, 32, LV_DRAW_BUF_STRIDE_ALIGN);
    g_image_mem = lv_malloc_zeroed(mem_size);
    TEST_ASSERT_NOT_NULL(g_image_mem);

    lv_obj_t * canvas = lv_canvas_create(lv_screen_active());
    TEST_ASSERT_EQUAL(LV_RESULT_OK, lv_canvas_set_buffer(canvas, g_image_mem, mem_size, BUF_W, BUF_H,
                                                         LV_COLOR_FORMAT_ARGB8888));
    lv_canvas_fill_bg(canvas, lv_color_hex(0x0000ff), LV_OPA_COVER);

    lv_layer_t layer;
    lv_canvas_init_layer(canvas, &layer);
    lv_draw_fill_dsc_t dsc;
    lv_draw_fill_dsc_init(&dsc);
    dsc.color = lv_color_hex(0x00ff00);
    dsc.opa = LV_OPA_COVER;
    lv_area_t area = {1, 1, 3, 2};
    lv_draw_fill(&layer, &dsc, &area);
    lv_canvas_finish_layer(canvas, &layer);

    lv_draw_buf_t * buf = lv_canvas_get_draw_buf(canvas);
    lv_draw_buf_mapping_t mapping;
    TEST_ASSERT_EQUAL(LV_RESULT_OK, lv_draw_buf_map(buf, NULL, LV_DRAW_BUF_ACCESS_READ, &mapping));
    /* The mapping is the caller's memory, after the canvas' alignment */
    TEST_ASSERT_TRUE(mapping.data >= (uint8_t *)g_image_mem && mapping.data < (uint8_t *)g_image_mem + mem_size);
    assert_two_colors(&mapping, &area, lv_color_hex(0x00ff00), lv_color_hex(0x0000ff));
    lv_draw_buf_unmap(&mapping);
#endif
}

/* Destroying an imported buffer NanoVG drew into frees its GPU side and leaves the caller's memory to the caller
 * (the leak check and ASan catch both) */
void test_draw_buf_nanovg_destroy_an_imported_buffer_it_drew_into(void)
{
#if LV_USE_DRAW_NANOVG
    uint8_t * pixels = import_image(BUF_W, BUF_H, lv_color_hex(0x0000ff), LV_OPA_COVER);
    lv_layer_t layer;
    lv_area_t area = {0, 0, 3, 3};
    nanovg_fill(g_image, &layer, &area, lv_color_hex(0x00ff00));
    lv_canvas_finish_layer(lv_obj_get_child(lv_screen_active(), 0), &layer);
    lv_obj_clean(lv_screen_active());
    lv_draw_buf_destroy(g_image);
    g_image = NULL;

    /* The caller's memory is still the caller's */
    lv_memset(pixels, 0x22, BUF_W * 4);
#endif
}

/* A writable A8 import has an FBO because it can be a draw target */
void test_draw_buf_nanovg_writable_a8_import_has_an_fbo(void)
{
#if LV_USE_DRAW_NANOVG
    import_a8(LV_DRAW_BUF_IMPORT_FLAG_NONE);
    TEST_ASSERT_NOT_NULL(lv_draw_nanovg_buf_get_fbo(g_image));
#endif
}

/* A read-only A8 import is in CPU memory because it is only an image */
void test_draw_buf_nanovg_read_only_a8_import_is_cpu_memory(void)
{
#if LV_USE_DRAW_NANOVG
    import_a8(LV_DRAW_BUF_IMPORT_FLAG_READ_ONLY);
    TEST_ASSERT_NULL(lv_draw_nanovg_buf_get_fbo(g_image));
#endif
}

#endif
