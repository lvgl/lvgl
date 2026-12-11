/**
 * @file lv_draw_buf.c
 *
 */

/*********************
 *      INCLUDES
 *********************/
#include "lv_draw_buf_private.h"
#include "../core/lv_global.h"
#include "../misc/lv_area_private.h"
#include "convert/lv_draw_buf_convert.h"

/*********************
 *      DEFINES
 *********************/
#define default_handlers LV_GLOBAL_DEFAULT()->draw_buf_handlers
#define font_draw_buf_handlers LV_GLOBAL_DEFAULT()->font_draw_buf_handlers
#define image_cache_draw_buf_handlers LV_GLOBAL_DEFAULT()->image_cache_draw_buf_handlers
#define cpu_draw_buf_handlers LV_GLOBAL_DEFAULT()->cpu_draw_buf_handlers

/**********************
 *      TYPEDEFS
 **********************/
typedef void (*dcache_op_t)(uint8_t * addr, size_t size);

/**********************
 *  STATIC PROTOTYPES
 **********************/
static uint32_t content_size(uint32_t h, lv_color_format_t cf, uint32_t stride);
static void * buf_malloc(size_t size, lv_color_format_t color_format);
static void buf_free(void * buf);
static void * buf_align(void * buf, lv_color_format_t color_format);
static void * draw_buf_malloc(const lv_draw_buf_handlers_t * handler, size_t size_bytes,
                              lv_color_format_t color_format);
static uint32_t width_to_stride(uint32_t w, lv_color_format_t color_format);
static void draw_buf_get_full_area(const lv_draw_buf_t * draw_buf, lv_area_t * full_area);
static void dcache_clean_op(uint8_t * addr, size_t size);
static void dcache_invalidate_op(uint8_t * addr, size_t size);
static void dcache_buf_ranges(const lv_draw_buf_t * draw_buf, const lv_area_t * area, dcache_op_t op);
static void dcache_rows(uint8_t * base, uint32_t stride, uint32_t bpp, int32_t w, const lv_area_t * area,
                        dcache_op_t op);

static lv_draw_buf_t * create(const lv_draw_buf_interface_t * ifc, lv_draw_buf_interface_alloc_cb_t alloc_cb,
                              uint32_t width, uint32_t height, lv_color_format_t cf);

static lv_draw_buf_t * import_aligned(const lv_draw_buf_interface_t * ifc, void * data, uint32_t data_size,
                                      uint32_t w, uint32_t h, lv_color_format_t cf, uint32_t stride,
                                      lv_draw_buf_import_flag_t flags);

static lv_draw_buf_t * import_unaligned(const lv_draw_buf_interface_t * ifc, void * data, uint32_t data_size,
                                        uint32_t w, uint32_t h, lv_color_format_t cf, uint32_t stride,
                                        lv_draw_buf_import_flag_t flags);

static uint32_t lcm(uint32_t a, uint32_t b);

/**********************
 *  STATIC VARIABLES
 **********************/

/**********************
 *      MACROS
 **********************/

/**********************
 *   GLOBAL FUNCTIONS
 **********************/

void lv_draw_buf_init_handlers(void)
{
    lv_draw_buf_init_with_default_handlers(&default_handlers);
    lv_draw_buf_init_with_default_handlers(&font_draw_buf_handlers);
    lv_draw_buf_init_with_default_handlers(&image_cache_draw_buf_handlers);
    lv_draw_buf_init_with_default_handlers(&cpu_draw_buf_handlers);
}

void lv_draw_buf_init_with_default_handlers(lv_draw_buf_handlers_t * handlers)
{
    LV_CHECK_ARG(handlers != NULL, return);

    lv_draw_buf_handlers_init(handlers, buf_malloc, buf_free, NULL, buf_align, NULL, NULL, width_to_stride);
}

void lv_draw_buf_handlers_init(lv_draw_buf_handlers_t * handlers,
                               lv_draw_buf_malloc_cb_t buf_malloc_cb,
                               lv_draw_buf_free_cb_t buf_free_cb,
                               lv_draw_buf_copy_cb_t buf_copy_cb,
                               lv_draw_buf_align_cb_t align_pointer_cb,
                               lv_draw_buf_cache_operation_cb_t invalidate_cache_cb,
                               lv_draw_buf_cache_operation_cb_t flush_cache_cb,
                               lv_draw_buf_width_to_stride_cb_t width_to_stride_cb)
{
    LV_CHECK_ARG(handlers != NULL, return);

    lv_memzero(handlers, sizeof(lv_draw_buf_handlers_t));
    handlers->buf_malloc_cb = buf_malloc_cb;
    handlers->buf_free_cb = buf_free_cb;
    handlers->buf_copy_cb = buf_copy_cb;
    handlers->align_pointer_cb = align_pointer_cb;
    handlers->invalidate_cache_cb = invalidate_cache_cb;
    handlers->flush_cache_cb = flush_cache_cb;
    handlers->width_to_stride_cb = width_to_stride_cb;
}

lv_draw_buf_handlers_t * lv_draw_buf_get_handlers(void)
{
    return &default_handlers;
}

lv_draw_buf_handlers_t * lv_draw_buf_get_font_handlers(void)
{
    return &font_draw_buf_handlers;
}

lv_draw_buf_handlers_t * lv_draw_buf_get_image_handlers(void)
{
    return &image_cache_draw_buf_handlers;
}

uint32_t lv_draw_buf_width_to_stride(uint32_t w, lv_color_format_t color_format)
{
    return lv_draw_buf_width_to_stride_ex(&default_handlers, w, color_format);
}

uint32_t lv_draw_buf_width_to_stride_ex(const lv_draw_buf_handlers_t * handlers, uint32_t w,
                                        lv_color_format_t color_format)
{
    LV_CHECK_ARG(handlers != NULL, return 0);

    if(handlers->width_to_stride_cb) return handlers->width_to_stride_cb(w, color_format);
    else return 0;
}

void * lv_draw_buf_align(void * buf, lv_color_format_t color_format)
{
    LV_CHECK_ARG(buf != NULL, return NULL);

    return lv_draw_buf_align_ex(&default_handlers, buf, color_format);
}

void * lv_draw_buf_align_ex(const lv_draw_buf_handlers_t * handlers, void * buf, lv_color_format_t color_format)
{
    LV_CHECK_ARG(handlers != NULL, return NULL);
    LV_CHECK_ARG(buf != NULL, return NULL);

    if(handlers->align_pointer_cb) return handlers->align_pointer_cb(buf, color_format);
    else return NULL;
}

void lv_draw_buf_invalidate_cache(const lv_draw_buf_t * draw_buf, const lv_area_t * area)
{
    LV_CHECK_ARG(draw_buf != NULL, return);
    LV_CHECK_ARG(draw_buf->handlers != NULL, return);

    const lv_draw_buf_handlers_t * handlers = draw_buf->handlers;
    if(!handlers->invalidate_cache_cb) {
        return;
    }

    LV_PROFILER_DRAW_BEGIN;

    lv_area_t full;
    if(area == NULL) {
        draw_buf_get_full_area(draw_buf, &full);
        area = &full;
    }

    handlers->invalidate_cache_cb(draw_buf, area);
    LV_PROFILER_DRAW_END;
}

void lv_draw_buf_flush_cache(const lv_draw_buf_t * draw_buf, const lv_area_t * area)
{
    LV_CHECK_ARG(draw_buf != NULL, return);
    LV_CHECK_ARG(draw_buf->handlers != NULL, return);

    const lv_draw_buf_handlers_t * handlers = draw_buf->handlers;
    if(!handlers->flush_cache_cb) {
        return;
    }

    LV_PROFILER_DRAW_BEGIN;

    lv_area_t full;
    if(area == NULL) {
        draw_buf_get_full_area(draw_buf, &full);
        area = &full;
    }

    handlers->flush_cache_cb(draw_buf, area);
    LV_PROFILER_DRAW_END;
}

void lv_draw_buf_clear(lv_draw_buf_t * draw_buf, const lv_area_t * a)
{
    LV_CHECK_ARG(draw_buf != NULL, return);
    LV_PROFILER_DRAW_BEGIN;
    if(draw_buf->read_only) {
        LV_PROFILER_DRAW_END;
        return;
    }

    lv_area_t area;
    draw_buf_get_full_area(draw_buf, &area);
    if(a && !lv_area_intersect(&area, &area, a)) {
        LV_PROFILER_DRAW_END;
        return;
    }

    if(draw_buf->ifc->clear_cb && draw_buf->ifc->clear_cb(draw_buf->ifc, draw_buf, &area) == LV_RESULT_OK) {
        draw_buf->write_count++;
        LV_PROFILER_DRAW_END;
        return;
    }
    lv_draw_buf_mapping_t mapping;

    if(lv_draw_buf_map(draw_buf, &area, LV_DRAW_BUF_ACCESS_WRITE, &mapping) != LV_RESULT_OK) {
        LV_PROFILER_DRAW_END;
        return;
    }
    lv_draw_buf_data_clear(mapping.data, mapping.stride, mapping.cf,
                           lv_area_get_width(&area), lv_area_get_height(&area));

    /* separate alpha is stored for RGB565A8*/
    if(mapping.alpha) {
        lv_draw_buf_data_clear(mapping.alpha, mapping.stride / 2, LV_COLOR_FORMAT_A8,
                               lv_area_get_width(&area), lv_area_get_height(&area));
    }
    lv_draw_buf_unmap(&mapping);
    LV_PROFILER_DRAW_END;
}

void lv_draw_buf_clear_ex(lv_draw_buf_t * draw_buf, const lv_area_t * a, lv_layer_t * layer)
{
    LV_CHECK_ARG(draw_buf != NULL, return);

    LV_PROFILER_DRAW_BEGIN;
    /* TODO(v10): remove the layer check here once `draw_buf_clear` is standardized properly */
    if(layer != NULL && draw_buf->handlers && draw_buf->handlers->buf_clear_cb) {
        draw_buf->handlers->buf_clear_cb(draw_buf, a, layer);
        LV_PROFILER_DRAW_END;
        return;
    }
    lv_draw_buf_clear(draw_buf, a);
    LV_PROFILER_DRAW_END;
}

lv_result_t lv_draw_buf_init(lv_draw_buf_t * draw_buf, uint32_t w, uint32_t h, lv_color_format_t cf, uint32_t stride,
                             void * data, uint32_t data_size)
{

    LV_CHECK_ARG(draw_buf != NULL, return LV_RESULT_INVALID);
    LV_CHECK_ARG(data != NULL || (w * h == 0), return LV_RESULT_INVALID);
    lv_memzero(draw_buf, sizeof(lv_draw_buf_t));

    if(stride == LV_STRIDE_AUTO) stride = lv_draw_buf_width_to_stride(w, cf);

    LV_CHECK_ARG_FORMAT_MSG(data_size >= stride * h,
                            return LV_RESULT_INVALID,
                            "Data size too small, required: %" LV_PRId32 ", provided: %" LV_PRId32,
                            stride * h, data_size);

    lv_image_header_t * header = &draw_buf->header;
    header->w = w;
    header->h = h;
    header->cf = cf;
    header->stride = stride;
    header->flags = 0;
    header->magic = LV_IMAGE_HEADER_MAGIC;

    draw_buf->data = data;
    draw_buf->unaligned_data = data;
    draw_buf->handlers = &default_handlers;
    draw_buf->data_size = data_size;
    draw_buf->ifc = &lv_draw_buf_handlers_interface;
    if(data != NULL && lv_draw_buf_align(data, cf) != draw_buf->unaligned_data) {
        LV_LOG_INFO("Data is not aligned, ignored");
    }
    return LV_RESULT_OK;
}

lv_draw_buf_t * lv_draw_buf_create(uint32_t w, uint32_t h, lv_color_format_t cf, uint32_t stride)
{
    return lv_draw_buf_create_ex(&default_handlers, w, h, cf, stride);
}

lv_draw_buf_t * lv_draw_buf_create_ex(const lv_draw_buf_handlers_t * handlers, uint32_t w, uint32_t h,
                                      lv_color_format_t cf, uint32_t stride)
{
    LV_CHECK_ARG(handlers != NULL, return NULL);

    LV_PROFILER_DRAW_BEGIN;
    lv_draw_buf_t * draw_buf = lv_malloc_zeroed(sizeof(lv_draw_buf_t));
    LV_ASSERT_MALLOC(draw_buf);
    if(draw_buf == NULL) {
        LV_PROFILER_DRAW_END;
        return NULL;
    }
    if(stride == LV_STRIDE_AUTO) stride = lv_draw_buf_width_to_stride(w, cf);

    uint32_t size = lv_draw_buf_calculate_size(w, h, cf, stride);

    void * buf = draw_buf_malloc(handlers, size, cf);
    /*Do not assert here as LVGL or the app might just want to try creating a draw_buf*/
    if(buf == NULL) {
        LV_LOG_WARN("No memory: %"LV_PRIu32"x%"LV_PRIu32", cf: %d, stride: %"LV_PRIu32", %"LV_PRIu32"Byte, ",
                    w, h, cf, stride, size);
        lv_free(draw_buf);
        LV_PROFILER_DRAW_END;
        return NULL;
    }

    draw_buf->header.w = w;
    draw_buf->header.h = h;
    draw_buf->header.cf = cf;
    draw_buf->header.flags = LV_IMAGE_FLAGS_MODIFIABLE | LV_IMAGE_FLAGS_ALLOCATED;
    draw_buf->header.stride = stride;
    draw_buf->header.magic = LV_IMAGE_HEADER_MAGIC;
    draw_buf->data = lv_draw_buf_align_ex(handlers, buf, cf);
    draw_buf->unaligned_data = buf;
    draw_buf->data_size = size;
    draw_buf->handlers = handlers;
    draw_buf->ifc = &lv_draw_buf_handlers_interface;
    LV_PROFILER_DRAW_END;
    return draw_buf;
}

lv_draw_buf_t * lv_draw_buf_cpu_alloc(const lv_draw_buf_interface_t * ifc, uint32_t w, uint32_t h, lv_color_format_t cf)
{
    lv_draw_buf_t * draw_buf = lv_malloc_zeroed(sizeof(lv_draw_buf_t));
    if(draw_buf == NULL) {
        return NULL;
    }

    const uint32_t stride = lv_draw_buf_get_import_stride(ifc, w, cf);
    const uint32_t line_size = lv_dcache_get_line_size();
    const uint32_t align = lcm(lv_draw_buf_get_import_align(ifc), line_size);
    const uint32_t size = LV_ROUND_UP(lv_draw_buf_calculate_size(w, h, cf, stride), line_size);

    void * unaligned = lv_malloc(size + align - 1);
    /*Do not assert here as LVGL or the app might just want to try creating a draw_buf*/
    if(unaligned == NULL) {
        LV_LOG_WARN("No memory: %"LV_PRIu32"x%"LV_PRIu32", cf: %d, stride: %"LV_PRIu32", %"LV_PRIu32"Byte, ",
                    w, h, cf, stride, size);
        lv_free(draw_buf);
        return NULL;
    }

    draw_buf->header.w = w;
    draw_buf->header.h = h;
    draw_buf->header.cf = cf;
    draw_buf->header.flags = LV_IMAGE_FLAGS_MODIFIABLE | LV_IMAGE_FLAGS_ALLOCATED;
    draw_buf->header.stride = stride;
    draw_buf->header.magic = LV_IMAGE_HEADER_MAGIC;
    draw_buf->data = (uint8_t *)LV_ROUND_UP((lv_uintptr_t)unaligned, align);
    draw_buf->unaligned_data = unaligned;
    draw_buf->data_size = size;
    draw_buf->handlers = &cpu_draw_buf_handlers;
    return draw_buf;
}

void lv_draw_buf_cpu_free(const lv_draw_buf_interface_t * ifc, lv_draw_buf_t * buf)
{
    LV_UNUSED(ifc);
    if(!buf->imported) {
        lv_free(buf->unaligned_data);
    }
    buf->unaligned_data = NULL;
    buf->data = NULL;

    /*Poison the magic before freeing so UAF access can be detected*/
    buf->header.magic = LV_IMAGE_HEADER_DEADBEEF;
    lv_free(buf);
}

lv_result_t lv_draw_buf_cpu_map(const lv_draw_buf_interface_t * ifc, lv_draw_buf_t * buf, const lv_area_t * area,
                                lv_draw_buf_access_t access, lv_draw_buf_mapping_t * mapping)
{
    LV_UNUSED(ifc);
    LV_UNUSED(access);
    if(LV_COLOR_FORMAT_IS_INDEXED(buf->header.cf)) {
        mapping->palette = (lv_color32_t *) buf->data;
    }
    if(buf->header.cf == LV_COLOR_FORMAT_RGB565A8) {
        uint8_t * alpha_base = buf->data + buf->header.stride * buf->header.h;
        mapping->alpha = alpha_base + area->y1 * (buf->header.stride / 2) + area->x1;
    }
    mapping->data = lv_draw_buf_data_goto_xy(buf->data, area->x1, area->y1, buf->header.stride, buf->header.cf);
    mapping->stride = buf->header.stride;
    return LV_RESULT_OK;
}

lv_result_t lv_draw_buf_shared_map(const lv_draw_buf_interface_t * ifc, lv_draw_buf_t * buf, const lv_area_t * area,
                                   lv_draw_buf_access_t access, lv_draw_buf_mapping_t * mapping)
{
    if(lv_draw_buf_cpu_map(ifc, buf, area, access, mapping) != LV_RESULT_OK) {
        return LV_RESULT_INVALID;
    }
    if(!buf->read_only) {
        lv_draw_buf_dcache_invalidate(buf, area);
    }
    return LV_RESULT_OK;
}

void lv_draw_buf_shared_unmap(const lv_draw_buf_interface_t * ifc, lv_draw_buf_mapping_t * mapping)
{
    LV_UNUSED(ifc);
    LV_ASSERT(mapping != NULL);
    if(mapping->access != LV_DRAW_BUF_ACCESS_READ) {
        lv_draw_buf_dcache_clean(mapping->buf, &mapping->area);
    }
}

lv_draw_buf_t * lv_draw_buf_cpu_import(const lv_draw_buf_interface_t * ifc, void * data, uint32_t data_size,
                                       uint32_t w, uint32_t h, lv_color_format_t cf, uint32_t stride,
                                       lv_draw_buf_import_flag_t flags)
{
    LV_UNUSED(ifc);
    LV_UNUSED(flags);
    lv_draw_buf_t * draw_buf = lv_malloc_zeroed(sizeof(*draw_buf));
    if(!draw_buf) {
        return NULL;
    }
    draw_buf->header.magic = LV_IMAGE_HEADER_MAGIC;
    draw_buf->header.stride = stride;
    draw_buf->header.cf = cf;
    draw_buf->header.h = h;
    draw_buf->header.w = w;
    draw_buf->data = data;
    draw_buf->data_size = data_size;
    draw_buf->handlers = &cpu_draw_buf_handlers;
    return draw_buf;
}

lv_draw_buf_t * lv_draw_buf_import_copy(const lv_draw_buf_interface_t * ifc, void * data, uint32_t data_size,
                                        uint32_t w, uint32_t h, lv_color_format_t cf, uint32_t stride,
                                        lv_draw_buf_import_flag_t flags)
{
    LV_UNUSED(flags);
    LV_UNUSED(data_size);
    lv_draw_buf_t * draw_buf = lv_draw_buf_create_image(ifc, w, h, cf);
    if(!draw_buf) {
        return NULL;
    }
    lv_draw_buf_mapping_t mapping;
    if(lv_draw_buf_map(draw_buf, NULL, LV_DRAW_BUF_ACCESS_WRITE, &mapping) != LV_RESULT_OK) {
        lv_draw_buf_destroy(draw_buf);
        return NULL;
    }

    if(LV_COLOR_FORMAT_IS_INDEXED(cf)) {
        lv_memcpy(mapping.palette, data, LV_COLOR_INDEXED_PALETTE_SIZE(cf) * sizeof(lv_color32_t));
    }
    if(cf == LV_COLOR_FORMAT_RGB565A8) {
        lv_draw_buf_data_copy(mapping.alpha, mapping.stride / 2, (uint8_t *)data + stride * h, stride / 2,
                              LV_COLOR_FORMAT_A8, w, h);
    }
    lv_draw_buf_data_copy(mapping.data, mapping.stride, lv_draw_buf_data_goto_xy(data, 0, 0, stride, cf), stride,
                          cf, w, h);
    lv_draw_buf_unmap(&mapping);
    return draw_buf;
}

lv_draw_buf_t * lv_draw_buf_dup(const lv_draw_buf_t * draw_buf)
{
    LV_CHECK_ARG(draw_buf != NULL, return NULL);

    return lv_draw_buf_dup_ex(&default_handlers, draw_buf);
}

lv_draw_buf_t * lv_draw_buf_dup_ex(const lv_draw_buf_handlers_t * handlers, const lv_draw_buf_t * draw_buf)
{
    LV_CHECK_ARG(handlers != NULL, return NULL);
    LV_CHECK_ARG(draw_buf != NULL, return NULL);

    LV_PROFILER_DRAW_BEGIN;
    const lv_image_header_t * header = &draw_buf->header;
    lv_draw_buf_t * new_buf = lv_draw_buf_create_ex(handlers, header->w, header->h, header->cf, header->stride);
    if(new_buf == NULL) {
        LV_PROFILER_DRAW_END;
        return NULL;
    }

    lv_draw_buf_set_flag(new_buf, draw_buf->header.flags | LV_IMAGE_FLAGS_MODIFIABLE | LV_IMAGE_FLAGS_ALLOCATED);

    /*Choose the smaller size to copy*/
    uint32_t size = LV_MIN(draw_buf->data_size, new_buf->data_size);
    if(size > 0) {
        /*Copy image data*/
        lv_memcpy(new_buf->data, draw_buf->data, size);
    }

    LV_PROFILER_DRAW_END;
    return new_buf;
}

lv_draw_buf_t * lv_draw_buf_reshape(lv_draw_buf_t * draw_buf, lv_color_format_t cf, uint32_t w, uint32_t h,
                                    uint32_t stride)
{
    if(!draw_buf) return NULL;
    LV_PROFILER_DRAW_BEGIN;
    /*If color format is unknown, keep using the original color format.*/
    if(cf == LV_COLOR_FORMAT_UNKNOWN) cf = draw_buf->header.cf;

    /*The current shape fits whatever memory holds the pixels*/
    if(cf == draw_buf->header.cf && w == draw_buf->header.w && h == draw_buf->header.h &&
       (stride == LV_STRIDE_AUTO || stride == draw_buf->header.stride)) {
        LV_PROFILER_DRAW_END;
        return draw_buf;
    }

    if(stride == LV_STRIDE_AUTO) stride = lv_draw_buf_width_to_stride(w, cf);

    const lv_draw_buf_interface_t * ifc = draw_buf->ifc;
    if(ifc && ifc->reshape_cb) {
        if(ifc->reshape_cb(ifc, draw_buf, cf, w, h, stride) != LV_RESULT_OK) {
            LV_LOG_TRACE("The buffer can't hold the new shape");
            LV_PROFILER_DRAW_END;
            return NULL;
        }
    }
    else if(lv_draw_buf_calculate_size(w, h, cf, stride) > draw_buf->data_size) {
        LV_LOG_TRACE("Draw buf too small for new shape");
        LV_PROFILER_DRAW_END;
        return NULL;
    }

    draw_buf->header.cf = cf;
    draw_buf->header.w = w;
    draw_buf->header.h = h;
    draw_buf->header.stride = stride;

    LV_PROFILER_DRAW_END;
    return draw_buf;
}

void lv_draw_buf_destroy(lv_draw_buf_t * draw_buf)
{
    if(!draw_buf) {
        return;
    }
    LV_PROFILER_DRAW_BEGIN;
    if(lv_draw_buf_has_flag(draw_buf, LV_IMAGE_FLAGS_ALLOCATED) || draw_buf->imported) {
        LV_ASSERT_FORMAT_MSG(draw_buf->header.magic == LV_IMAGE_HEADER_MAGIC,
                             "Invalid draw buf magic: 0x%02X", draw_buf->header.magic);

        if(draw_buf->ifc->free_cb) {
            draw_buf->ifc->free_cb(draw_buf->ifc, draw_buf);
        }
    }
    else {
        LV_LOG_ERROR("draw buffer is not allocated, ignored");
    }
    LV_PROFILER_DRAW_END;
}

const lv_draw_buf_interface_t * lv_draw_buf_get_default_interface(void)
{
    const lv_draw_buf_interface_t * main_gpu_ifc = LV_GLOBAL_DEFAULT()->draw_info.unit_head->buf_ifc;
    if(main_gpu_ifc) {
        return main_gpu_ifc;
    }
    return &lv_draw_buf_handlers_interface;
}

const lv_draw_buf_interface_t * lv_draw_buf_get_cpu_interface(void)
{
    return &lv_draw_buf_cpu_interface;
}

lv_draw_buf_t * lv_draw_buf_create_image(const lv_draw_buf_interface_t * ifc, uint32_t w, uint32_t h,
                                         lv_color_format_t cf)
{
    LV_CHECK_ARG(ifc != NULL, return NULL);
    return create(ifc, ifc->alloc_image_cb, w, h, cf);
}

lv_draw_buf_t * lv_draw_buf_create_glyph(const lv_draw_buf_interface_t * ifc, uint32_t w, uint32_t h,
                                         lv_color_format_t cf)
{
    LV_CHECK_ARG(ifc != NULL, return NULL);
    return create(ifc, ifc->alloc_glyph_cb, w, h, cf);
}

lv_draw_buf_t * lv_draw_buf_create_layer(const lv_draw_buf_interface_t * ifc, uint32_t w, uint32_t h,
                                         lv_color_format_t cf)
{
    LV_CHECK_ARG(ifc != NULL, return NULL);
    return create(ifc, ifc->alloc_layer_cb, w, h, cf);
}

lv_draw_buf_t * lv_draw_buf_create_display(const lv_draw_buf_interface_t * ifc, uint32_t w, uint32_t h,
                                           lv_color_format_t cf)
{
    LV_CHECK_ARG(ifc != NULL, return NULL);
    return create(ifc, ifc->alloc_display_cb, w, h, cf);
}

uint32_t lv_draw_buf_get_import_stride(const lv_draw_buf_interface_t * ifc, uint32_t w, lv_color_format_t cf)
{
    LV_CHECK_ARG(ifc != NULL, return 0);
    if(ifc->import_stride_cb) {
        return ifc->import_stride_cb(ifc, w, cf);
    }
    return LV_DRAW_BUF_STRIDE(w, cf);
}

uint32_t lv_draw_buf_get_import_size(const lv_draw_buf_interface_t * ifc, uint32_t w, uint32_t h,
                                     lv_color_format_t cf)
{
    LV_CHECK_ARG(ifc != NULL, return 0);
    return lv_draw_buf_get_import_stride(ifc, w, cf) * h +
           LV_COLOR_INDEXED_PALETTE_SIZE(cf) * sizeof(lv_color32_t) +
           lv_draw_buf_get_import_align(ifc);
}

uint32_t lv_draw_buf_get_import_align(const lv_draw_buf_interface_t * ifc)
{
    LV_CHECK_ARG(ifc != NULL, return 0);
    if(ifc->import_align) {
        return ifc->import_align;
    }
    return LV_DRAW_BUF_ALIGN;
}

lv_draw_buf_t * lv_draw_buf_import(const lv_draw_buf_interface_t * ifc, void * data, uint32_t data_size,
                                   uint32_t w, uint32_t h, lv_color_format_t cf, uint32_t stride,
                                   lv_draw_buf_import_flag_t flags)
{
    LV_CHECK_ARG(ifc != NULL, return NULL);
    LV_CHECK_ARG(data != NULL, return NULL);
    if(!ifc->import_cb && !ifc->import_unaligned_cb) {
        return NULL;
    }

    const bool read_only = flags & LV_DRAW_BUF_IMPORT_FLAG_READ_ONLY;
    if(stride == LV_STRIDE_AUTO) {
        stride = lv_draw_buf_get_import_stride(ifc, w, cf);
    }
    /*Calculate the minimal stride allowed from bpp*/
    uint32_t bpp = lv_color_format_get_bpp(cf);
    uint32_t min_stride = (w * bpp + 7) >> 3;
    if(bpp == 0 || stride < min_stride) {
        LV_LOG_WARN("Stride %" LV_PRIu32 " can't hold %" LV_PRIu32 " pixels (minimum %" LV_PRIu32 ")",
                    stride, w, min_stride);
        return NULL;
    }
    /* always prioritize an aligned import as it's the no-copy and fast path for the draw units
     * but if it doesn't work and the buffer is read only, we try to import it as is,
     * the interface may decide to copy the data internally so any GPU requirements are met*/
    lv_draw_buf_t * draw_buf = import_aligned(ifc, data, data_size, w, h, cf, stride, flags);
    if(!draw_buf && read_only) {
        draw_buf = import_unaligned(ifc, data, data_size, w, h, cf, stride, flags);
    }
    if(!draw_buf) {
        LV_LOG_WARN("Can't import %" LV_PRIu32 "x%" LV_PRIu32 " cf %d (stride %" LV_PRIu32 ", %" LV_PRIu32
                    " bytes%s): the interface refused the layout",
                    w, h, cf, stride, data_size, read_only ? ", read-only" : "");
        return NULL;
    }
    draw_buf->ifc = ifc;
    draw_buf->read_only = read_only;
    return draw_buf;
}

void lv_draw_buf_copy(lv_draw_buf_t * dest, const lv_area_t * dest_area,
                      const lv_draw_buf_t * src, const lv_area_t * src_area)
{
    LV_CHECK_ARG(dest != NULL, return);
    LV_CHECK_ARG(src != NULL, return);

    lv_area_t dest_full;
    lv_area_t src_full;
    draw_buf_get_full_area(dest, &dest_full);
    draw_buf_get_full_area(src, &src_full);
    lv_area_t d = dest_area ? *dest_area : dest_full;
    lv_area_t s = src_area ? *src_area : src_full;

    LV_CHECK_ARG(dest->header.cf == src->header.cf, return);
    LV_CHECK_ARG(lv_area_get_width(&d) == lv_area_get_width(&s) &&
                 lv_area_get_height(&d) == lv_area_get_height(&s), return);
    LV_CHECK_ARG(lv_area_is_in(&d, &dest_full, 0) && lv_area_is_in(&s, &src_full, 0), return);
    if(dest->read_only) {
        return;
    }

    LV_PROFILER_DRAW_BEGIN;
    const lv_draw_buf_interface_t * ifc = dest->ifc;
    if(ifc == src->ifc && ifc->copy_cb && ifc->copy_cb(ifc, dest, &d, src, &s) == LV_RESULT_OK) {
        dest->write_count++;
        LV_PROFILER_DRAW_END;
        return;
    }

    lv_draw_buf_mapping_t src_map;
    lv_draw_buf_mapping_t dest_map;
    /*Mapping counts live mappings in the buffer, so it isn't const*/
    if(lv_draw_buf_map((lv_draw_buf_t *)src, &s, LV_DRAW_BUF_ACCESS_READ, &src_map) != LV_RESULT_OK) {
        LV_PROFILER_DRAW_END;
        return;
    }
    if(lv_draw_buf_map(dest, &d, LV_DRAW_BUF_ACCESS_WRITE, &dest_map) == LV_RESULT_OK) {
        lv_draw_buf_data_copy(dest_map.data, dest_map.stride, src_map.data, src_map.stride, dest_map.cf,
                              lv_area_get_width(&d), lv_area_get_height(&d));
        /*The whole dest takes the source's palette, which its pixels index now*/
        if(dest_map.palette && lv_area_is_equal(&d, &dest_full)) {
            lv_memcpy(dest_map.palette, src_map.palette,
                      LV_COLOR_INDEXED_PALETTE_SIZE(dest_map.cf) * sizeof(lv_color32_t));
        }
        /* separate alpha is stored for RGB565A8*/
        if(dest_map.alpha) {
            lv_draw_buf_data_copy(dest_map.alpha, dest_map.stride / 2, src_map.alpha, src_map.stride / 2,
                                  LV_COLOR_FORMAT_A8, lv_area_get_width(&d), lv_area_get_height(&d));
        }
        lv_draw_buf_unmap(&dest_map);
    }
    lv_draw_buf_unmap(&src_map);
    LV_PROFILER_DRAW_END;
}

bool lv_draw_buf_is_position_valid(const lv_draw_buf_t * buf, uint32_t x, uint32_t y)
{
    LV_CHECK_ARG(buf != NULL, return false);
    return x < buf->header.w && y < buf->header.h;
}
void * lv_draw_buf_goto_xy(const lv_draw_buf_t * buf, uint32_t x, uint32_t y)
{
    LV_CHECK_ARG(buf != NULL, return NULL);
    LV_CHECK_ARG_FORMAT_MSG(lv_draw_buf_is_position_valid(buf, x, y),
                            return NULL,
                            "coordinates out of range, x: %" LV_PRIu32 ", y: %"LV_PRIu32", w: %"LV_PRIu32", h: %"LV_PRIu32,
                            x, y, (uint32_t)buf->header.w, (uint32_t)buf->header.h);
    LV_CHECK_ARG(buf->data != NULL, return NULL);

    return lv_draw_buf_data_goto_xy(buf->data, x, y, buf->header.stride, buf->header.cf);
}

lv_result_t lv_draw_buf_adjust_stride(lv_draw_buf_t * src, uint32_t stride)
{
    LV_CHECK_ARG(src != NULL, return LV_RESULT_INVALID);
    LV_CHECK_ARG(src->data != NULL, return LV_RESULT_INVALID);
    LV_PROFILER_DRAW_BEGIN;

    const lv_image_header_t * header = &src->header;
    uint32_t w = header->w;
    uint32_t h = header->h;

    if(!lv_draw_buf_has_flag(src, LV_IMAGE_FLAGS_MODIFIABLE)) {
        LV_PROFILER_DRAW_END;
        return LV_RESULT_INVALID;
    }

    /*Use global stride*/
    if(stride == 0) stride = lv_draw_buf_width_to_stride(w, header->cf);

    /*Check if stride already match*/
    if(header->stride == stride) {
        LV_PROFILER_DRAW_END;
        return LV_RESULT_OK;
    }

    /*Calculate the minimal stride allowed from bpp*/
    uint32_t bpp = lv_color_format_get_bpp(header->cf);
    uint32_t min_stride = (w * bpp + 7) >> 3;
    if(stride < min_stride) {
        LV_LOG_WARN("New stride is too small. min: %" LV_PRId32, min_stride);
        LV_PROFILER_DRAW_END;
        return LV_RESULT_INVALID;
    }

    /*Check if buffer has enough space. */
    uint32_t new_size = lv_draw_buf_calculate_size(w, h, header->cf, stride);
    if(new_size > src->data_size) {
        LV_PROFILER_DRAW_END;
        return LV_RESULT_INVALID;
    }

    uint32_t offset = LV_COLOR_INDEXED_PALETTE_SIZE(header->cf) * 4;

    if(stride > header->stride) {
        /*Copy from the last line to the first*/
        uint8_t * src_data = src->data + offset + header->stride * (h - 1);
        uint8_t * dst_data = src->data + offset + stride * (h - 1);
        for(uint32_t y = 0; y < h; y++) {
            lv_memmove(dst_data, src_data, min_stride);
            src_data -= header->stride;
            dst_data -= stride;
        }
    }
    else {
        /*Copy from the first line to the last*/
        uint8_t * src_data = src->data + offset;
        uint8_t * dst_data = src->data + offset;
        for(uint32_t y = 0; y < h; y++) {
            lv_memmove(dst_data, src_data, min_stride);
            src_data += header->stride;
            dst_data += stride;
        }
    }

    src->header.stride = stride;

    LV_PROFILER_DRAW_END;
    return LV_RESULT_OK;
}

lv_result_t lv_draw_buf_premultiply(lv_draw_buf_t * draw_buf)
{
    LV_CHECK_ARG(draw_buf != NULL, return LV_RESULT_INVALID);
    LV_CHECK_ARG(!lv_draw_buf_has_flag(draw_buf, LV_IMAGE_FLAGS_PREMULTIPLIED), return LV_RESULT_INVALID);
    LV_CHECK_ARG(lv_draw_buf_has_flag(draw_buf, LV_IMAGE_FLAGS_MODIFIABLE), return LV_RESULT_INVALID);

    LV_PROFILER_DRAW_BEGIN;

    /*Of an indexed format only the palette changes: map one row, so unmapping flushes no more than needed*/
    lv_area_t area = {0, 0, draw_buf->header.w - 1, draw_buf->header.h - 1};
    if(LV_COLOR_FORMAT_IS_INDEXED(draw_buf->header.cf)) {
        area.y2 = 0;
    }

    lv_draw_buf_mapping_t mapping;
    if(lv_draw_buf_map(draw_buf, &area, LV_DRAW_BUF_ACCESS_RW, &mapping) != LV_RESULT_OK) {
        LV_PROFILER_DRAW_END;
        return LV_RESULT_INVALID;
    }
    lv_result_t res = lv_draw_buf_convert_premultiply(&mapping);
    lv_draw_buf_unmap(&mapping);

    if(res == LV_RESULT_OK) {
        lv_draw_buf_set_flag(draw_buf, LV_IMAGE_FLAGS_PREMULTIPLIED);
    }

    LV_PROFILER_DRAW_END;
    return res;
}

void lv_draw_buf_set_palette(lv_draw_buf_t * draw_buf, uint8_t index, lv_color32_t color)
{
    LV_CHECK_ARG(draw_buf != NULL, return);
    LV_CHECK_ARG(draw_buf->data != NULL, return);
    LV_CHECK_ARG_MSG(LV_COLOR_FORMAT_IS_INDEXED(draw_buf->header.cf), return, "Color format is not indexed");

    lv_color32_t * palette = (lv_color32_t *)draw_buf->data;
    palette[index] = color;
}

lv_result_t lv_draw_buf_from_image(lv_draw_buf_t * buf, const lv_image_dsc_t * img)
{
    LV_CHECK_ARG(buf != NULL, return LV_RESULT_INVALID);
    LV_CHECK_ARG(img != NULL, return LV_RESULT_INVALID);

    const lv_result_t res = lv_draw_buf_init(buf, img->header.w, img->header.h, img->header.cf, img->header.stride,
                                             (void *)img->data, img->data_size);
    if(res != LV_RESULT_OK) {
        return res;
    }

    buf->header.flags = img->header.flags;
    return res;
}

void lv_draw_buf_to_image(const lv_draw_buf_t * buf, lv_image_dsc_t * img)
{
    LV_CHECK_ARG(buf != NULL, return);
    LV_CHECK_ARG(img != NULL, return);

    lv_memcpy((void *)img, buf, sizeof(lv_image_dsc_t));
}

const lv_image_header_t * lv_draw_buf_get_header(const lv_draw_buf_t * draw_buf)
{
    LV_CHECK_ARG(draw_buf != NULL, return NULL);
    return &draw_buf->header;
}

bool lv_draw_buf_has_flag(const lv_draw_buf_t * draw_buf, lv_image_flags_t flag)
{
    LV_CHECK_ARG(draw_buf != NULL, return false);
    return draw_buf->header.flags & flag;
}

void lv_draw_buf_set_flag(lv_draw_buf_t * draw_buf, lv_image_flags_t flag)
{
    LV_CHECK_ARG(draw_buf != NULL, return);
    draw_buf->header.flags |= flag;
}

void lv_draw_buf_clear_flag(lv_draw_buf_t * draw_buf, lv_image_flags_t flag)
{
    LV_CHECK_ARG(draw_buf != NULL, return);
    draw_buf->header.flags &= ~flag;
}

lv_result_t lv_draw_buf_map(lv_draw_buf_t * draw_buf, const lv_area_t * area, lv_draw_buf_access_t access,
                            lv_draw_buf_mapping_t * mapping)
{
    LV_CHECK_ARG(draw_buf != NULL, return LV_RESULT_INVALID);
    LV_CHECK_ARG(mapping != NULL, return LV_RESULT_INVALID);
    lv_memzero(mapping, sizeof(*mapping));
    if(draw_buf->read_only && access != LV_DRAW_BUF_ACCESS_READ) {
        return LV_RESULT_INVALID;
    }

    lv_area_t full;
    lv_area_set(&full, 0, 0, draw_buf->header.w - 1, draw_buf->header.h - 1);
    if(!area) {
        area = &full;
    }
    else {
        LV_CHECK_ARG(lv_area_is_in(area, &full, 0), return LV_RESULT_INVALID);
    }

    const lv_draw_buf_interface_t * ifc = draw_buf->ifc;
    if(ifc->finish_cb) {
        ifc->finish_cb(ifc, draw_buf, access);
    }

    LV_ASSERT(ifc->map_cb != NULL);
    if(ifc->map_cb(ifc, draw_buf, area, access, mapping) != LV_RESULT_OK) {
        lv_memzero(mapping, sizeof(*mapping));
        return LV_RESULT_INVALID;
    }
    mapping->area = *area;
    mapping->access = access;
    mapping->buf = draw_buf;
    mapping->cf = draw_buf->header.cf;
    draw_buf->map_count++;
    if(mapping->access != LV_DRAW_BUF_ACCESS_READ) {
        draw_buf->write_map_count++;
    }
    return LV_RESULT_OK;
}

void lv_draw_buf_unmap(lv_draw_buf_mapping_t * mapping)
{
    if(!mapping || !mapping->buf) {
        return;
    }
    lv_draw_buf_t * draw_buf = mapping->buf;

    const lv_draw_buf_interface_t * ifc = draw_buf->ifc;
    LV_ASSERT(ifc->unmap_cb != NULL);
    ifc->unmap_cb(ifc, mapping);

    if(mapping->access != LV_DRAW_BUF_ACCESS_READ) {
        draw_buf->write_count++;
        draw_buf->write_map_count--;
    }
    draw_buf->map_count--;
    lv_memzero(mapping, sizeof(*mapping));
}

void * lv_draw_buf_mapping_goto_xy(const lv_draw_buf_mapping_t * mapping, int32_t x, int32_t y)
{
    LV_CHECK_ARG(mapping != NULL, return NULL);
    LV_CHECK_ARG(mapping->buf != NULL, return NULL);
    LV_CHECK_ARG(x >= mapping->area.x1 && x <= mapping->area.x2 &&
                 y >= mapping->area.y1 && y <= mapping->area.y2, return NULL);
    const uint32_t bpp = lv_color_format_get_bpp(mapping->cf);
    uint8_t * row = mapping->data + (y - mapping->area.y1) * mapping->stride;
    return row + (x * bpp) / 8 - (mapping->area.x1 * bpp) / 8;
}

uint8_t * lv_draw_buf_data_goto_xy(uint8_t * data, uint32_t x, uint32_t y, uint32_t stride, lv_color_format_t cf)
{
    LV_ASSERT(data != NULL);
    data += LV_COLOR_INDEXED_PALETTE_SIZE(cf) * sizeof(lv_color32_t);
    data += stride * y;
    if(x == 0) {
        return data;
    }
    return data + x * lv_color_format_get_bpp(cf) / 8;
}

void lv_draw_buf_data_clear(uint8_t * data, uint32_t stride, lv_color_format_t cf, int32_t w, int32_t h)
{
    const uint32_t line_bytes = (w * lv_color_format_get_bpp(cf) + 7) >> 3;

    for(int32_t y = 0; y < h; y++) {
        lv_memzero(data, line_bytes);
        data += stride;
    }
}

void lv_draw_buf_data_copy(uint8_t * dest, uint32_t dest_stride, const uint8_t * src, uint32_t src_stride,
                           lv_color_format_t cf, int32_t w, int32_t h)
{
    const uint32_t line_bytes = (w * lv_color_format_get_bpp(cf) + 7) >> 3;

    for(int32_t y = 0; y < h; y++) {
        lv_memcpy(dest, src, line_bytes);
        dest += dest_stride;
        src += src_stride;
    }
}

uint32_t lv_draw_buf_calculate_size(uint32_t w, uint32_t h, lv_color_format_t cf, uint32_t stride)
{
    if(stride == 0) stride = lv_draw_buf_width_to_stride(w, cf);

    return LV_ROUND_UP(content_size(h, cf, stride), LV_DRAW_BUF_ALIGN);
}

uint32_t lv_draw_buf_get_content_size(const lv_draw_buf_t * draw_buf)
{
    LV_ASSERT(draw_buf != NULL);
    return content_size(draw_buf->header.h, draw_buf->header.cf, draw_buf->header.stride);
}

void lv_draw_buf_dcache_clean(const lv_draw_buf_t * draw_buf, const lv_area_t * area)
{
    LV_CHECK_ARG(draw_buf != NULL, return);
    dcache_buf_ranges(draw_buf, area, dcache_clean_op);
}

void lv_draw_buf_dcache_invalidate(lv_draw_buf_t * draw_buf, const lv_area_t * area)
{
    LV_CHECK_ARG(draw_buf != NULL, return);
    dcache_buf_ranges(draw_buf, area, dcache_invalidate_op);
}

/**********************
 *   STATIC FUNCTIONS
 **********************/

static uint32_t content_size(uint32_t h, lv_color_format_t cf, uint32_t stride)
{
    uint32_t size = stride * h;
    if(cf == LV_COLOR_FORMAT_RGB565A8) {
        size += (stride / 2) * h; /*A8 mask*/
    }
    else if(LV_COLOR_FORMAT_IS_INDEXED(cf)) {
        size += LV_COLOR_INDEXED_PALETTE_SIZE(cf) * sizeof(lv_color32_t);
    }
    return size;
}

static void dcache_clean_op(uint8_t * addr, size_t size)
{
    lv_dcache_clean(addr, size);
}

static void dcache_invalidate_op(uint8_t * addr, size_t size)
{
    lv_dcache_invalidate(addr, size);
}

/**
 * Call `op` on the memory ranges an area of a buffer covers: the palette of an indexed format, the pixel rows, then
 * the alpha rows of RGB565A8.
 */
static void dcache_buf_ranges(const lv_draw_buf_t * draw_buf, const lv_area_t * area, dcache_op_t op)
{
    const lv_image_header_t * header = &draw_buf->header;
    lv_area_t full;
    draw_buf_get_full_area(draw_buf, &full);
    lv_area_t clipped = full;
    if(area && !lv_area_intersect(&clipped, area, &full)) return;
    if(draw_buf->data == NULL) return;

    lv_color_format_t cf = header->cf;
    uint8_t * pixels = draw_buf->data;
    if(LV_COLOR_FORMAT_IS_INDEXED(cf)) {
        uint32_t palette_size = LV_COLOR_INDEXED_PALETTE_SIZE(cf) * sizeof(lv_color32_t);
        op(pixels, palette_size);
        pixels += palette_size;
    }

    dcache_rows(pixels, header->stride, lv_color_format_get_bpp(cf), header->w, &clipped, op);

    if(cf == LV_COLOR_FORMAT_RGB565A8) {
        /*The alpha plane follows the pixel rows: one byte per pixel, half the stride*/
        dcache_rows(pixels + header->stride * header->h, header->stride / 2, 8, header->w, &clipped, op);
    }
}

/**
 * Call `op` on the bytes an area covers in rows of `stride` bytes starting at `base`: one range when the area
 * spans whole rows, else one per row.
 */
static void dcache_rows(uint8_t * base, uint32_t stride, uint32_t bpp, int32_t w, const lv_area_t * area,
                        dcache_op_t op)
{
    int32_t h = lv_area_get_height(area);
    if(area->x1 == 0 && area->x2 == w - 1) {
        op(base + area->y1 * stride, (size_t)h * stride);
        return;
    }

    uint32_t start = (uint32_t)area->x1 * bpp / 8;
    uint32_t end = ((uint32_t)(area->x2 + 1) * bpp + 7) / 8;
    for(int32_t y = area->y1; y <= area->y2; y++) {
        op(base + y * stride + start, end - start);
    }
}

static void * buf_malloc(size_t size_bytes, lv_color_format_t color_format)
{
    LV_UNUSED(color_format);

    /*Allocate larger memory to be sure it can be aligned as needed*/
    size_bytes += LV_DRAW_BUF_ALIGN - 1;
    return lv_malloc(size_bytes);
}

static void buf_free(void * buf)
{
    lv_free(buf);
}

static void * buf_align(void * buf, lv_color_format_t color_format)
{
    LV_UNUSED(color_format);

    uint8_t * buf_u8 = buf;
    if(buf_u8) {
        buf_u8 = (uint8_t *)LV_ROUND_UP((lv_uintptr_t)buf_u8, LV_DRAW_BUF_ALIGN);
    }
    return buf_u8;
}

static uint32_t width_to_stride(uint32_t w, lv_color_format_t color_format)
{
    uint32_t width_byte;
    width_byte = w * lv_color_format_get_bpp(color_format);
    width_byte = (width_byte + 7) >> 3; /*Round up*/

    return LV_ROUND_UP(width_byte, LV_DRAW_BUF_STRIDE_ALIGN);
}

static void * draw_buf_malloc(const lv_draw_buf_handlers_t * handlers, size_t size_bytes,
                              lv_color_format_t color_format)
{
    if(handlers->buf_malloc_cb) return handlers->buf_malloc_cb(size_bytes, color_format);
    else return NULL;
}

static void draw_buf_get_full_area(const lv_draw_buf_t * draw_buf, lv_area_t * full_area)
{
    const lv_image_header_t * header = &draw_buf->header;
    lv_area_set(full_area, 0, 0, header->w - 1, header->h - 1);
}

static lv_draw_buf_t * create(const lv_draw_buf_interface_t * ifc, lv_draw_buf_interface_alloc_cb_t alloc_cb,
                              uint32_t width, uint32_t height, lv_color_format_t cf)
{
    if(!alloc_cb) {
        return NULL;
    }
    lv_draw_buf_t * draw_buf = alloc_cb(ifc, width, height, cf);
    if(!draw_buf) {
        return NULL;
    }
    draw_buf->ifc = ifc;
    return draw_buf;
}

static lv_draw_buf_t * import_aligned(const lv_draw_buf_interface_t * ifc, void * data, uint32_t data_size,
                                      uint32_t w, uint32_t h, lv_color_format_t cf, uint32_t stride,
                                      lv_draw_buf_import_flag_t flags)
{
    LV_ASSERT(ifc != NULL);
    LV_ASSERT(data != NULL);

    if(!ifc->import_cb) {
        return NULL;
    }

    const uint32_t bpp = lv_color_format_get_bpp(cf);
    /* caller already checked for it and wouldn't call this with bpp == 0 */
    LV_ASSERT(bpp != 0);
    const bool read_only = flags & LV_DRAW_BUF_IMPORT_FLAG_READ_ONLY;
    const uint32_t import_stride = lv_draw_buf_get_import_stride(ifc, stride * 8 / bpp, cf);
    if(import_stride != stride) {
        LV_LOG_TRACE("Stride %" LV_PRIu32 " doesn't match the interface's import stride %" LV_PRIu32,
                     stride, import_stride);
        return NULL;
    }

    /* Move the start up to the alignment and check that the pixels and the palette still fit in what's left */
    const uint32_t align = lv_draw_buf_get_import_align(ifc);
    uint8_t * start = (uint8_t *)LV_ROUND_UP((lv_uintptr_t)data, (lv_uintptr_t)align);
    if(start != data && read_only) {
        LV_LOG_TRACE("Read-only data at %p isn't aligned to %" LV_PRIu32 " bytes", data, align);
        return NULL;
    }
    const uint32_t offset = (uint32_t)(start - (uint8_t *)data);
    const uint32_t needed = stride * h + LV_COLOR_INDEXED_PALETTE_SIZE(cf) * sizeof(lv_color32_t);
    if(offset > data_size || data_size - offset < needed) {
        LV_LOG_TRACE("Data too small: %" LV_PRIu32 " bytes after aligning, %" LV_PRIu32 " needed",
                     offset > data_size ? 0 : data_size - offset, needed);
        return NULL;
    }
    lv_draw_buf_t * draw_buf = ifc->import_cb(ifc, start, data_size - offset, w, h, cf, stride, flags);
    if(!draw_buf) {
        return NULL;
    }
    draw_buf->unaligned_data = data;
    draw_buf->imported = 1;
    return draw_buf;
}

static lv_draw_buf_t * import_unaligned(const lv_draw_buf_interface_t * ifc, void * data, uint32_t data_size,
                                        uint32_t w, uint32_t h, lv_color_format_t cf, uint32_t stride,
                                        lv_draw_buf_import_flag_t flags)
{
    LV_ASSERT(ifc != NULL);
    LV_ASSERT(data != NULL);
    if(!ifc->import_unaligned_cb) {
        return NULL;
    }
    const uint32_t needed = stride * h + LV_COLOR_INDEXED_PALETTE_SIZE(cf) * sizeof(lv_color32_t);
    if(data_size < needed) {
        LV_LOG_TRACE("Data too small: %" LV_PRIu32 " bytes, %" LV_PRIu32 " needed", data_size, needed);
        return NULL;
    }
    return ifc->import_unaligned_cb(ifc, data, data_size, w, h, cf, stride, flags);
}

static uint32_t lcm(uint32_t a, uint32_t b)
{
    uint32_t x = a;
    uint32_t y = b;
    while(y) {
        uint32_t t = x % y;
        x = y;
        y = t;
    }
    return a / x * b;
}
