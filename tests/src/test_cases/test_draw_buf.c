#if LV_BUILD_TEST
#include "../lvgl.h"
#include "../../lvgl_private.h"

#include "unity/unity.h"


/*Draw buffer handlers that record the cache operations*/
static lv_draw_buf_handlers_t g_handlers;
static lv_draw_buf_t * g_buf;
static lv_draw_buf_t * g_purpose_bufs[4];   /*Image, glyph, layer, display*/
static uint32_t g_invalidate_count;
static uint32_t g_flush_count;
static lv_area_t g_invalidate_area;
static lv_area_t g_flush_area;

static void record_invalidate_cb(const lv_draw_buf_t * draw_buf, const lv_area_t * area)
{
    LV_UNUSED(draw_buf);
    g_invalidate_count++;
    g_invalidate_area = *area;
}

static void record_flush_cb(const lv_draw_buf_t * draw_buf, const lv_area_t * area)
{
    LV_UNUSED(draw_buf);
    g_flush_count++;
    g_flush_area = *area;
}

static lv_draw_buf_t * create_recording_buf(uint32_t w, uint32_t h, lv_color_format_t cf)
{
    lv_draw_buf_init_with_default_handlers(&g_handlers);
    g_handlers.invalidate_cache_cb = record_invalidate_cb;
    g_handlers.flush_cache_cb = record_flush_cb;
    g_buf = lv_draw_buf_create_ex(&g_handlers, w, h, cf, LV_STRIDE_AUTO);
    TEST_ASSERT_NOT_NULL(g_buf);
    return g_buf;
}

/*An interface that records its calls in order: 'F' finish, 'M' map, 'U' unmap*/
static char g_calls[8];
static uint32_t g_call_count;
static lv_result_t g_map_result;
static const lv_draw_buf_interface_t * g_map_ifc;
static lv_area_t g_map_area;
static lv_draw_buf_access_t g_map_access;
static lv_draw_buf_access_t g_finish_access;

static void record_call(char c)
{
    if(g_call_count < sizeof(g_calls) - 1) g_calls[g_call_count++] = c;
}

static lv_result_t record_map_cb(const lv_draw_buf_interface_t * ifc, lv_draw_buf_t * buf, const lv_area_t * area,
                                 lv_draw_buf_access_t access, lv_draw_buf_mapping_t * mapping)
{
    record_call('M');
    g_map_ifc = ifc;
    g_map_area = *area;
    g_map_access = access;
    if(g_map_result != LV_RESULT_OK) return g_map_result;
    mapping->data = lv_draw_buf_goto_xy(buf, area->x1, area->y1);
    mapping->stride = buf->header.stride;
    return LV_RESULT_OK;
}

static void record_unmap_cb(const lv_draw_buf_interface_t * ifc, lv_draw_buf_mapping_t * mapping)
{
    LV_UNUSED(ifc);
    LV_UNUSED(mapping);
    record_call('U');
}

static void record_finish_cb(const lv_draw_buf_interface_t * ifc, lv_draw_buf_t * buf, lv_draw_buf_access_t access)
{
    LV_UNUSED(ifc);
    LV_UNUSED(buf);
    record_call('F');
    g_finish_access = access;
}

/*The recording interface is put on buffers the handlers allocated, so the handlers free them*/
static void free_with_handlers_cb(const lv_draw_buf_interface_t * ifc, lv_draw_buf_t * buf)
{
    LV_UNUSED(ifc);
    lv_draw_buf_handlers_interface.free_cb(&lv_draw_buf_handlers_interface, buf);
}

static const lv_draw_buf_interface_t g_recording_ifc = {
    .map_cb = record_map_cb,
    .unmap_cb = record_unmap_cb,
    .finish_cb = record_finish_cb,
    .free_cb = free_with_handlers_cb,
};

static lv_draw_buf_t * create_recording_ifc_buf(void)
{
    lv_draw_buf_t * buf = create_recording_buf(40, 30, LV_COLOR_FORMAT_ARGB8888);
    buf->ifc = &g_recording_ifc;
    return buf;
}

/*An interface that only allocates layers, and records allocations and frees*/
static const lv_draw_buf_interface_t * g_alloc_ifc_arg;
static uint32_t g_alloc_w;
static uint32_t g_alloc_h;
static lv_color_format_t g_alloc_cf;
static uint32_t g_free_count;
static lv_draw_buf_t * g_freed_buf;

static lv_draw_buf_t * record_alloc_layer_cb(const lv_draw_buf_interface_t * ifc, uint32_t w, uint32_t h,
                                             lv_color_format_t cf)
{
    g_alloc_ifc_arg = ifc;
    g_alloc_w = w;
    g_alloc_h = h;
    g_alloc_cf = cf;
    lv_draw_buf_t * buf = lv_draw_buf_create(w, h, cf, LV_STRIDE_AUTO);
    if(buf) buf->ifc = ifc;
    return buf;
}

static void record_free_cb(const lv_draw_buf_interface_t * ifc, lv_draw_buf_t * buf)
{
    LV_UNUSED(ifc);
    g_free_count++;
    g_freed_buf = buf;
    lv_draw_buf_handlers_interface.free_cb(&lv_draw_buf_handlers_interface, buf);
}

static const lv_draw_buf_interface_t g_alloc_ifc = {
    .alloc_layer_cb = record_alloc_layer_cb,
    .free_cb = record_free_cb,
    .map_cb = record_map_cb,
    .unmap_cb = record_unmap_cb,
};

static lv_result_t cpu_map_cb(const lv_draw_buf_interface_t * ifc, lv_draw_buf_t * buf, const lv_area_t * area,
                              lv_draw_buf_access_t access, lv_draw_buf_mapping_t * mapping);

/*An interface that imports like a GPU: rows padded to 16 pixels, start aligned to 64 bytes.
 *It records the import and wraps the memory through the CPU interface*/
#define IMPORT_ALIGN 64
static uint8_t g_import_mem[4096 + IMPORT_ALIGN];
static uint32_t g_import_count;
static void * g_import_data;
static uint32_t g_import_data_size;
static uint32_t g_import_w;
static uint32_t g_import_h;
static lv_color_format_t g_import_cf;
static uint32_t g_import_stride;
static lv_draw_buf_import_flag_t g_import_flags;
static bool g_freed_imported;

/*Heap memory a test imports, freed in tearDown after `g_buf`*/
static uint8_t * g_heap_mem;

static uint32_t import_stride_16px_cb(const lv_draw_buf_interface_t * ifc, uint32_t w, lv_color_format_t cf)
{
    LV_UNUSED(ifc);
    return (LV_ROUND_UP(w, 16) * lv_color_format_get_bpp(cf) + 7) >> 3;
}

static lv_draw_buf_t * record_import_cb(const lv_draw_buf_interface_t * ifc, void * data, uint32_t data_size,
                                        uint32_t w, uint32_t h, lv_color_format_t cf, uint32_t stride,
                                        lv_draw_buf_import_flag_t flags)
{
    LV_UNUSED(ifc);
    g_import_count++;
    g_import_data = data;
    g_import_data_size = data_size;
    g_import_w = w;
    g_import_h = h;
    g_import_cf = cf;
    g_import_stride = stride;
    g_import_flags = flags;
    return lv_draw_buf_cpu_interface.import_cb(&lv_draw_buf_cpu_interface, data, data_size, w, h, cf, stride, flags);
}

static void record_import_free_cb(const lv_draw_buf_interface_t * ifc, lv_draw_buf_t * buf)
{
    LV_UNUSED(ifc);
    g_free_count++;
    g_freed_buf = buf;
    g_freed_imported = buf->imported;
    lv_draw_buf_cpu_interface.free_cb(&lv_draw_buf_cpu_interface, buf);
}

static const lv_draw_buf_interface_t g_import_ifc = {
    .import_cb = record_import_cb,
    .stride_cb = import_stride_16px_cb,
    .align = IMPORT_ALIGN,
    .free_cb = record_import_free_cb,
    .map_cb = record_map_cb,
    .unmap_cb = record_unmap_cb,
};

/*The import interface plus an unaligned import that records its call. It wraps the memory through the CPU
 *interface's import_cb (which doesn't check the layout), or copies it into a created buffer when
 *`g_unaligned_copies` is set, or refuses when `g_unaligned_refuses` is set*/
static uint32_t g_unaligned_count;
static void * g_unaligned_data;
static uint32_t g_unaligned_data_size;
static uint32_t g_unaligned_w;
static uint32_t g_unaligned_h;
static lv_color_format_t g_unaligned_cf;
static uint32_t g_unaligned_stride;
static lv_draw_buf_import_flag_t g_unaligned_flags;
static bool g_unaligned_copies;
static bool g_unaligned_refuses;

static lv_draw_buf_t * record_import_unaligned_cb(const lv_draw_buf_interface_t * ifc, void * data,
                                                  uint32_t data_size, uint32_t w, uint32_t h, lv_color_format_t cf,
                                                  uint32_t stride, lv_draw_buf_import_flag_t flags)
{
    LV_UNUSED(ifc);
    g_unaligned_count++;
    g_unaligned_data = data;
    g_unaligned_data_size = data_size;
    g_unaligned_w = w;
    g_unaligned_h = h;
    g_unaligned_cf = cf;
    g_unaligned_stride = stride;
    g_unaligned_flags = flags;
    if(g_unaligned_refuses) return NULL;

    if(g_unaligned_copies) {
        lv_draw_buf_t * copy = lv_draw_buf_cpu_interface.alloc_image_cb(&lv_draw_buf_cpu_interface, w, h, cf);
        TEST_ASSERT_NOT_NULL(copy);
        for(uint32_t y = 0; y < h; y++) {
            lv_memcpy(copy->data + y * copy->header.stride, (uint8_t *)data + y * stride, stride);
        }
        return copy;
    }

    lv_draw_buf_t * buf = lv_draw_buf_cpu_interface.import_cb(&lv_draw_buf_cpu_interface, data, data_size, w, h, cf,
                                                              stride, flags);
    TEST_ASSERT_NOT_NULL(buf);
    buf->unaligned_data = data;
    buf->imported = 1;
    return buf;
}

static const lv_draw_buf_interface_t g_unaligned_ifc = {
    .import_cb = record_import_cb,
    .import_unaligned_cb = record_import_unaligned_cb,
    .stride_cb = import_stride_16px_cb,
    .align = IMPORT_ALIGN,
    .free_cb = record_import_free_cb,
    .map_cb = cpu_map_cb,
};

/*The first address in the import memory aligned to `align`*/
static uint8_t * aligned_import_mem(uint32_t align)
{
    return (uint8_t *)LV_ROUND_UP((uintptr_t)g_import_mem, (uintptr_t)align);
}

/*An interface that clears and copies on its own, like a GPU, and records it without touching the memory.
 *Everything else goes to the CPU interface*/
static lv_result_t g_op_result;
static uint32_t g_clear_count;
static lv_area_t g_clear_area;
static uint32_t g_copy_count;
static lv_area_t g_copy_dest_area;
static lv_area_t g_copy_src_area;

static lv_result_t record_clear_cb(const lv_draw_buf_interface_t * ifc, lv_draw_buf_t * buf, const lv_area_t * area)
{
    LV_UNUSED(ifc);
    LV_UNUSED(buf);
    g_clear_count++;
    g_clear_area = *area;
    return g_op_result;
}

static lv_result_t record_copy_cb(const lv_draw_buf_interface_t * ifc, lv_draw_buf_t * dest,
                                  const lv_area_t * dest_area, const lv_draw_buf_t * src, const lv_area_t * src_area)
{
    LV_UNUSED(ifc);
    LV_UNUSED(dest);
    LV_UNUSED(src);
    g_copy_count++;
    g_copy_dest_area = *dest_area;
    g_copy_src_area = *src_area;
    return g_op_result;
}

static lv_draw_buf_t * cpu_alloc_cb(const lv_draw_buf_interface_t * ifc, uint32_t w, uint32_t h,
                                    lv_color_format_t cf)
{
    LV_UNUSED(ifc);
    return lv_draw_buf_cpu_interface.alloc_layer_cb(&lv_draw_buf_cpu_interface, w, h, cf);
}

static lv_draw_buf_t * cpu_import_cb(const lv_draw_buf_interface_t * ifc, void * data, uint32_t data_size,
                                     uint32_t w, uint32_t h, lv_color_format_t cf, uint32_t stride,
                                     lv_draw_buf_import_flag_t flags)
{
    LV_UNUSED(ifc);
    return lv_draw_buf_cpu_interface.import_cb(&lv_draw_buf_cpu_interface, data, data_size, w, h, cf, stride, flags);
}

static void cpu_free_cb(const lv_draw_buf_interface_t * ifc, lv_draw_buf_t * buf)
{
    LV_UNUSED(ifc);
    lv_draw_buf_cpu_interface.free_cb(&lv_draw_buf_cpu_interface, buf);
}

static lv_result_t cpu_map_cb(const lv_draw_buf_interface_t * ifc, lv_draw_buf_t * buf, const lv_area_t * area,
                              lv_draw_buf_access_t access, lv_draw_buf_mapping_t * mapping)
{
    LV_UNUSED(ifc);
    return lv_draw_buf_cpu_interface.map_cb(&lv_draw_buf_cpu_interface, buf, area, access, mapping);
}

static const lv_draw_buf_interface_t g_blit_ifc = {
    .alloc_layer_cb = cpu_alloc_cb,
    .import_cb = cpu_import_cb,
    .free_cb = cpu_free_cb,
    .map_cb = cpu_map_cb,
    .clear_cb = record_clear_cb,
    .copy_cb = record_copy_cb,
};

/*A buffer of the interface with every byte set to `value`*/
static lv_draw_buf_t * create_filled_buf(const lv_draw_buf_interface_t * ifc, uint32_t w, uint32_t h,
                                         lv_color_format_t cf, uint8_t value)
{
    lv_draw_buf_t * buf = lv_draw_buf_create_layer(ifc, w, h, cf);
    TEST_ASSERT_NOT_NULL(buf);
    lv_memset(buf->data, value, buf->data_size);
    return buf;
}

static uint32_t argb8888_px(const lv_draw_buf_t * buf, int32_t x, int32_t y)
{
    return *(const uint32_t *)lv_draw_buf_goto_xy(buf, x, y);
}

/*The global handler sets, saved by tests that change them*/
static bool g_handler_sets_saved;
static lv_draw_buf_handlers_t g_saved_handlers;
static lv_draw_buf_handlers_t g_saved_font_handlers;
static lv_draw_buf_handlers_t g_saved_image_handlers;

static void record_cache_ops_of_handler_sets(void)
{
    g_saved_handlers = *lv_draw_buf_get_handlers();
    g_saved_font_handlers = *lv_draw_buf_get_font_handlers();
    g_saved_image_handlers = *lv_draw_buf_get_image_handlers();
    g_handler_sets_saved = true;

    lv_draw_buf_handlers_t * sets[] = {lv_draw_buf_get_handlers(), lv_draw_buf_get_font_handlers(),
                                       lv_draw_buf_get_image_handlers()
                                      };
    for(uint32_t i = 0; i < 3; i++) {
        sets[i]->invalidate_cache_cb = record_invalidate_cb;
        sets[i]->flush_cache_cb = record_flush_cb;
    }
}

void setUp(void)
{
    g_invalidate_count = 0;
    g_flush_count = 0;
    lv_memzero(g_calls, sizeof(g_calls));
    g_call_count = 0;
    g_map_result = LV_RESULT_OK;
    g_alloc_ifc_arg = NULL;
    g_free_count = 0;
    g_freed_buf = NULL;
    g_import_count = 0;
    g_import_data = NULL;
    g_unaligned_count = 0;
    g_unaligned_data = NULL;
    g_unaligned_copies = false;
    g_unaligned_refuses = false;
    g_freed_imported = false;
    g_op_result = LV_RESULT_OK;
    g_clear_count = 0;
    g_copy_count = 0;
}

void tearDown(void)
{
    lv_draw_buf_destroy(g_buf);
    g_buf = NULL;
    lv_free(g_heap_mem);
    g_heap_mem = NULL;
    for(uint32_t i = 0; i < 4; i++) {
        lv_draw_buf_destroy(g_purpose_bufs[i]);
        g_purpose_bufs[i] = NULL;
    }

    if(g_handler_sets_saved) {
        *lv_draw_buf_get_handlers() = g_saved_handlers;
        *lv_draw_buf_get_font_handlers() = g_saved_font_handlers;
        *lv_draw_buf_get_image_handlers() = g_saved_image_handlers;
        g_handler_sets_saved = false;
    }
}

void test_draw_buf_stride_adjust(void)
{
#if LV_BIN_DECODER_RAM_LOAD == 1
    const char * color_formats[] = {
        "I1",
        "I2",
        "I4",
        "I8",
#if 0   /* Decoder will convert them to A8 anyway.*/
        "A1",
        "A2",
        "A4",
#endif
        "A8",
        "RGB565",
#if 0   /* RGB565 with alpha is not supported*/
        "RGB565A8",
        "ARGB8565",
#endif
        "RGB888",
        "ARGB8888",
        "XRGB8888",
    };

    lv_obj_t * img = lv_image_create(lv_screen_active());
    lv_obj_center(img);

    const lv_image_decoder_args_t args = {
        .no_cache = true,
        .premultiply = false,
        .stride_align = false,
        .use_indexed = true,
    };

    for(unsigned long i = 0; i < sizeof(color_formats) / sizeof(color_formats[0]); i++) {
        char img_src[256];
        char ref_image[256];
        snprintf(img_src, sizeof(img_src), "A:test_images/stride_align1/UNCOMPRESSED/test_%s.bin", color_formats[i]);
        snprintf(ref_image, sizeof(ref_image), "draw/temp_%s.o", color_formats[i]); /*Use .o file name so git ignores it.*/

        lv_image_set_src(img, img_src);
        TEST_ASSERT_EQUAL_SCREENSHOT(ref_image); /*Generate the reference image, use .o so git ignore it*/

        lv_image_cache_drop(img_src); /* Image could be added to cache during lv_image_set_src*/

        lv_image_decoder_dsc_t decoder_dsc;
        lv_result_t res = lv_image_decoder_open(&decoder_dsc, img_src, &args);
        TEST_ASSERT_EQUAL(LV_RESULT_OK, res);
        const lv_draw_buf_t * src = decoder_dsc.decoded;
        lv_draw_buf_t * decoded = lv_draw_buf_create_image(lv_draw_buf_get_cpu_interface(), src->header.w,
                                                           src->header.h, src->header.cf);
        TEST_ASSERT_NOT_NULL(decoded);
        lv_draw_buf_copy(decoded, NULL, src, NULL);

        const lv_image_header_t header = decoded->header;
        uint32_t image_width = header.w;
        uint32_t image_height = header.h;
        uint32_t image_stride = header.stride;
        uint32_t min_stride = (image_width * lv_color_format_get_bpp(header.cf) + 7) >> 3;

        /*Close the decoder since we copied out the decoded draw buffer*/
        lv_image_decoder_close(&decoder_dsc);

        /* Shrink stride to below minimal stride(by -1 in code below) should fail */
        res = lv_draw_buf_adjust_stride(decoded, min_stride - 1);
        TEST_ASSERT_EQUAL(LV_RESULT_INVALID, res);

        /* Expand the stride should fail if the new stride is so large that the buffer
         * would overflow. Use a stride that's guaranteed to push the required size past
         * the aligned allocation (lv_draw_buf_create rounds the allocation up to
         * LV_DRAW_BUF_ALIGN for PPA/cache-line reasons, so a +1 bump can fit in the
         * padding for small images). Doubling the stride always overflows. */
        res = lv_draw_buf_adjust_stride(decoded, image_stride * 2);
        TEST_ASSERT_EQUAL(LV_RESULT_INVALID, res);

        /*Create a larger draw buffer*/
        lv_draw_buf_t * larger = lv_draw_buf_create(image_width, image_height, header.cf, min_stride + 100);

        /*Copy draw buffer, it should look same.*/
        lv_draw_buf_copy(larger, NULL, decoded, NULL);
        lv_image_cache_drop(larger);
        lv_image_set_src(img, larger);
        TEST_ASSERT_EQUAL_SCREENSHOT(ref_image); /*The image should still looks same*/

        /* Shrink stride to minimal stride should succeed */
        res = lv_draw_buf_adjust_stride(larger, min_stride);
        TEST_ASSERT_EQUAL(LV_RESULT_OK, res);
        lv_image_cache_drop(larger);
        lv_image_set_src(img, larger);
        TEST_ASSERT_EQUAL_SCREENSHOT(ref_image); /*Test against with above reference image*/

        /* Expand the stride should work, use a proper stride value should succeed*/
        res = lv_draw_buf_adjust_stride(larger, min_stride + 20);
        TEST_ASSERT_EQUAL(LV_RESULT_OK, res);
        lv_image_cache_drop(larger);
        lv_image_set_src(img, larger);
        TEST_ASSERT_EQUAL_SCREENSHOT(ref_image); /*The image should still look same*/

        lv_draw_buf_destroy(larger);
        lv_draw_buf_destroy(decoded);
    }

    lv_obj_delete(img);
#endif
}

/* Verify that the draw buffer allocation size reported in `data_size`
 * is rounded up to a multiple of LV_DRAW_BUF_ALIGN, as required by back-ends
 * (e.g. the ESP32 PPA) that need the allocation length to match the cache-line
 * boundary rather than the raw image content size. */
void test_draw_buf_size_alignment(void)
{
    /* A set of (w, h, cf, stride) cases chosen so that the raw image size
     * (stride*h [+ alpha/palette]) is deliberately not a multiple of
     * LV_DRAW_BUF_ALIGN, so the round-up behavior is observable. */
    struct {
        uint32_t w;
        uint32_t h;
        lv_color_format_t cf;
        uint32_t stride; /* 0 => let LVGL choose via lv_draw_buf_width_to_stride */
    } cases[] = {
        /* Small indexed: stride=1, h=1, palette=8 => raw=9 (not a multiple of ALIGN) */
        { 5, 1, LV_COLOR_FORMAT_I1, 1 },
        /* A8 with odd raw size: 1*3 = 3 */
        { 1, 3, LV_COLOR_FORMAT_A8, 1 },
        /* RGB565 with an intentionally non-aligned raw size: 6*1 = 6 */
        { 3, 1, LV_COLOR_FORMAT_RGB565, 6 },
        /* RGB888 with raw = 9*1 = 9 */
        { 3, 1, LV_COLOR_FORMAT_RGB888, 9 },
        /* RGB565A8: rgb=4*1=4, a8=(4/2)*1=2 => raw=6 */
        { 2, 1, LV_COLOR_FORMAT_RGB565A8, 4 },
        /* Larger ARGB8888 with raw already aligned: 10*10*4 = 400 (rounding should be a no-op) */
        { 10, 10, LV_COLOR_FORMAT_ARGB8888, 40 },
        /* Stride auto-computed (0) path */
        { 7, 5, LV_COLOR_FORMAT_RGB565, 0 },
    };

    for(unsigned i = 0; i < sizeof(cases) / sizeof(cases[0]); i++) {
        uint32_t w = cases[i].w;
        uint32_t h = cases[i].h;
        lv_color_format_t cf = cases[i].cf;
        uint32_t stride = cases[i].stride;

        lv_draw_buf_t * buf = lv_draw_buf_create(w, h, cf, stride);
        TEST_ASSERT_NOT_NULL(buf);

        /* Recompute the stride the same way `_calculate_draw_buf_size` would
         * if the caller passed 0, so we can derive the expected raw size. */
        uint32_t effective_stride = stride ? stride : lv_draw_buf_width_to_stride(w, cf);
        uint32_t raw_size = effective_stride * h;
        if(cf == LV_COLOR_FORMAT_RGB565A8) {
            raw_size += (effective_stride / 2) * h;
        }
        else if(LV_COLOR_FORMAT_IS_INDEXED(cf)) {
            raw_size += LV_COLOR_INDEXED_PALETTE_SIZE(cf) * 4;
        }

        uint32_t expected = LV_ROUND_UP(raw_size, LV_DRAW_BUF_ALIGN);

        /* data_size must be rounded up to LV_DRAW_BUF_ALIGN ... */
        TEST_ASSERT_EQUAL_UINT32(0, buf->data_size % LV_DRAW_BUF_ALIGN);
        /* ... must cover at least the raw image content size ... */
        TEST_ASSERT_TRUE(buf->data_size >= raw_size);
        /* ... and must match the explicit LV_ROUND_UP value. */
        TEST_ASSERT_EQUAL_UINT32(expected, buf->data_size);

        lv_draw_buf_destroy(buf);
    }
}

void test_draw_buf_xy_access(void)
{
    LV_DRAW_BUF_DEFINE_STATIC(draw_buf, 100, 100, LV_COLOR_FORMAT_RGB565);
    LV_DRAW_BUF_INIT_STATIC(draw_buf);

    uint8_t * ret = lv_draw_buf_goto_xy(&draw_buf, 50, 50);
    TEST_ASSERT_NOT_NULL(ret);
}


void test_draw_buf_premultiply(void)
{
    lv_draw_buf_t * draw_buf;
    lv_result_t res;
    int i;
    /* Test ARGB8888 format */
    {
        draw_buf = lv_draw_buf_create(2, 2, LV_COLOR_FORMAT_ARGB8888, 2 * 4);

        /* Fill with test data: white with 50% alpha */
        lv_color32_t * pixel = (lv_color32_t *)draw_buf->data;
        for(i = 0; i < 4; i++) {
            pixel[i] = (lv_color32_t) {
                .alpha = 128, .red = 255, .green = 255, .blue = 255
            };
        }

        res = lv_draw_buf_premultiply(draw_buf);
        TEST_ASSERT_EQUAL(LV_RESULT_OK, res);
        TEST_ASSERT(draw_buf->header.flags & LV_IMAGE_FLAGS_PREMULTIPLIED);

        /* Verify premultiplied result: color should be 127 = (255 * 128) >> 8, alpha should be 128 */
        for(i = 0; i < 4; i++) {
            TEST_ASSERT_EQUAL_UINT8(127, pixel[i].red);
            TEST_ASSERT_EQUAL_UINT8(127, pixel[i].green);
            TEST_ASSERT_EQUAL_UINT8(127, pixel[i].blue);
            TEST_ASSERT_EQUAL_UINT8(128, pixel[i].alpha); /* Alpha should remain unchanged */
        }

        lv_draw_buf_destroy(draw_buf);
    }

    /* Test XRGB8888 format */
    {
        draw_buf = lv_draw_buf_create(2, 2, LV_COLOR_FORMAT_XRGB8888, 2 * 4);

        /* Fill with test data: white with 50% alpha */
        lv_color32_t * pixel = (lv_color32_t *)draw_buf->data;
        for(i = 0; i < 4; i++) {
            pixel[i] = (lv_color32_t) {
                .alpha = 255, .red = 255, .green = 255, .blue = 255
            };
        }

        res = lv_draw_buf_premultiply(draw_buf);
        TEST_ASSERT_EQUAL(LV_RESULT_INVALID, res); /* XRGB8888 is not supported */

        lv_draw_buf_destroy(draw_buf);
    }

    /* Test RGB565A8 format */
    {
        draw_buf = lv_draw_buf_create(2, 2, LV_COLOR_FORMAT_RGB565A8, 2 * 2);

        /* Fill with test data */
        uint16_t * pixel = (uint16_t *)draw_buf->data;
        lv_opa_t * alpha = (lv_opa_t *)(draw_buf->data + 2 * 2 * 2); /* RGB565 data size */
        for(i = 0; i < 4; i++) {
            pixel[i] = lv_color_to_u16(lv_color_white()); /* White: 0xFFFF in RGB565 */
            alpha[i] = 128; /* 50% alpha */
        }

        res = lv_draw_buf_premultiply(draw_buf);
        TEST_ASSERT_EQUAL(LV_RESULT_OK, res);
        TEST_ASSERT(draw_buf->header.flags & LV_IMAGE_FLAGS_PREMULTIPLIED);

        /* Verify premultiplied result: white (0xFFFF) with 50% alpha should become gray */
        for(i = 0; i < 4; i++) {
            /* RGB565: 5-6-5 bits, white premultiplied by 0.5 should be approximately half intensity */
            TEST_ASSERT_EQUAL_UINT16(0x7BEF, pixel[i]); /* Approximate half of white in RGB565 */
        }

        lv_draw_buf_destroy(draw_buf);
    }

    /* Test ARGB8565 format */
    {
        draw_buf = lv_draw_buf_create(2, 2, LV_COLOR_FORMAT_ARGB8565, 2 * 3);

        /* Fill with test data */
        uint8_t * pixel = draw_buf->data;
        for(i = 0; i < 4; i++) {
            uint16_t c = lv_color_to_u16(lv_color_white()); /* White: 0xFFFF */
            pixel[0] = c & 0xFF;         /* Low byte of RGB565 */
            pixel[1] = (c >> 8) & 0xFF;  /* High byte of RGB565 */
            pixel[2] = 128;                   /* Alpha */
            pixel += 3;
        }

        res = lv_draw_buf_premultiply(draw_buf);
        TEST_ASSERT_EQUAL(LV_RESULT_OK, res);
        TEST_ASSERT(draw_buf->header.flags & LV_IMAGE_FLAGS_PREMULTIPLIED);

        /* Verify premultiplied result */
        pixel = draw_buf->data;
        for(i = 0; i < 4; i++) {
            uint16_t c = (pixel[1] << 8) | pixel[0]; /* Reconstruct RGB565 */
            /* White premultiplied by 0.5 should be approximately half intensity */
            TEST_ASSERT_EQUAL_UINT16(0x7BEF, c); /* Approximate half of white in RGB565 */
            TEST_ASSERT_EQUAL_UINT8(128, pixel[2]); /* Alpha should remain unchanged */
            pixel += 3;
        }

        lv_draw_buf_destroy(draw_buf);
    }

    /* Test indexed format (I1/I2/I4/I8) */
    lv_color_format_t color_formats[] = {
        LV_COLOR_FORMAT_I1,
        LV_COLOR_FORMAT_I2,
        LV_COLOR_FORMAT_I4,
        LV_COLOR_FORMAT_I8,
    };

    for(unsigned int fmt_i = 0; fmt_i < sizeof(color_formats) / sizeof(color_formats[0]); fmt_i++) {
        draw_buf = lv_draw_buf_create(2, 2, color_formats[fmt_i], 0);

        /* Fill palette with test data */
        lv_color32_t * palette = (lv_color32_t *)draw_buf->data;
        int palette_size = LV_COLOR_INDEXED_PALETTE_SIZE(color_formats[fmt_i]);
        for(i = 0; i < palette_size; i++) {
            palette[i] = (lv_color32_t) {
                .alpha = 128, .red = 255, .green = 255, .blue = 255
            };
        }

        res = lv_draw_buf_premultiply(draw_buf);
        TEST_ASSERT_EQUAL(LV_RESULT_OK, res);
        TEST_ASSERT(draw_buf->header.flags & LV_IMAGE_FLAGS_PREMULTIPLIED);

        /* Verify palette was premultiplied */
        for(i = 0; i < palette_size; i++) {
            TEST_ASSERT_EQUAL_UINT8(127, palette[i].red);
            TEST_ASSERT_EQUAL_UINT8(127, palette[i].green);
            TEST_ASSERT_EQUAL_UINT8(127, palette[i].blue);
            TEST_ASSERT_EQUAL_UINT8(128, palette[i].alpha);
        }

        lv_draw_buf_destroy(draw_buf);
    }
}

void test_draw_buf_map_whole_buffer(void)
{
    lv_draw_buf_t * buf = create_recording_buf(40, 30, LV_COLOR_FORMAT_ARGB8888);
    lv_draw_buf_mapping_t mapping;

    TEST_ASSERT_EQUAL(LV_RESULT_OK, lv_draw_buf_map(buf, NULL, LV_DRAW_BUF_ACCESS_READ, &mapping));
    TEST_ASSERT_EQUAL_PTR(buf->data, mapping.data);
    TEST_ASSERT_EQUAL_UINT32(buf->header.stride, mapping.stride);
    TEST_ASSERT_EQUAL_INT32(0, mapping.area.x1);
    TEST_ASSERT_EQUAL_INT32(0, mapping.area.y1);
    TEST_ASSERT_EQUAL_INT32(39, mapping.area.x2);
    TEST_ASSERT_EQUAL_INT32(29, mapping.area.y2);
    TEST_ASSERT_EQUAL_UINT32(LV_COLOR_FORMAT_ARGB8888, mapping.cf);

    lv_draw_buf_unmap(&mapping);
}

void test_draw_buf_map_area(void)
{
    lv_draw_buf_t * buf = create_recording_buf(40, 30, LV_COLOR_FORMAT_RGB565);
    lv_area_t area = {5, 7, 14, 20};
    lv_draw_buf_mapping_t mapping;

    TEST_ASSERT_EQUAL(LV_RESULT_OK, lv_draw_buf_map(buf, &area, LV_DRAW_BUF_ACCESS_READ, &mapping));
    TEST_ASSERT_EQUAL_PTR(lv_draw_buf_goto_xy(buf, 5, 7), mapping.data);
    TEST_ASSERT_EQUAL_UINT32(buf->header.stride, mapping.stride);
    TEST_ASSERT_TRUE(lv_area_is_equal(&area, &mapping.area));

    lv_draw_buf_unmap(&mapping);
}

void test_draw_buf_get_header(void)
{
    lv_draw_buf_t * buf = create_recording_buf(16, 8, LV_COLOR_FORMAT_ARGB8888);

    TEST_ASSERT_EQUAL_PTR(&buf->header, lv_draw_buf_get_header(buf));
}

/*The pixels of an indexed buffer start after its palette*/
void test_draw_buf_map_skips_the_palette(void)
{
    lv_draw_buf_t * buf = create_recording_buf(16, 8, LV_COLOR_FORMAT_I8);
    lv_draw_buf_mapping_t mapping;

    TEST_ASSERT_EQUAL(LV_RESULT_OK, lv_draw_buf_map(buf, NULL, LV_DRAW_BUF_ACCESS_READ, &mapping));
    TEST_ASSERT_EQUAL_PTR(buf->data + 256 * sizeof(lv_color32_t), mapping.data);
    TEST_ASSERT_EQUAL_PTR(buf->data, mapping.palette);

    lv_draw_buf_unmap(&mapping);
}

void test_draw_buf_map_no_palette(void)
{
    lv_draw_buf_t * buf = create_recording_buf(16, 8, LV_COLOR_FORMAT_ARGB8888);
    lv_draw_buf_mapping_t mapping;

    TEST_ASSERT_EQUAL(LV_RESULT_OK, lv_draw_buf_map(buf, NULL, LV_DRAW_BUF_ACCESS_READ, &mapping));
    TEST_ASSERT_NULL(mapping.palette);

    lv_draw_buf_unmap(&mapping);
}

void test_draw_buf_mapping_goto_xy(void)
{
    lv_draw_buf_t * buf = create_recording_buf(40, 30, LV_COLOR_FORMAT_RGB888);
    lv_area_t area = {5, 7, 14, 20};
    lv_draw_buf_mapping_t mapping;

    TEST_ASSERT_EQUAL(LV_RESULT_OK, lv_draw_buf_map(buf, &area, LV_DRAW_BUF_ACCESS_READ, &mapping));
    TEST_ASSERT_EQUAL_PTR(mapping.data, lv_draw_buf_mapping_goto_xy(&mapping, 5, 7));
    TEST_ASSERT_EQUAL_PTR(lv_draw_buf_goto_xy(buf, 9, 12), lv_draw_buf_mapping_goto_xy(&mapping, 9, 12));
    TEST_ASSERT_EQUAL_PTR(lv_draw_buf_goto_xy(buf, 14, 20), lv_draw_buf_mapping_goto_xy(&mapping, 14, 20));

    lv_draw_buf_unmap(&mapping);
}

void test_draw_buf_map_read_sees_the_buffer_and_writes_nothing_back(void)
{
    lv_draw_buf_t * buf = create_recording_buf(40, 30, LV_COLOR_FORMAT_ARGB8888);
    lv_area_t area = {5, 7, 14, 20};
    uint32_t write_count = buf->write_count;
    lv_draw_buf_mapping_t mapping;

    TEST_ASSERT_EQUAL(LV_RESULT_OK, lv_draw_buf_map(buf, &area, LV_DRAW_BUF_ACCESS_READ, &mapping));
    TEST_ASSERT_EQUAL_UINT32(1, g_invalidate_count);
    TEST_ASSERT_TRUE(lv_area_is_equal(&area, &g_invalidate_area));

    lv_draw_buf_unmap(&mapping);
    TEST_ASSERT_EQUAL_UINT32(0, g_flush_count);
    TEST_ASSERT_EQUAL_UINT32(write_count, buf->write_count);
}

void test_draw_buf_map_rw_sees_the_buffer_and_writes_back(void)
{
    lv_draw_buf_t * buf = create_recording_buf(40, 30, LV_COLOR_FORMAT_ARGB8888);
    lv_area_t area = {5, 7, 14, 20};
    uint32_t write_count = buf->write_count;
    lv_draw_buf_mapping_t mapping;

    TEST_ASSERT_EQUAL(LV_RESULT_OK, lv_draw_buf_map(buf, &area, LV_DRAW_BUF_ACCESS_RW, &mapping));
    TEST_ASSERT_EQUAL_UINT32(1, g_invalidate_count);
    TEST_ASSERT_TRUE(lv_area_is_equal(&area, &g_invalidate_area));
    TEST_ASSERT_EQUAL_UINT32(0, g_flush_count);

    lv_draw_buf_unmap(&mapping);
    TEST_ASSERT_EQUAL_UINT32(1, g_flush_count);
    TEST_ASSERT_TRUE(lv_area_is_equal(&area, &g_flush_area));
    TEST_ASSERT_NOT_EQUAL_UINT32(write_count, buf->write_count);
}

/*A WRITE mapping still drops the cached lines: a line at the area's edge also holds pixels outside it,
 *and a stale copy of those would be written back on unmap*/
void test_draw_buf_map_write_writes_back(void)
{
    lv_draw_buf_t * buf = create_recording_buf(40, 30, LV_COLOR_FORMAT_ARGB8888);
    lv_area_t area = {5, 7, 14, 20};
    uint32_t write_count = buf->write_count;
    lv_draw_buf_mapping_t mapping;

    TEST_ASSERT_EQUAL(LV_RESULT_OK, lv_draw_buf_map(buf, &area, LV_DRAW_BUF_ACCESS_WRITE, &mapping));
    TEST_ASSERT_EQUAL_UINT32(1, g_invalidate_count);

    lv_draw_buf_unmap(&mapping);
    TEST_ASSERT_EQUAL_UINT32(1, g_flush_count);
    TEST_ASSERT_TRUE(lv_area_is_equal(&area, &g_flush_area));
    TEST_ASSERT_NOT_EQUAL_UINT32(write_count, buf->write_count);
}

void test_draw_buf_unmap_empties_the_mapping(void)
{
    lv_draw_buf_t * buf = create_recording_buf(40, 30, LV_COLOR_FORMAT_ARGB8888);
    lv_draw_buf_mapping_t mapping;

    TEST_ASSERT_EQUAL(LV_RESULT_OK, lv_draw_buf_map(buf, NULL, LV_DRAW_BUF_ACCESS_RW, &mapping));
    lv_draw_buf_unmap(&mapping);
    TEST_ASSERT_NULL(mapping.data);

    /*A second unmap does nothing*/
    uint32_t write_count = buf->write_count;
    lv_draw_buf_unmap(&mapping);
    TEST_ASSERT_EQUAL_UINT32(1, g_flush_count);
    TEST_ASSERT_EQUAL_UINT32(write_count, buf->write_count);
}

/*The CPU writes through one mapping and reads the pixel back through another*/
void test_draw_buf_map_write_then_read(void)
{
    lv_draw_buf_t * buf = create_recording_buf(4, 4, LV_COLOR_FORMAT_ARGB8888);
    lv_area_t area = {1, 2, 1, 2};
    lv_draw_buf_mapping_t mapping;

    TEST_ASSERT_EQUAL(LV_RESULT_OK, lv_draw_buf_map(buf, &area, LV_DRAW_BUF_ACCESS_WRITE, &mapping));
    uint32_t * px = lv_draw_buf_mapping_goto_xy(&mapping, 1, 2);
    TEST_ASSERT_NOT_NULL(px);
    *px = 0xff336699;
    lv_draw_buf_unmap(&mapping);

    TEST_ASSERT_EQUAL(LV_RESULT_OK, lv_draw_buf_map(buf, NULL, LV_DRAW_BUF_ACCESS_READ, &mapping));
    px = lv_draw_buf_mapping_goto_xy(&mapping, 1, 2);
    TEST_ASSERT_NOT_NULL(px);
    TEST_ASSERT_EQUAL_HEX32(0xff336699, *px);
    lv_draw_buf_unmap(&mapping);
}

/*Until the handlers go, buffers made with them take today's map behaviour through a built-in interface*/
void test_draw_buf_handlers_buffers_use_the_handlers_interface(void)
{
    lv_draw_buf_t * buf = create_recording_buf(4, 4, LV_COLOR_FORMAT_ARGB8888);
    TEST_ASSERT_EQUAL_PTR(&lv_draw_buf_handlers_interface, buf->ifc);

    static uint8_t data[LV_DRAW_BUF_SIZE(4, 4, LV_COLOR_FORMAT_ARGB8888)];
    lv_draw_buf_t init_buf;
    TEST_ASSERT_EQUAL(LV_RESULT_OK, lv_draw_buf_init(&init_buf, 4, 4, LV_COLOR_FORMAT_ARGB8888, LV_STRIDE_AUTO,
                                                     data, sizeof(data)));
    TEST_ASSERT_EQUAL_PTR(&lv_draw_buf_handlers_interface, init_buf.ifc);
}

void test_draw_buf_map_goes_through_the_interface(void)
{
    lv_draw_buf_t * buf = create_recording_ifc_buf();
    lv_area_t area = {5, 7, 14, 20};
    lv_draw_buf_mapping_t mapping;

    TEST_ASSERT_EQUAL(LV_RESULT_OK, lv_draw_buf_map(buf, &area, LV_DRAW_BUF_ACCESS_RW, &mapping));
    TEST_ASSERT_TRUE(lv_area_is_equal(&area, &g_map_area));
    TEST_ASSERT_EQUAL(LV_DRAW_BUF_ACCESS_RW, g_map_access);
    TEST_ASSERT_EQUAL_PTR(&g_recording_ifc, g_map_ifc);
    TEST_ASSERT_EQUAL_PTR(lv_draw_buf_goto_xy(buf, 5, 7), mapping.data);
    TEST_ASSERT_TRUE(lv_area_is_equal(&area, &mapping.area));
    TEST_ASSERT_EQUAL_UINT32(LV_COLOR_FORMAT_ARGB8888, mapping.cf);
    TEST_ASSERT_EQUAL_UINT32(0, g_invalidate_count);

    lv_draw_buf_unmap(&mapping);
    TEST_ASSERT_EQUAL_STRING("FMU", g_calls);
    TEST_ASSERT_EQUAL_UINT32(0, g_flush_count);
}

static const lv_draw_buf_interface_t g_no_map_ifc = {
    .alloc_image_cb = lv_draw_buf_cpu_alloc,
    .free_cb = lv_draw_buf_cpu_free,
};

static const lv_draw_buf_interface_t g_map_only_ifc = {
    .alloc_image_cb = lv_draw_buf_cpu_alloc,
    .free_cb = lv_draw_buf_cpu_free,
    .map_cb = lv_draw_buf_cpu_map,
};

/*An interface without `map_cb` has no CPU access to its pixels: the map fails and leaves an empty mapping*/
void test_draw_buf_map_without_map_cb_fails(void)
{
    g_buf = lv_draw_buf_create_image(&g_no_map_ifc, 16, 16, LV_COLOR_FORMAT_ARGB8888);
    TEST_ASSERT_NOT_NULL(g_buf);
    lv_draw_buf_mapping_t mapping;

    TEST_ASSERT_EQUAL(LV_RESULT_INVALID, lv_draw_buf_map(g_buf, NULL, LV_DRAW_BUF_ACCESS_RW, &mapping));
    TEST_ASSERT_NULL(mapping.data);
    TEST_ASSERT_NULL(mapping.buf);

    /*Unmapping the empty mapping does nothing*/
    lv_draw_buf_unmap(&mapping);
}

/*Without `unmap_cb` unmapping only ends the mapping*/
void test_draw_buf_unmap_without_unmap_cb_ends_the_mapping(void)
{
    g_buf = lv_draw_buf_create_image(&g_map_only_ifc, 16, 16, LV_COLOR_FORMAT_ARGB8888);
    TEST_ASSERT_NOT_NULL(g_buf);
    lv_draw_buf_mapping_t mapping;

    TEST_ASSERT_EQUAL(LV_RESULT_OK, lv_draw_buf_map(g_buf, NULL, LV_DRAW_BUF_ACCESS_RW, &mapping));
    TEST_ASSERT_NOT_NULL(mapping.data);
    lv_draw_buf_unmap(&mapping);
    TEST_ASSERT_NULL(mapping.data);
    TEST_ASSERT_NULL(mapping.buf);
}

/*The owner unit's queued work is waited for before the memory is made visible*/
void test_draw_buf_map_finishes_before_mapping(void)
{
    lv_draw_buf_t * buf = create_recording_ifc_buf();
    lv_draw_buf_mapping_t mapping;

    TEST_ASSERT_EQUAL(LV_RESULT_OK, lv_draw_buf_map(buf, NULL, LV_DRAW_BUF_ACCESS_READ, &mapping));
    TEST_ASSERT_EQUAL_STRING("FM", g_calls);
    TEST_ASSERT_EQUAL(LV_DRAW_BUF_ACCESS_READ, g_finish_access);

    lv_draw_buf_unmap(&mapping);
}

void test_draw_buf_map_fails_when_the_interface_fails(void)
{
    lv_draw_buf_t * buf = create_recording_ifc_buf();
    lv_draw_buf_mapping_t mapping;
    g_map_result = LV_RESULT_INVALID;

    TEST_ASSERT_EQUAL(LV_RESULT_INVALID, lv_draw_buf_map(buf, NULL, LV_DRAW_BUF_ACCESS_RW, &mapping));
    TEST_ASSERT_NULL(mapping.buf);
    TEST_ASSERT_NULL(mapping.data);
    TEST_ASSERT_EQUAL_UINT16(0, buf->map_count);
    TEST_ASSERT_EQUAL_UINT16(0, buf->write_map_count);
}

void test_draw_buf_cpu_interface_maps_without_cache_operations(void)
{
    record_cache_ops_of_handler_sets();
    g_buf = lv_draw_buf_create_image(lv_draw_buf_get_cpu_interface(), 40, 30, LV_COLOR_FORMAT_ARGB8888);
    TEST_ASSERT_NOT_NULL(g_buf);
    lv_area_t area = {5, 7, 14, 20};
    lv_draw_buf_mapping_t mapping;

    TEST_ASSERT_EQUAL(LV_RESULT_OK, lv_draw_buf_map(g_buf, &area, LV_DRAW_BUF_ACCESS_RW, &mapping));
    TEST_ASSERT_EQUAL_PTR(lv_draw_buf_goto_xy(g_buf, 5, 7), mapping.data);
    TEST_ASSERT_EQUAL_UINT32(g_buf->header.stride, mapping.stride);

    lv_draw_buf_unmap(&mapping);
    TEST_ASSERT_EQUAL_UINT32(0, g_invalidate_count);
    TEST_ASSERT_EQUAL_UINT32(0, g_flush_count);
}

/*Two mappings of separate areas: overlapping ones with a write are undefined*/
void test_draw_buf_map_counts_live_mappings(void)
{
    lv_draw_buf_t * buf = create_recording_ifc_buf();
    lv_area_t top = {0, 0, 39, 9};
    lv_area_t bottom = {0, 10, 39, 29};
    lv_draw_buf_mapping_t read_mapping;
    lv_draw_buf_mapping_t rw_mapping;

    TEST_ASSERT_EQUAL(LV_RESULT_OK, lv_draw_buf_map(buf, &top, LV_DRAW_BUF_ACCESS_READ, &read_mapping));
    TEST_ASSERT_EQUAL_UINT16(1, buf->map_count);
    TEST_ASSERT_EQUAL_UINT16(0, buf->write_map_count);

    TEST_ASSERT_EQUAL(LV_RESULT_OK, lv_draw_buf_map(buf, &bottom, LV_DRAW_BUF_ACCESS_RW, &rw_mapping));
    TEST_ASSERT_EQUAL_UINT16(2, buf->map_count);
    TEST_ASSERT_EQUAL_UINT16(1, buf->write_map_count);

    lv_draw_buf_unmap(&rw_mapping);
    TEST_ASSERT_EQUAL_UINT16(1, buf->map_count);
    TEST_ASSERT_EQUAL_UINT16(0, buf->write_map_count);

    lv_draw_buf_unmap(&read_mapping);
    TEST_ASSERT_EQUAL_UINT16(0, buf->map_count);
}

/*Caches notice a draw into a buffer, not only a CPU write mapping*/
void test_draw_buf_draw_changes_write_count(void)
{
    lv_obj_t * canvas = lv_canvas_create(lv_screen_active());
    lv_draw_buf_t * buf = lv_canvas_create_draw_buf(canvas, 20, 20, LV_COLOR_FORMAT_ARGB8888);
    TEST_ASSERT_NOT_NULL(buf);
    uint32_t write_count = buf->write_count;

    lv_layer_t layer;
    lv_canvas_init_layer(canvas, &layer);
    lv_draw_rect_dsc_t dsc;
    lv_draw_rect_dsc_init(&dsc);
    lv_area_t area = {2, 2, 9, 9};
    lv_draw_rect(&layer, &dsc, &area);
    lv_canvas_finish_layer(canvas, &layer);

    TEST_ASSERT_NOT_EQUAL_UINT32(write_count, buf->write_count);
    lv_obj_delete(canvas);
}
/*Each purpose allocates from today's handler set for it, so the cache callbacks GPU units set there keep applying*/
void test_draw_buf_handlers_interface_allocates_from_the_handler_sets(void)
{
    const lv_draw_buf_interface_t * ifc = &lv_draw_buf_handlers_interface;
    lv_draw_buf_t * image = g_purpose_bufs[0] = lv_draw_buf_create_image(ifc, 4, 4, LV_COLOR_FORMAT_ARGB8888);
    lv_draw_buf_t * glyph = g_purpose_bufs[1] = lv_draw_buf_create_glyph(ifc, 4, 4, LV_COLOR_FORMAT_A8);
    lv_draw_buf_t * layer = g_purpose_bufs[2] = lv_draw_buf_create_layer(ifc, 4, 4, LV_COLOR_FORMAT_ARGB8888);
    lv_draw_buf_t * display = g_purpose_bufs[3] = lv_draw_buf_create_display(ifc, 4, 4, LV_COLOR_FORMAT_RGB565);
    TEST_ASSERT_NOT_NULL(image);
    TEST_ASSERT_NOT_NULL(glyph);
    TEST_ASSERT_NOT_NULL(layer);
    TEST_ASSERT_NOT_NULL(display);

    TEST_ASSERT_EQUAL_PTR(ifc, image->ifc);
    TEST_ASSERT_EQUAL_PTR(ifc, glyph->ifc);
    TEST_ASSERT_EQUAL_PTR(ifc, layer->ifc);
    TEST_ASSERT_EQUAL_PTR(ifc, display->ifc);
    TEST_ASSERT_EQUAL_PTR(lv_draw_buf_get_image_handlers(), image->handlers);
    TEST_ASSERT_EQUAL_PTR(lv_draw_buf_get_font_handlers(), glyph->handlers);
    TEST_ASSERT_EQUAL_PTR(lv_draw_buf_get_handlers(), layer->handlers);
    TEST_ASSERT_EQUAL_PTR(lv_draw_buf_get_handlers(), display->handlers);
}

/*CPU memory needs no cache work, whatever a draw unit set on the global handler sets*/
void test_draw_buf_cpu_interface_buffers_skip_the_global_cache_callbacks(void)
{
    record_cache_ops_of_handler_sets();
    const lv_draw_buf_interface_t * ifc = lv_draw_buf_get_cpu_interface();

    g_buf = lv_draw_buf_create_image(ifc, 4, 4, LV_COLOR_FORMAT_ARGB8888);
    TEST_ASSERT_NOT_NULL(g_buf);
    TEST_ASSERT_EQUAL_PTR(ifc, g_buf->ifc);

    lv_draw_buf_clear(g_buf, NULL);
    TEST_ASSERT_EQUAL_UINT32(0, g_invalidate_count);
    TEST_ASSERT_EQUAL_UINT32(0, g_flush_count);
}

void test_draw_buf_create_allocates_through_the_interface(void)
{
    g_buf = lv_draw_buf_create_layer(&g_alloc_ifc, 20, 10, LV_COLOR_FORMAT_RGB565);
    TEST_ASSERT_NOT_NULL(g_buf);
    TEST_ASSERT_EQUAL_PTR(&g_alloc_ifc, g_alloc_ifc_arg);
    TEST_ASSERT_EQUAL_UINT32(20, g_alloc_w);
    TEST_ASSERT_EQUAL_UINT32(10, g_alloc_h);
    TEST_ASSERT_EQUAL(LV_COLOR_FORMAT_RGB565, g_alloc_cf);
}

void test_draw_buf_create_fails_for_a_purpose_the_interface_lacks(void)
{
    TEST_ASSERT_NULL(lv_draw_buf_create_image(&g_alloc_ifc, 20, 10, LV_COLOR_FORMAT_RGB565));
}

void test_draw_buf_destroy_frees_through_the_interface(void)
{
    lv_draw_buf_t * buf = lv_draw_buf_create_layer(&g_alloc_ifc, 20, 10, LV_COLOR_FORMAT_RGB565);
    TEST_ASSERT_NOT_NULL(buf);

    lv_draw_buf_destroy(buf);
    TEST_ASSERT_EQUAL_UINT32(1, g_free_count);
    TEST_ASSERT_EQUAL_PTR(buf, g_freed_buf);
}
/*Without layout callbacks, imported memory is sized like a static draw buffer*/
void test_draw_buf_import_layout_defaults_to_the_draw_buf_macros(void)
{
    const lv_draw_buf_interface_t * ifc = lv_draw_buf_get_cpu_interface();
    TEST_ASSERT_EQUAL_UINT32(LV_DRAW_BUF_STRIDE(10, LV_COLOR_FORMAT_ARGB8888),
                             lv_draw_buf_get_stride(ifc, 10, LV_COLOR_FORMAT_ARGB8888));
    TEST_ASSERT_EQUAL_UINT32(LV_DRAW_BUF_SIZE(10, 4, LV_COLOR_FORMAT_I8),
                             lv_draw_buf_get_import_size(ifc, 10, 4, LV_COLOR_FORMAT_I8));
    TEST_ASSERT_EQUAL_UINT32(LV_DRAW_BUF_ALIGN, lv_draw_buf_get_align(ifc));
}

void test_draw_buf_import_layout_comes_from_the_interface(void)
{
    TEST_ASSERT_EQUAL_UINT32(16 * 4, lv_draw_buf_get_stride(&g_import_ifc, 10, LV_COLOR_FORMAT_ARGB8888));
    TEST_ASSERT_EQUAL_UINT32(IMPORT_ALIGN, lv_draw_buf_get_align(&g_import_ifc));
    /*Pixels, palette, and room to align the start*/
    TEST_ASSERT_EQUAL_UINT32(16 * 4 + 256 * sizeof(lv_color32_t) + IMPORT_ALIGN,
                             lv_draw_buf_get_import_size(&g_import_ifc, 10, 4, LV_COLOR_FORMAT_I8));
}

void test_draw_buf_import_wraps_the_memory(void)
{
    const lv_draw_buf_interface_t * ifc = lv_draw_buf_get_cpu_interface();
    uint8_t * mem = aligned_import_mem(lv_draw_buf_get_align(ifc));
    uint32_t stride = lv_draw_buf_get_stride(ifc, 10, LV_COLOR_FORMAT_ARGB8888);

    g_buf = lv_draw_buf_import(ifc, mem, stride * 4, 10, 4, LV_COLOR_FORMAT_ARGB8888, LV_STRIDE_AUTO,
                               LV_DRAW_BUF_IMPORT_FLAG_NONE);
    TEST_ASSERT_NOT_NULL(g_buf);
    TEST_ASSERT_EQUAL_PTR(ifc, g_buf->ifc);
    TEST_ASSERT_EQUAL_UINT32(10, g_buf->header.w);
    TEST_ASSERT_EQUAL_UINT32(4, g_buf->header.h);
    TEST_ASSERT_EQUAL(LV_COLOR_FORMAT_ARGB8888, g_buf->header.cf);
    TEST_ASSERT_EQUAL_UINT32(stride, g_buf->header.stride);

    lv_draw_buf_mapping_t mapping;
    TEST_ASSERT_EQUAL(LV_RESULT_OK, lv_draw_buf_map(g_buf, NULL, LV_DRAW_BUF_ACCESS_READ, &mapping));
    TEST_ASSERT_EQUAL_PTR(mem, mapping.data);
    lv_draw_buf_unmap(&mapping);
    /*tearDown destroys the buffer: freeing the static memory would be an ASan error*/
}

/*Until draw units have their own interface, the default one imports with the global handlers' stride*/
void test_draw_buf_default_interface_imports(void)
{
    const lv_draw_buf_interface_t * ifc = lv_draw_buf_get_default_interface();
    uint8_t * mem = aligned_import_mem(lv_draw_buf_get_align(ifc));
    uint32_t stride = lv_draw_buf_width_to_stride(10, LV_COLOR_FORMAT_ARGB8888);
    TEST_ASSERT_EQUAL_UINT32(stride, lv_draw_buf_get_stride(ifc, 10, LV_COLOR_FORMAT_ARGB8888));

    g_buf = lv_draw_buf_import(ifc, mem, stride * 4, 10, 4, LV_COLOR_FORMAT_ARGB8888, LV_STRIDE_AUTO,
                               LV_DRAW_BUF_IMPORT_FLAG_NONE);
    TEST_ASSERT_NOT_NULL(g_buf);
    TEST_ASSERT_EQUAL_PTR(ifc, g_buf->ifc);
    TEST_ASSERT_EQUAL_UINT32(stride, g_buf->header.stride);

    lv_draw_buf_mapping_t mapping;
    TEST_ASSERT_EQUAL(LV_RESULT_OK, lv_draw_buf_map(g_buf, NULL, LV_DRAW_BUF_ACCESS_READ, &mapping));
    TEST_ASSERT_EQUAL_PTR(mem, mapping.data);
    lv_draw_buf_unmap(&mapping);
}

void test_draw_buf_import_passes_the_layout_to_the_interface(void)
{
    uint8_t * mem = aligned_import_mem(IMPORT_ALIGN);
    g_buf = lv_draw_buf_import(&g_import_ifc, mem, 64 * 4, 10, 4, LV_COLOR_FORMAT_ARGB8888, LV_STRIDE_AUTO,
                               LV_DRAW_BUF_IMPORT_FLAG_READ_ONLY);
    TEST_ASSERT_NOT_NULL(g_buf);
    TEST_ASSERT_EQUAL_PTR(&g_import_ifc, g_buf->ifc);

    TEST_ASSERT_EQUAL_UINT32(1, g_import_count);
    TEST_ASSERT_EQUAL_PTR(mem, g_import_data);
    TEST_ASSERT_EQUAL_UINT32(64 * 4, g_import_data_size);
    TEST_ASSERT_EQUAL_UINT32(10, g_import_w);
    TEST_ASSERT_EQUAL_UINT32(4, g_import_h);
    TEST_ASSERT_EQUAL(LV_COLOR_FORMAT_ARGB8888, g_import_cf);
    TEST_ASSERT_EQUAL_UINT32(64, g_import_stride);   /*LV_STRIDE_AUTO resolved*/
    TEST_ASSERT_EQUAL(LV_DRAW_BUF_IMPORT_FLAG_READ_ONLY, g_import_flags);
}

/*The start moves up to the alignment; the interface gets what's left of the memory*/
void test_draw_buf_import_aligns_the_start(void)
{
    uint8_t * mem = aligned_import_mem(IMPORT_ALIGN);
    g_buf = lv_draw_buf_import(&g_import_ifc, mem + 1, 64 * 4 + IMPORT_ALIGN - 1, 10, 4, LV_COLOR_FORMAT_ARGB8888,
                               LV_STRIDE_AUTO, LV_DRAW_BUF_IMPORT_FLAG_NONE);
    TEST_ASSERT_NOT_NULL(g_buf);
    TEST_ASSERT_EQUAL_PTR(mem + IMPORT_ALIGN, g_import_data);
    TEST_ASSERT_EQUAL_UINT32(64 * 4, g_import_data_size);
}

void test_draw_buf_import_keeps_the_callers_pointer(void)
{
    /*Like lv_draw_buf_init(): `unaligned_data` is the memory as given, `data` its aligned start*/
    uint8_t * mem = aligned_import_mem(IMPORT_ALIGN);
    g_buf = lv_draw_buf_import(&g_import_ifc, mem + 1, 64 * 4 + IMPORT_ALIGN - 1, 10, 4, LV_COLOR_FORMAT_ARGB8888,
                               LV_STRIDE_AUTO, LV_DRAW_BUF_IMPORT_FLAG_NONE);
    TEST_ASSERT_NOT_NULL(g_buf);
    TEST_ASSERT_EQUAL_PTR(mem + 1, g_buf->unaligned_data);
}

void test_draw_buf_import_of_an_aligned_start_keeps_the_same_pointer(void)
{
    const lv_draw_buf_interface_t * ifc = lv_draw_buf_get_cpu_interface();
    uint8_t * mem = aligned_import_mem(lv_draw_buf_get_align(ifc));
    uint32_t stride = lv_draw_buf_get_stride(ifc, 10, LV_COLOR_FORMAT_ARGB8888);
    g_buf = lv_draw_buf_import(ifc, mem, stride * 4, 10, 4, LV_COLOR_FORMAT_ARGB8888, LV_STRIDE_AUTO,
                               LV_DRAW_BUF_IMPORT_FLAG_NONE);
    TEST_ASSERT_NOT_NULL(g_buf);
    TEST_ASSERT_EQUAL_PTR(mem, g_buf->unaligned_data);
    TEST_ASSERT_EQUAL_PTR(mem, g_buf->data);
}

void test_draw_buf_import_rejects_memory_too_small_after_aligning(void)
{
    uint8_t * mem = aligned_import_mem(IMPORT_ALIGN);
    TEST_ASSERT_NULL(lv_draw_buf_import(&g_import_ifc, mem + 1, 64 * 4 + IMPORT_ALIGN - 2, 10, 4,
                                        LV_COLOR_FORMAT_ARGB8888, LV_STRIDE_AUTO, LV_DRAW_BUF_IMPORT_FLAG_NONE));
    TEST_ASSERT_EQUAL_UINT32(0, g_import_count);
}

void test_draw_buf_import_rejects_memory_without_room_for_the_palette(void)
{
    uint8_t * mem = aligned_import_mem(IMPORT_ALIGN);
    uint32_t size = 16 * 4 + 256 * sizeof(lv_color32_t);
    TEST_ASSERT_NULL(lv_draw_buf_import(&g_import_ifc, mem, size - 1, 10, 4, LV_COLOR_FORMAT_I8, LV_STRIDE_AUTO,
                                        LV_DRAW_BUF_IMPORT_FLAG_NONE));
    TEST_ASSERT_EQUAL_UINT32(0, g_import_count);
}

void test_draw_buf_import_rejects_a_stride_below_the_minimum(void)
{
    uint8_t * mem = aligned_import_mem(IMPORT_ALIGN);
    TEST_ASSERT_NULL(lv_draw_buf_import(&g_import_ifc, mem, 4096, 10, 4, LV_COLOR_FORMAT_ARGB8888, 60,
                                        LV_DRAW_BUF_IMPORT_FLAG_NONE));
    TEST_ASSERT_EQUAL_UINT32(0, g_import_count);
}

/*128 bytes hold 32 pixels, and the interface's stride for 32 pixels is 128 bytes*/
void test_draw_buf_import_accepts_a_larger_aligned_stride(void)
{
    uint8_t * mem = aligned_import_mem(IMPORT_ALIGN);
    g_buf = lv_draw_buf_import(&g_import_ifc, mem, 128 * 4, 10, 4, LV_COLOR_FORMAT_ARGB8888, 128,
                               LV_DRAW_BUF_IMPORT_FLAG_NONE);
    TEST_ASSERT_NOT_NULL(g_buf);
    TEST_ASSERT_EQUAL_UINT32(128, g_import_stride);
    TEST_ASSERT_EQUAL_UINT32(128, g_buf->header.stride);
}

/*80 bytes hold 20 pixels, but the interface's stride for 20 pixels is 128 bytes*/
void test_draw_buf_import_rejects_a_larger_unaligned_stride(void)
{
    uint8_t * mem = aligned_import_mem(IMPORT_ALIGN);
    TEST_ASSERT_NULL(lv_draw_buf_import(&g_import_ifc, mem, 4096, 10, 4, LV_COLOR_FORMAT_ARGB8888, 80,
                                        LV_DRAW_BUF_IMPORT_FLAG_NONE));
    TEST_ASSERT_EQUAL_UINT32(0, g_import_count);
}

void test_draw_buf_import_fails_for_an_interface_that_cant_import(void)
{
    uint8_t * mem = aligned_import_mem(IMPORT_ALIGN);
    TEST_ASSERT_NULL(lv_draw_buf_import(&g_alloc_ifc, mem, 4096, 10, 4, LV_COLOR_FORMAT_ARGB8888, LV_STRIDE_AUTO,
                                        LV_DRAW_BUF_IMPORT_FLAG_NONE));
}

void test_draw_buf_import_read_only_maps_only_for_reading(void)
{
    const lv_draw_buf_interface_t * ifc = lv_draw_buf_get_cpu_interface();
    uint8_t * mem = aligned_import_mem(lv_draw_buf_get_align(ifc));
    g_buf = lv_draw_buf_import(ifc, mem, 4096, 10, 4, LV_COLOR_FORMAT_ARGB8888, LV_STRIDE_AUTO,
                               LV_DRAW_BUF_IMPORT_FLAG_READ_ONLY);
    TEST_ASSERT_NOT_NULL(g_buf);
    lv_draw_buf_mapping_t mapping;

    TEST_ASSERT_EQUAL(LV_RESULT_OK, lv_draw_buf_map(g_buf, NULL, LV_DRAW_BUF_ACCESS_READ, &mapping));
    lv_draw_buf_unmap(&mapping);

    TEST_ASSERT_EQUAL(LV_RESULT_INVALID, lv_draw_buf_map(g_buf, NULL, LV_DRAW_BUF_ACCESS_WRITE, &mapping));
    TEST_ASSERT_NULL(mapping.data);
    TEST_ASSERT_EQUAL(LV_RESULT_INVALID, lv_draw_buf_map(g_buf, NULL, LV_DRAW_BUF_ACCESS_RW, &mapping));
    TEST_ASSERT_NULL(mapping.data);
}

/*An ARGB8888 row of 10 pixels packed: 40 bytes, below the interface's 64*/
#define PACKED_STRIDE (10 * 4)

void test_draw_buf_import_read_only_with_a_small_stride_goes_to_the_unaligned_import(void)
{
    uint8_t * mem = aligned_import_mem(IMPORT_ALIGN);
    g_buf = lv_draw_buf_import(&g_unaligned_ifc, mem, PACKED_STRIDE * 4, 10, 4, LV_COLOR_FORMAT_ARGB8888,
                               PACKED_STRIDE, LV_DRAW_BUF_IMPORT_FLAG_READ_ONLY);
    TEST_ASSERT_NOT_NULL(g_buf);
    TEST_ASSERT_EQUAL_UINT32(0, g_import_count);
    TEST_ASSERT_EQUAL_UINT32(1, g_unaligned_count);
    TEST_ASSERT_EQUAL_PTR(mem, g_unaligned_data);
    TEST_ASSERT_EQUAL_UINT32(PACKED_STRIDE * 4, g_unaligned_data_size);
    TEST_ASSERT_EQUAL_UINT32(10, g_unaligned_w);
    TEST_ASSERT_EQUAL_UINT32(4, g_unaligned_h);
    TEST_ASSERT_EQUAL(LV_COLOR_FORMAT_ARGB8888, g_unaligned_cf);
    TEST_ASSERT_EQUAL_UINT32(PACKED_STRIDE, g_unaligned_stride);
    TEST_ASSERT_EQUAL(LV_DRAW_BUF_IMPORT_FLAG_READ_ONLY, g_unaligned_flags);

    /*The core sets the interface and read-only, like for import_cb*/
    TEST_ASSERT_EQUAL_PTR(&g_unaligned_ifc, g_buf->ifc);
    TEST_ASSERT_TRUE(g_buf->read_only);
}

/*80 bytes hold 20 pixels, but the interface's stride for 20 pixels is 128 bytes*/
void test_draw_buf_import_read_only_with_a_larger_unaligned_stride_goes_to_the_unaligned_import(void)
{
    uint8_t * mem = aligned_import_mem(IMPORT_ALIGN);
    g_buf = lv_draw_buf_import(&g_unaligned_ifc, mem, 80 * 4, 10, 4, LV_COLOR_FORMAT_ARGB8888, 80,
                               LV_DRAW_BUF_IMPORT_FLAG_READ_ONLY);
    TEST_ASSERT_NOT_NULL(g_buf);
    TEST_ASSERT_EQUAL_UINT32(0, g_import_count);
    TEST_ASSERT_EQUAL_UINT32(1, g_unaligned_count);
    TEST_ASSERT_EQUAL_UINT32(80, g_unaligned_stride);
}

/*Read-only memory holds pixels already: moving the start would move the image*/
void test_draw_buf_import_read_only_never_moves_the_start(void)
{
    uint8_t * mem = aligned_import_mem(IMPORT_ALIGN);
    g_buf = lv_draw_buf_import(&g_unaligned_ifc, mem + 1, 64 * 4, 10, 4, LV_COLOR_FORMAT_ARGB8888, 64,
                               LV_DRAW_BUF_IMPORT_FLAG_READ_ONLY);
    TEST_ASSERT_NOT_NULL(g_buf);
    TEST_ASSERT_EQUAL_UINT32(0, g_import_count);
    TEST_ASSERT_EQUAL_UINT32(1, g_unaligned_count);
    TEST_ASSERT_EQUAL_PTR(mem + 1, g_unaligned_data);
    TEST_ASSERT_EQUAL_UINT32(64 * 4, g_unaligned_data_size);
    TEST_ASSERT_EQUAL_UINT32(64, g_unaligned_stride);
}

void test_draw_buf_import_read_only_auto_stride_at_an_unaligned_start_is_the_import_stride(void)
{
    uint8_t * mem = aligned_import_mem(IMPORT_ALIGN);
    g_buf = lv_draw_buf_import(&g_unaligned_ifc, mem + 1, 64 * 4, 10, 4, LV_COLOR_FORMAT_ARGB8888, LV_STRIDE_AUTO,
                               LV_DRAW_BUF_IMPORT_FLAG_READ_ONLY);
    TEST_ASSERT_NOT_NULL(g_buf);
    TEST_ASSERT_EQUAL_UINT32(1, g_unaligned_count);
    TEST_ASSERT_EQUAL_UINT32(64, g_unaligned_stride);
}

void test_draw_buf_import_read_only_that_fits_uses_import_cb(void)
{
    uint8_t * mem = aligned_import_mem(IMPORT_ALIGN);
    g_buf = lv_draw_buf_import(&g_unaligned_ifc, mem, 64 * 4, 10, 4, LV_COLOR_FORMAT_ARGB8888, LV_STRIDE_AUTO,
                               LV_DRAW_BUF_IMPORT_FLAG_READ_ONLY);
    TEST_ASSERT_NOT_NULL(g_buf);
    TEST_ASSERT_EQUAL_UINT32(1, g_import_count);
    TEST_ASSERT_EQUAL_UINT32(0, g_unaligned_count);
}

/*Writes to the caller's memory wouldn't reach a copy*/
void test_draw_buf_import_writable_with_a_small_stride_is_refused(void)
{
    uint8_t * mem = aligned_import_mem(IMPORT_ALIGN);
    TEST_ASSERT_NULL(lv_draw_buf_import(&g_unaligned_ifc, mem, 4096, 10, 4, LV_COLOR_FORMAT_ARGB8888,
                                        PACKED_STRIDE, LV_DRAW_BUF_IMPORT_FLAG_NONE));
    TEST_ASSERT_EQUAL_UINT32(0, g_import_count);
    TEST_ASSERT_EQUAL_UINT32(0, g_unaligned_count);
}

void test_draw_buf_import_writable_unaligned_start_still_moves_up(void)
{
    uint8_t * mem = aligned_import_mem(IMPORT_ALIGN);
    g_buf = lv_draw_buf_import(&g_unaligned_ifc, mem + 1, 64 * 4 + IMPORT_ALIGN - 1, 10, 4, LV_COLOR_FORMAT_ARGB8888,
                               LV_STRIDE_AUTO, LV_DRAW_BUF_IMPORT_FLAG_NONE);
    TEST_ASSERT_NOT_NULL(g_buf);
    TEST_ASSERT_EQUAL_UINT32(1, g_import_count);
    TEST_ASSERT_EQUAL_UINT32(0, g_unaligned_count);
    TEST_ASSERT_EQUAL_PTR(mem + IMPORT_ALIGN, g_import_data);
}

void test_draw_buf_import_read_only_that_doesnt_fit_is_refused_without_an_unaligned_import(void)
{
    uint8_t * mem = aligned_import_mem(IMPORT_ALIGN);
    TEST_ASSERT_NULL(lv_draw_buf_import(&g_import_ifc, mem, 4096, 10, 4, LV_COLOR_FORMAT_ARGB8888, PACKED_STRIDE,
                                        LV_DRAW_BUF_IMPORT_FLAG_READ_ONLY));
    /*Not moved up either*/
    TEST_ASSERT_NULL(lv_draw_buf_import(&g_import_ifc, mem + 1, 4096, 10, 4, LV_COLOR_FORMAT_ARGB8888,
                                        LV_STRIDE_AUTO, LV_DRAW_BUF_IMPORT_FLAG_READ_ONLY));
    TEST_ASSERT_EQUAL_UINT32(0, g_import_count);
}

void test_draw_buf_import_read_only_rejects_a_stride_that_doesnt_hold_the_width(void)
{
    uint8_t * mem = aligned_import_mem(IMPORT_ALIGN);
    TEST_ASSERT_NULL(lv_draw_buf_import(&g_unaligned_ifc, mem, 4096, 10, 4, LV_COLOR_FORMAT_ARGB8888,
                                        PACKED_STRIDE - 1, LV_DRAW_BUF_IMPORT_FLAG_READ_ONLY));
    TEST_ASSERT_EQUAL_UINT32(0, g_unaligned_count);
}

void test_draw_buf_import_read_only_rejects_memory_too_small(void)
{
    uint8_t * mem = aligned_import_mem(IMPORT_ALIGN);
    TEST_ASSERT_NULL(lv_draw_buf_import(&g_unaligned_ifc, mem, PACKED_STRIDE * 4 - 1, 10, 4,
                                        LV_COLOR_FORMAT_ARGB8888, PACKED_STRIDE, LV_DRAW_BUF_IMPORT_FLAG_READ_ONLY));
    TEST_ASSERT_EQUAL_UINT32(0, g_unaligned_count);
}

void test_draw_buf_import_read_only_rejects_memory_without_room_for_the_palette(void)
{
    uint8_t * mem = aligned_import_mem(IMPORT_ALIGN);
    uint32_t size = 10 * 4 + 256 * sizeof(lv_color32_t);
    TEST_ASSERT_NULL(lv_draw_buf_import(&g_unaligned_ifc, mem, size - 1, 10, 4, LV_COLOR_FORMAT_I8, 10,
                                        LV_DRAW_BUF_IMPORT_FLAG_READ_ONLY));
    TEST_ASSERT_EQUAL_UINT32(0, g_unaligned_count);

    g_buf = lv_draw_buf_import(&g_unaligned_ifc, mem, size, 10, 4, LV_COLOR_FORMAT_I8, 10,
                               LV_DRAW_BUF_IMPORT_FLAG_READ_ONLY);
    TEST_ASSERT_NOT_NULL(g_buf);
    TEST_ASSERT_EQUAL_UINT32(1, g_unaligned_count);
}

void test_draw_buf_import_fails_when_the_unaligned_import_refuses(void)
{
    g_unaligned_refuses = true;
    uint8_t * mem = aligned_import_mem(IMPORT_ALIGN);
    TEST_ASSERT_NULL(lv_draw_buf_import(&g_unaligned_ifc, mem, 4096, 10, 4, LV_COLOR_FORMAT_ARGB8888, PACKED_STRIDE,
                                        LV_DRAW_BUF_IMPORT_FLAG_READ_ONLY));
    TEST_ASSERT_EQUAL_UINT32(1, g_unaligned_count);
}

/*A copy belongs to the buffer: the core leaves `imported` to the interface, so free_cb frees the copy*/
void test_draw_buf_import_unaligned_copy_is_owned_by_the_buffer(void)
{
    g_unaligned_copies = true;
    uint8_t * mem = aligned_import_mem(IMPORT_ALIGN);
    for(uint32_t i = 0; i < PACKED_STRIDE * 4; i++) mem[i] = (uint8_t)i;

    lv_draw_buf_t * buf = lv_draw_buf_import(&g_unaligned_ifc, mem, PACKED_STRIDE * 4, 10, 4,
                                             LV_COLOR_FORMAT_ARGB8888, PACKED_STRIDE,
                                             LV_DRAW_BUF_IMPORT_FLAG_READ_ONLY);
    TEST_ASSERT_NOT_NULL(buf);
    TEST_ASSERT_FALSE(buf->imported);
    TEST_ASSERT_TRUE(buf->read_only);

    lv_draw_buf_mapping_t mapping;
    TEST_ASSERT_EQUAL(LV_RESULT_OK, lv_draw_buf_map(buf, NULL, LV_DRAW_BUF_ACCESS_READ, &mapping));
    TEST_ASSERT_TRUE(mapping.data != mem);
    TEST_ASSERT_EQUAL_MEMORY(mem + PACKED_STRIDE * 3, mapping.data + mapping.stride * 3, PACKED_STRIDE);
    lv_draw_buf_unmap(&mapping);

    lv_draw_buf_destroy(buf);
    TEST_ASSERT_EQUAL_UINT32(1, g_free_count);
    TEST_ASSERT_FALSE(g_freed_imported);
}

/*The software renderer reads any layout, so the CPU interface wraps read-only memory as it is*/
static void assert_wraps_read_only_memory_as_it_is(const lv_draw_buf_interface_t * ifc)
{
    /*Unaligned start, packed rows: at least one doesn't fit any interface with an alignment above 1*/
    uint8_t * mem = aligned_import_mem(lv_draw_buf_get_align(ifc)) + 1;
    g_buf = lv_draw_buf_import(ifc, mem, PACKED_STRIDE * 4, 10, 4, LV_COLOR_FORMAT_ARGB8888, PACKED_STRIDE,
                               LV_DRAW_BUF_IMPORT_FLAG_READ_ONLY);
    TEST_ASSERT_NOT_NULL(g_buf);
    TEST_ASSERT_EQUAL_PTR(ifc, g_buf->ifc);
    TEST_ASSERT_TRUE(g_buf->imported);
    TEST_ASSERT_TRUE(g_buf->read_only);
    TEST_ASSERT_EQUAL_UINT32(PACKED_STRIDE, g_buf->header.stride);

    lv_draw_buf_mapping_t mapping;
    lv_area_t area = {2, 3, 2, 3};
    TEST_ASSERT_EQUAL(LV_RESULT_OK, lv_draw_buf_map(g_buf, &area, LV_DRAW_BUF_ACCESS_READ, &mapping));
    TEST_ASSERT_EQUAL_PTR(mem + 3 * PACKED_STRIDE + 2 * 4, mapping.data);
    TEST_ASSERT_EQUAL_UINT32(PACKED_STRIDE, mapping.stride);
    lv_draw_buf_unmap(&mapping);
    /*tearDown destroys the buffer: freeing the static memory would be an ASan error*/
}

void test_draw_buf_cpu_interface_wraps_read_only_memory_as_it_is(void)
{
    assert_wraps_read_only_memory_as_it_is(lv_draw_buf_get_cpu_interface());
}

/*Wraps like lv_draw_buf_from_image() did*/
void test_draw_buf_handlers_interface_wraps_read_only_memory_as_it_is(void)
{
    assert_wraps_read_only_memory_as_it_is(&lv_draw_buf_handlers_interface);
}

void test_draw_buf_cpu_interface_still_refuses_writable_memory_that_doesnt_fit(void)
{
    const lv_draw_buf_interface_t * ifc = lv_draw_buf_get_cpu_interface();
    uint8_t * mem = aligned_import_mem(lv_draw_buf_get_align(ifc));
    uint32_t stride = lv_draw_buf_get_stride(ifc, 10, LV_COLOR_FORMAT_ARGB8888);
    TEST_ASSERT_NULL(lv_draw_buf_import(ifc, mem, 4096, 10, 4, LV_COLOR_FORMAT_ARGB8888, stride - 1,
                                        LV_DRAW_BUF_IMPORT_FLAG_NONE));
}

/*The interface frees the struct, and knows from `imported` to leave the memory alone*/
void test_draw_buf_destroy_frees_an_import_through_the_interface(void)
{
    uint8_t * mem = aligned_import_mem(IMPORT_ALIGN);
    lv_draw_buf_t * buf = lv_draw_buf_import(&g_import_ifc, mem, 64 * 4, 10, 4, LV_COLOR_FORMAT_ARGB8888,
                                             LV_STRIDE_AUTO, LV_DRAW_BUF_IMPORT_FLAG_NONE);
    TEST_ASSERT_NOT_NULL(buf);

    lv_draw_buf_destroy(buf);
    TEST_ASSERT_EQUAL_UINT32(1, g_free_count);
    TEST_ASSERT_EQUAL_PTR(buf, g_freed_buf);
    TEST_ASSERT_TRUE(g_freed_imported);
}

/*The interface clears the part of the area inside the buffer; the core only counts the write*/
void test_draw_buf_clear_goes_through_the_interface(void)
{
    g_buf = create_filled_buf(&g_blit_ifc, 10, 8, LV_COLOR_FORMAT_ARGB8888, 0xff);
    uint32_t write_count = g_buf->write_count;

    lv_area_t area = {-5, 2, 4, 3};
    lv_draw_buf_clear(g_buf, &area);

    TEST_ASSERT_EQUAL_UINT32(1, g_clear_count);
    lv_area_t clipped = {0, 2, 4, 3};
    TEST_ASSERT_EQUAL_MEMORY(&clipped, &g_clear_area, sizeof(lv_area_t));
    TEST_ASSERT_EQUAL_UINT32(write_count + 1, g_buf->write_count);
    TEST_ASSERT_EQUAL_HEX32(0xffffffff, argb8888_px(g_buf, 0, 2));
}

void test_draw_buf_clear_zeroes_the_area_when_the_interface_declines(void)
{
    g_buf = create_filled_buf(&g_blit_ifc, 10, 8, LV_COLOR_FORMAT_ARGB8888, 0xff);
    g_op_result = LV_RESULT_INVALID;

    lv_area_t area = {2, 2, 4, 3};
    lv_draw_buf_clear(g_buf, &area);

    TEST_ASSERT_EQUAL_UINT32(1, g_clear_count);
    TEST_ASSERT_EQUAL_HEX32(0, argb8888_px(g_buf, 2, 2));
    TEST_ASSERT_EQUAL_HEX32(0, argb8888_px(g_buf, 4, 3));
    TEST_ASSERT_EQUAL_HEX32(0xffffffff, argb8888_px(g_buf, 1, 2));
    TEST_ASSERT_EQUAL_HEX32(0xffffffff, argb8888_px(g_buf, 5, 3));
    TEST_ASSERT_EQUAL_HEX32(0xffffffff, argb8888_px(g_buf, 2, 4));
}

/*Without clear_cb the core clears the part of the area inside the buffer*/
void test_draw_buf_clear_without_clear_cb_clips_the_area(void)
{
    g_buf = create_recording_buf(10, 8, LV_COLOR_FORMAT_ARGB8888);
    lv_memset(g_buf->data, 0xff, g_buf->data_size);

    lv_area_t area = {-5, 2, 4, 3};
    lv_draw_buf_clear(g_buf, &area);

    TEST_ASSERT_EQUAL_HEX32(0, argb8888_px(g_buf, 0, 2));
    TEST_ASSERT_EQUAL_HEX32(0, argb8888_px(g_buf, 4, 3));
    TEST_ASSERT_EQUAL_HEX32(0xffffffff, argb8888_px(g_buf, 5, 2));
}

void test_draw_buf_clear_skips_an_area_outside_the_buffer(void)
{
    g_buf = create_filled_buf(&g_blit_ifc, 10, 8, LV_COLOR_FORMAT_ARGB8888, 0xff);
    uint32_t write_count = g_buf->write_count;

    lv_area_t area = {20, 20, 30, 30};
    lv_draw_buf_clear(g_buf, &area);

    TEST_ASSERT_EQUAL_UINT32(0, g_clear_count);
    TEST_ASSERT_EQUAL_UINT32(write_count, g_buf->write_count);
}

void test_draw_buf_clear_leaves_a_read_only_import_alone(void)
{
    uint8_t * mem = aligned_import_mem(lv_draw_buf_get_align(&g_blit_ifc));
    lv_memset(mem, 0xff, 10 * 4 * 8);
    g_buf = lv_draw_buf_import(&g_blit_ifc, mem, 4096, 10, 8, LV_COLOR_FORMAT_ARGB8888, LV_STRIDE_AUTO,
                               LV_DRAW_BUF_IMPORT_FLAG_READ_ONLY);
    TEST_ASSERT_NOT_NULL(g_buf);
    g_op_result = LV_RESULT_INVALID;

    lv_draw_buf_clear(g_buf, NULL);

    TEST_ASSERT_EQUAL_UINT32(0, g_clear_count);
    TEST_ASSERT_EQUAL_HEX32(0xffffffff, argb8888_px(g_buf, 0, 0));
}

/*NULL areas reach the interface as whole buffers; the core only counts the write*/
void test_draw_buf_copy_goes_through_the_interface(void)
{
    g_buf = create_filled_buf(&g_blit_ifc, 10, 8, LV_COLOR_FORMAT_ARGB8888, 0xff);
    lv_draw_buf_t * src = g_purpose_bufs[0] = create_filled_buf(&g_blit_ifc, 4, 3, LV_COLOR_FORMAT_ARGB8888, 0x11);
    uint32_t write_count = g_buf->write_count;

    lv_area_t dest_area = {2, 1, 5, 3};
    lv_draw_buf_copy(g_buf, &dest_area, src, NULL);

    TEST_ASSERT_EQUAL_UINT32(1, g_copy_count);
    lv_area_t src_area = {0, 0, 3, 2};
    TEST_ASSERT_EQUAL_MEMORY(&dest_area, &g_copy_dest_area, sizeof(lv_area_t));
    TEST_ASSERT_EQUAL_MEMORY(&src_area, &g_copy_src_area, sizeof(lv_area_t));
    TEST_ASSERT_EQUAL_UINT32(write_count + 1, g_buf->write_count);
    TEST_ASSERT_EQUAL_HEX32(0xffffffff, argb8888_px(g_buf, 2, 1));
}

void test_draw_buf_copy_copies_the_rows_when_the_interface_declines(void)
{
    g_buf = create_filled_buf(&g_blit_ifc, 10, 8, LV_COLOR_FORMAT_ARGB8888, 0xff);
    lv_draw_buf_t * src = g_purpose_bufs[0] = create_filled_buf(&g_blit_ifc, 4, 3, LV_COLOR_FORMAT_ARGB8888, 0x11);
    g_op_result = LV_RESULT_INVALID;

    lv_area_t dest_area = {2, 1, 5, 3};
    lv_draw_buf_copy(g_buf, &dest_area, src, NULL);

    TEST_ASSERT_EQUAL_UINT32(1, g_copy_count);
    TEST_ASSERT_EQUAL_HEX32(0x11111111, argb8888_px(g_buf, 2, 1));
    TEST_ASSERT_EQUAL_HEX32(0x11111111, argb8888_px(g_buf, 5, 3));
    TEST_ASSERT_EQUAL_HEX32(0xffffffff, argb8888_px(g_buf, 1, 1));
    TEST_ASSERT_EQUAL_HEX32(0xffffffff, argb8888_px(g_buf, 6, 3));
    TEST_ASSERT_EQUAL_HEX32(0xffffffff, argb8888_px(g_buf, 2, 4));
}

/*copy_cb only knows its own buffers*/
void test_draw_buf_copy_between_interfaces_maps_both_buffers(void)
{
    g_buf = create_filled_buf(&g_blit_ifc, 4, 3, LV_COLOR_FORMAT_ARGB8888, 0xff);
    lv_draw_buf_t * src = g_purpose_bufs[0] = create_filled_buf(lv_draw_buf_get_cpu_interface(), 4, 3,
                                                                LV_COLOR_FORMAT_ARGB8888, 0x11);

    lv_draw_buf_copy(g_buf, NULL, src, NULL);

    TEST_ASSERT_EQUAL_UINT32(0, g_copy_count);
    TEST_ASSERT_EQUAL_HEX32(0x11111111, argb8888_px(g_buf, 0, 0));
    TEST_ASSERT_EQUAL_HEX32(0x11111111, argb8888_px(g_buf, 3, 2));
}

void test_draw_buf_copy_leaves_a_read_only_dest_alone(void)
{
    uint8_t * mem = aligned_import_mem(lv_draw_buf_get_align(&g_blit_ifc));
    lv_memset(mem, 0xff, 4 * 4 * 3);
    g_buf = lv_draw_buf_import(&g_blit_ifc, mem, 4096, 4, 3, LV_COLOR_FORMAT_ARGB8888, LV_STRIDE_AUTO,
                               LV_DRAW_BUF_IMPORT_FLAG_READ_ONLY);
    TEST_ASSERT_NOT_NULL(g_buf);
    lv_draw_buf_t * src = g_purpose_bufs[0] = create_filled_buf(&g_blit_ifc, 4, 3, LV_COLOR_FORMAT_ARGB8888, 0x11);
    g_op_result = LV_RESULT_INVALID;

    lv_draw_buf_copy(g_buf, NULL, src, NULL);

    TEST_ASSERT_EQUAL_UINT32(0, g_copy_count);
    TEST_ASSERT_EQUAL_HEX32(0xffffffff, argb8888_px(g_buf, 0, 0));
}

void test_draw_buf_copy_to_the_whole_dest_copies_the_palette(void)
{
    g_buf = create_filled_buf(lv_draw_buf_get_cpu_interface(), 8, 2, LV_COLOR_FORMAT_I8, 0);
    lv_draw_buf_t * src = g_purpose_bufs[0] = create_filled_buf(lv_draw_buf_get_cpu_interface(), 8, 2,
                                                                LV_COLOR_FORMAT_I8, 0);
    lv_draw_buf_set_palette(src, 1, lv_color32_make(0x10, 0x20, 0x30, 0x40));

    lv_draw_buf_copy(g_buf, NULL, src, NULL);

    TEST_ASSERT_EQUAL_MEMORY(&((lv_color32_t *)src->data)[1], &((lv_color32_t *)g_buf->data)[1],
                             sizeof(lv_color32_t));
}

/*Part of the dest keeps the dest's palette, which its other pixels index*/
void test_draw_buf_copy_to_part_of_the_dest_keeps_its_palette(void)
{
    g_buf = create_filled_buf(lv_draw_buf_get_cpu_interface(), 8, 2, LV_COLOR_FORMAT_I8, 0);
    lv_draw_buf_t * src = g_purpose_bufs[0] = create_filled_buf(lv_draw_buf_get_cpu_interface(), 8, 1,
                                                                LV_COLOR_FORMAT_I8, 0);
    lv_draw_buf_set_palette(src, 1, lv_color32_make(0x10, 0x20, 0x30, 0x40));

    lv_area_t dest_area = {0, 0, 7, 0};
    lv_draw_buf_copy(g_buf, &dest_area, src, NULL);

    lv_color32_t zero = {0};
    TEST_ASSERT_EQUAL_MEMORY(&zero, &((lv_color32_t *)g_buf->data)[1], sizeof(lv_color32_t));
}

void test_draw_buf_import_copy_copies_memory_that_does_not_fit_into_a_buffer_of_its_own(void)
{
    /*The CPU interface with rows padded to 16 pixels, copying what doesn't fit. Static: tearDown frees the buffer
     *through it*/
    static lv_draw_buf_interface_t ifc;
    ifc = lv_draw_buf_cpu_interface;
    ifc.stride_cb = import_stride_16px_cb;
    ifc.import_unaligned_cb = lv_draw_buf_import_copy;

    /*10 RGB565 pixels packed in 20 bytes: below the 32-byte import stride*/
    static uint8_t src[20 * 4];
    for(uint32_t i = 0; i < sizeof(src); i++) src[i] = (uint8_t)i;

    g_buf = lv_draw_buf_import(&ifc, src, sizeof(src), 10, 4, LV_COLOR_FORMAT_RGB565, 20,
                               LV_DRAW_BUF_IMPORT_FLAG_READ_ONLY);
    TEST_ASSERT_NOT_NULL(g_buf);

    TEST_ASSERT_FALSE(g_buf->imported);
    TEST_ASSERT_TRUE(g_buf->data < src || g_buf->data >= src + sizeof(src));
    for(uint32_t y = 0; y < 4; y++) {
        TEST_ASSERT_EQUAL_MEMORY(src + y * 20, lv_draw_buf_goto_xy(g_buf, 0, y), 20);
    }
}

/*The alpha plane of RGB565A8 follows the pixel rows, its rows `stride / 2` bytes apart*/
static uint8_t rgb565a8_alpha(const lv_draw_buf_t * buf, int32_t x, int32_t y)
{
    uint32_t stride = buf->header.stride;
    return buf->data[stride * buf->header.h + y * (stride / 2) + x];
}

void test_draw_buf_copy_copies_the_alpha_plane_of_rgb565a8(void)
{
    g_buf = create_filled_buf(lv_draw_buf_get_cpu_interface(), 10, 8, LV_COLOR_FORMAT_RGB565A8, 0xff);
    lv_draw_buf_t * src = g_purpose_bufs[0] = create_filled_buf(lv_draw_buf_get_cpu_interface(), 4, 3,
                                                                LV_COLOR_FORMAT_RGB565A8, 0x11);

    lv_area_t dest_area = {2, 1, 5, 3};
    lv_draw_buf_copy(g_buf, &dest_area, src, NULL);

    TEST_ASSERT_EQUAL_HEX8(0x11, rgb565a8_alpha(g_buf, 2, 1));
    TEST_ASSERT_EQUAL_HEX8(0x11, rgb565a8_alpha(g_buf, 5, 3));
    TEST_ASSERT_EQUAL_HEX8(0xff, rgb565a8_alpha(g_buf, 6, 3));
}

void test_draw_buf_clear_clears_the_alpha_plane_of_rgb565a8(void)
{
    g_buf = create_filled_buf(lv_draw_buf_get_cpu_interface(), 10, 8, LV_COLOR_FORMAT_RGB565A8, 0xff);

    lv_area_t area = {2, 1, 5, 3};
    lv_draw_buf_clear(g_buf, &area);

    TEST_ASSERT_EQUAL_HEX8(0, rgb565a8_alpha(g_buf, 2, 1));
    TEST_ASSERT_EQUAL_HEX8(0, rgb565a8_alpha(g_buf, 5, 3));
    TEST_ASSERT_EQUAL_HEX8(0xff, rgb565a8_alpha(g_buf, 6, 3));
}

/*An interface on CPU memory with rows padded to 16 pixels and its own alignment, built from the CPU helpers, like a
 *GPU unit's interface whose memory the CPU allocates. 256 bytes isn't a multiple of LV_DRAW_BUF_ALIGN in the test
 *configurations*/
#define CPU_MEM_ALIGN 256

static const lv_draw_buf_interface_t g_cpu_mem_ifc = {
    .alloc_image_cb = lv_draw_buf_cpu_alloc,
    .import_cb = lv_draw_buf_cpu_import,
    .stride_cb = import_stride_16px_cb,
    .align = CPU_MEM_ALIGN,
    .import_unaligned_cb = lv_draw_buf_import_copy,
    .free_cb = lv_draw_buf_cpu_free,
    .map_cb = lv_draw_buf_cpu_map,
};

/*The same without a layout of its own*/
static const lv_draw_buf_interface_t g_cpu_mem_default_ifc = {
    .alloc_image_cb = lv_draw_buf_cpu_alloc,
    .import_cb = lv_draw_buf_cpu_import,
    .free_cb = lv_draw_buf_cpu_free,
    .map_cb = lv_draw_buf_cpu_map,
};

void test_draw_buf_cpu_alloc_takes_the_stride_and_alignment_from_the_interface(void)
{
    g_buf = lv_draw_buf_create_image(&g_cpu_mem_ifc, 10, 4, LV_COLOR_FORMAT_RGB565);
    TEST_ASSERT_NOT_NULL(g_buf);

    TEST_ASSERT_EQUAL_PTR(&g_cpu_mem_ifc, g_buf->ifc);
    TEST_ASSERT_EQUAL_UINT32(32, g_buf->header.stride);     /*10 RGB565 pixels padded to 16*/
    TEST_ASSERT_EQUAL_UINT32(0, (lv_uintptr_t)g_buf->data % CPU_MEM_ALIGN);
    TEST_ASSERT_GREATER_OR_EQUAL_UINT32(32 * 4, g_buf->data_size);
}

void test_draw_buf_cpu_alloc_defaults_to_the_draw_buf_stride_and_alignment(void)
{
    g_buf = lv_draw_buf_create_image(&g_cpu_mem_default_ifc, 10, 4, LV_COLOR_FORMAT_RGB565);
    TEST_ASSERT_NOT_NULL(g_buf);

    TEST_ASSERT_EQUAL_UINT32(LV_DRAW_BUF_STRIDE(10, LV_COLOR_FORMAT_RGB565), g_buf->header.stride);
    TEST_ASSERT_EQUAL_UINT32(0, (lv_uintptr_t)g_buf->data % LV_DRAW_BUF_ALIGN);
}

void test_draw_buf_cpu_free_frees_the_memory_of_an_allocated_buffer(void)
{
    /*Destroyed in tearDown: the sanitizer reports a leak if the memory stays*/
    g_buf = lv_draw_buf_create_image(&g_cpu_mem_ifc, 10, 4, LV_COLOR_FORMAT_RGB565);
    TEST_ASSERT_NOT_NULL(g_buf);
    TEST_ASSERT_FALSE(g_buf->imported);
}

void test_draw_buf_cpu_free_keeps_the_memory_of_an_imported_buffer(void)
{
    /*On the heap and freed in tearDown after the buffer: the sanitizer reports a double free if destroying the
     *buffer freed it*/
    const uint32_t stride = import_stride_16px_cb(&g_cpu_mem_ifc, 10, LV_COLOR_FORMAT_RGB565);
    const uint32_t size = lv_draw_buf_get_import_size(&g_cpu_mem_ifc, 10, 4, LV_COLOR_FORMAT_RGB565);
    g_heap_mem = lv_malloc(size);
    TEST_ASSERT_NOT_NULL(g_heap_mem);

    g_buf = lv_draw_buf_import(&g_cpu_mem_ifc, g_heap_mem, size, 10, 4, LV_COLOR_FORMAT_RGB565, stride,
                               LV_DRAW_BUF_IMPORT_FLAG_NONE);
    TEST_ASSERT_NOT_NULL(g_buf);
    TEST_ASSERT_TRUE(g_buf->imported);
}

void test_draw_buf_cpu_free_frees_the_copy_of_an_unaligned_import(void)
{
    /*10 RGB565 pixels packed in 20 bytes: below the 32-byte import stride, so copied. Destroyed in tearDown: the
     *sanitizer reports a leak if the copy stays*/
    static uint8_t src[20 * 4];
    g_buf = lv_draw_buf_import(&g_cpu_mem_ifc, src, sizeof(src), 10, 4, LV_COLOR_FORMAT_RGB565, 20,
                               LV_DRAW_BUF_IMPORT_FLAG_READ_ONLY);
    TEST_ASSERT_NOT_NULL(g_buf);
    TEST_ASSERT_FALSE(g_buf->imported);
}


/* A buffer that only has a header: the content size depends on nothing else */
static uint32_t content_size_of(uint32_t w, uint32_t h, lv_color_format_t cf, uint32_t stride)
{
    lv_draw_buf_t buf;
    lv_memzero(&buf, sizeof(buf));
    buf.header.w = w;
    buf.header.h = h;
    buf.header.cf = cf;
    buf.header.stride = stride;
    return lv_draw_buf_get_content_size(&buf);
}

void test_draw_buf_content_size_is_the_rows_of_the_header(void)
{
    TEST_ASSERT_EQUAL_UINT32(44 * 3, content_size_of(10, 3, LV_COLOR_FORMAT_ARGB8888, 44));
}

void test_draw_buf_content_size_is_not_rounded_up(void)
{
    TEST_ASSERT_EQUAL_UINT32(3, content_size_of(3, 1, LV_COLOR_FORMAT_A8, 3));
}

void test_draw_buf_content_size_includes_the_palette(void)
{
    TEST_ASSERT_EQUAL_UINT32(16 * 4 + 5 * 2, content_size_of(10, 2, LV_COLOR_FORMAT_I4, 5));
    TEST_ASSERT_EQUAL_UINT32(2 * 4 + 2 * 3, content_size_of(10, 3, LV_COLOR_FORMAT_I1, 2));
}

void test_draw_buf_content_size_includes_the_alpha_plane(void)
{
    TEST_ASSERT_EQUAL_UINT32(20 * 4 + 10 * 4, content_size_of(10, 4, LV_COLOR_FORMAT_RGB565A8, 20));
}

void test_draw_buf_allocation_size_is_the_content_size_rounded_up(void)
{
    g_buf = lv_draw_buf_create_image(lv_draw_buf_get_cpu_interface(), 7, 3, LV_COLOR_FORMAT_RGB888);
    TEST_ASSERT_NOT_NULL(g_buf);
    const uint32_t content = lv_draw_buf_get_content_size(g_buf);
    TEST_ASSERT_EQUAL_UINT32(g_buf->header.stride * 3, content);
    TEST_ASSERT_EQUAL_UINT32(LV_ROUND_UP(content, LV_DRAW_BUF_ALIGN),
                             lv_draw_buf_calculate_size(7, 3, LV_COLOR_FORMAT_RGB888, g_buf->header.stride));
}

#endif
