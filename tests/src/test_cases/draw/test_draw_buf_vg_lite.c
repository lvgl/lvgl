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

static lv_draw_buf_t * g_buf;

void setUp(void)
{
#if !LV_USE_DRAW_VG_LITE
    TEST_IGNORE_MESSAGE("needs the VG-Lite unit");
#endif
}

void tearDown(void)
{
    lv_draw_buf_destroy(g_buf);
    g_buf = NULL;
}

#if LV_USE_DRAW_VG_LITE

static lv_draw_vg_lite_unit_t * vg_lite_unit(void)
{
    lv_draw_unit_t * main_unit = LV_GLOBAL_DEFAULT()->draw_info.unit_head;
    TEST_ASSERT_EQUAL_STRING("VG_LITE", main_unit->name);
    return (lv_draw_vg_lite_unit_t *)main_unit;
}

static uint32_t vg_lite_stride(uint32_t w, lv_color_format_t cf)
{
    vg_lite_buffer_format_t fmt;
    TEST_ASSERT_TRUE(lv_vg_lite_try_vg_fmt(cf, &fmt));
    return lv_vg_lite_width_to_stride(w, fmt);
}

/* Sets every byte of the buffer, the alpha plane of RGB565A8 included, to `value` */
static void fill(lv_draw_buf_t * buf, uint8_t value)
{
    lv_draw_buf_mapping_t mapping;
    TEST_ASSERT_EQUAL(LV_RESULT_OK, lv_draw_buf_map(buf, NULL, LV_DRAW_BUF_ACCESS_WRITE, &mapping));
    for(uint32_t y = 0; y < buf->header.h; y++) {
        lv_memset(mapping.data + y * mapping.stride, value, mapping.stride);
        if(mapping.alpha) lv_memset(mapping.alpha + y * (mapping.stride / 2), value, mapping.stride / 2);
    }
    lv_draw_buf_unmap(&mapping);
}

/* Asserts that the bytes of each pixel inside `area` are 0 and those outside are `outside` */
static void assert_cleared(lv_draw_buf_t * buf, const lv_area_t * area, uint8_t outside)
{
    const uint32_t bpp = lv_color_format_get_bpp(buf->header.cf);
    lv_draw_buf_mapping_t mapping;
    TEST_ASSERT_EQUAL(LV_RESULT_OK, lv_draw_buf_map(buf, NULL, LV_DRAW_BUF_ACCESS_READ, &mapping));
    for(int32_t y = 0; y < (int32_t)buf->header.h; y++) {
        for(int32_t x = 0; x < (int32_t)buf->header.w; x++) {
            const bool inside = x >= area->x1 && x <= area->x2 && y >= area->y1 && y <= area->y2;
            const uint8_t expected = inside ? 0 : outside;
            const uint8_t * px = mapping.data + y * mapping.stride + x * bpp / 8;
            for(uint32_t i = 0; i < bpp / 8; i++) {
                TEST_ASSERT_EQUAL_HEX8_MESSAGE(expected, px[i], "pixel");
            }
            if(mapping.alpha) {
                TEST_ASSERT_EQUAL_HEX8_MESSAGE(expected, mapping.alpha[y * (mapping.stride / 2) + x], "alpha");
            }
        }
    }
    lv_draw_buf_unmap(&mapping);
}

static void assert_clears_part_of(lv_color_format_t cf)
{
    g_buf = lv_draw_buf_create_image(display_ifc(), 10, 4, cf);
    TEST_ASSERT_NOT_NULL(g_buf);
    fill(g_buf, 0xff);

    lv_area_t area = {2, 1, 5, 2};
    lv_draw_buf_clear(g_buf, &area);

    assert_cleared(g_buf, &area, 0xff);
}

#endif /*LV_USE_DRAW_VG_LITE*/

void test_draw_buf_vg_lite_interface_is_the_displays_interface(void)
{
#if LV_USE_DRAW_VG_LITE
    lv_draw_vg_lite_unit_t * u = vg_lite_unit();
    TEST_ASSERT_EQUAL_PTR(&u->buf_ifc, u->base_unit.buf_ifc);
    TEST_ASSERT_EQUAL_PTR(&u->buf_ifc, display_ifc());
#endif
}

void test_draw_buf_vg_lite_buffers_have_vg_lite_stride(void)
{
#if LV_USE_DRAW_VG_LITE
    /* RGB565 at 10 px: VG-Lite's stride differs from the CPU renderer's in the test configurations */
    TEST_ASSERT_NOT_EQUAL(LV_DRAW_BUF_STRIDE(10, LV_COLOR_FORMAT_RGB565), vg_lite_stride(10, LV_COLOR_FORMAT_RGB565));

    g_buf = lv_draw_buf_create_image(display_ifc(), 10, 4, LV_COLOR_FORMAT_RGB565);
    TEST_ASSERT_NOT_NULL(g_buf);
    TEST_ASSERT_EQUAL_UINT32(vg_lite_stride(10, LV_COLOR_FORMAT_RGB565), g_buf->header.stride);
#endif
}

void test_draw_buf_vg_lite_map_finishes_the_queued_work(void)
{
#if LV_USE_DRAW_VG_LITE
    g_buf = lv_draw_buf_create_image(display_ifc(), 10, 4, LV_COLOR_FORMAT_RGB565);
    TEST_ASSERT_NOT_NULL(g_buf);
    lv_draw_vg_lite_unit_t * u = vg_lite_unit();
    u->flush_count = 1; /* As if a draw were queued; lv_vg_lite_finish() resets it */

    lv_draw_buf_mapping_t mapping;
    TEST_ASSERT_EQUAL(LV_RESULT_OK, lv_draw_buf_map(g_buf, NULL, LV_DRAW_BUF_ACCESS_READ, &mapping));
    lv_draw_buf_unmap(&mapping);

    TEST_ASSERT_EQUAL_UINT16(0, u->flush_count);
#endif
}

void test_draw_buf_vg_lite_clear_clears_only_the_area(void)
{
#if LV_USE_DRAW_VG_LITE
    assert_clears_part_of(LV_COLOR_FORMAT_ARGB8888);
#endif
}

void test_draw_buf_vg_lite_clear_clears_the_whole_area_whatever_the_scissor(void)
{
#if LV_USE_DRAW_VG_LITE
    g_buf = lv_draw_buf_create_image(display_ifc(), 10, 4, LV_COLOR_FORMAT_ARGB8888);
    TEST_ASSERT_NOT_NULL(g_buf);
    fill(g_buf, 0xff);

    /* As a layer's scissor while drawing, in other coordinates than the buffer's */
    lv_area_t scissor = {0, 0, 1, 1};
    lv_vg_lite_set_scissor_area(vg_lite_unit(), &scissor);

    lv_draw_buf_clear(g_buf, NULL);

    lv_area_t all = {0, 0, 9, 3};
    assert_cleared(g_buf, &all, 0xff);
#endif
}

void test_draw_buf_vg_lite_clear_keeps_the_scissor(void)
{
#if LV_USE_DRAW_VG_LITE
    g_buf = lv_draw_buf_create_image(display_ifc(), 10, 4, LV_COLOR_FORMAT_ARGB8888);
    TEST_ASSERT_NOT_NULL(g_buf);

    /* Draws after the clear (e.g. the blur's) restore this scissor */
    lv_draw_vg_lite_unit_t * u = vg_lite_unit();
    lv_area_t scissor = {3, 2, 40, 30};
    lv_vg_lite_set_scissor_area(u, &scissor);

    lv_draw_buf_clear(g_buf, NULL);

    TEST_ASSERT_TRUE(lv_area_is_equal(&scissor, &u->current_scissor_area));

    /* Done with the clear before tearDown frees the buffer */
    lv_draw_buf_mapping_t mapping;
    TEST_ASSERT_EQUAL(LV_RESULT_OK, lv_draw_buf_map(g_buf, NULL, LV_DRAW_BUF_ACCESS_READ, &mapping));
    lv_draw_buf_unmap(&mapping);
#endif
}

void test_draw_buf_vg_lite_destroy_waits_for_a_queued_clear(void)
{
#if LV_USE_DRAW_VG_LITE
    lv_draw_buf_t * buf = lv_draw_buf_create_image(display_ifc(), 10, 4,
                                                   LV_COLOR_FORMAT_ARGB8888);
    TEST_ASSERT_NOT_NULL(buf);
    lv_draw_buf_clear(buf, NULL);
    lv_draw_buf_destroy(buf);

    /* Mapping another buffer finishes the queued work: ASan reports a write into the freed buffer if destroy
     * didn't wait for it */
    g_buf = lv_draw_buf_create_image(display_ifc(), 10, 4, LV_COLOR_FORMAT_ARGB8888);
    TEST_ASSERT_NOT_NULL(g_buf);
    lv_draw_buf_mapping_t mapping;
    TEST_ASSERT_EQUAL(LV_RESULT_OK, lv_draw_buf_map(g_buf, NULL, LV_DRAW_BUF_ACCESS_READ, &mapping));
    lv_draw_buf_unmap(&mapping);
#endif
}

void test_draw_buf_vg_lite_clear_clears_the_alpha_plane_of_rgb565a8(void)
{
#if LV_USE_DRAW_VG_LITE
    assert_clears_part_of(LV_COLOR_FORMAT_RGB565A8);
#endif
}

void test_draw_buf_vg_lite_clear_clears_a_format_vg_lite_does_not_draw(void)
{
#if LV_USE_DRAW_VG_LITE
    vg_lite_buffer_format_t fmt;
    TEST_ASSERT_FALSE(lv_vg_lite_try_vg_fmt(LV_COLOR_FORMAT_AL88, &fmt));
    assert_clears_part_of(LV_COLOR_FORMAT_AL88);
#endif
}

void test_draw_buf_vg_lite_clear_keeps_the_palette_of_an_indexed_format(void)
{
#if LV_USE_DRAW_VG_LITE
    g_buf = lv_draw_buf_create_image(display_ifc(), 10, 4, LV_COLOR_FORMAT_I8);
    TEST_ASSERT_NOT_NULL(g_buf);
    fill(g_buf, 0xff);
    lv_draw_buf_set_palette(g_buf, 0, lv_color32_make(0x10, 0x20, 0x30, 0x40));

    lv_draw_buf_clear(g_buf, NULL);

    lv_draw_buf_mapping_t mapping;
    TEST_ASSERT_EQUAL(LV_RESULT_OK, lv_draw_buf_map(g_buf, NULL, LV_DRAW_BUF_ACCESS_READ, &mapping));
    lv_color32_t palette0 = mapping.palette[0];
    for(uint32_t y = 0; y < 4; y++) {
        for(uint32_t x = 0; x < 10; x++) {
            TEST_ASSERT_EQUAL_HEX8(0, mapping.data[y * mapping.stride + x]);
        }
    }
    lv_draw_buf_unmap(&mapping);
    TEST_ASSERT_EQUAL_HEX8(0x10, palette0.red);
    TEST_ASSERT_EQUAL_HEX8(0x20, palette0.green);
    TEST_ASSERT_EQUAL_HEX8(0x30, palette0.blue);
    TEST_ASSERT_EQUAL_HEX8(0x40, palette0.alpha);
#endif
}

#endif
