/**
 * @file lv_draw_buf_migration.c
 *
 * The interface of buffers made with draw buffer handlers. Goes away with the handlers.
 */

/*********************
 *      INCLUDES
 *********************/

#include "lv_draw_buf_private.h"

/**********************
 *  STATIC PROTOTYPES
 **********************/

static void draw_buf_free(const lv_draw_buf_handlers_t * handler, void * buf);
static lv_result_t handlers_map(const lv_draw_buf_interface_t * ifc, lv_draw_buf_t * buf, const lv_area_t * area,
                                lv_draw_buf_access_t access, lv_draw_buf_mapping_t * mapping);

static void handlers_unmap(const lv_draw_buf_interface_t * ifc, lv_draw_buf_mapping_t * mapping);

static lv_draw_buf_t * handlers_alloc_default(const lv_draw_buf_interface_t * ifc, uint32_t w, uint32_t h,
                                              lv_color_format_t cf);

static lv_draw_buf_t * handlers_alloc_image(const lv_draw_buf_interface_t * ifc, uint32_t w, uint32_t h,
                                            lv_color_format_t cf);
static lv_draw_buf_t * handlers_alloc_glyph(const lv_draw_buf_interface_t * ifc, uint32_t w, uint32_t h,
                                            lv_color_format_t cf);
static void handlers_free(const lv_draw_buf_interface_t * ifc, lv_draw_buf_t * draw_buf);

static lv_draw_buf_t * handlers_import(void * data, uint32_t data_size, uint32_t w, uint32_t h, lv_color_format_t cf,
                                       uint32_t stride);

static lv_draw_buf_t * handlers_import_aligned(const lv_draw_buf_interface_t * ifc, void * data, uint32_t data_size,
                                               uint32_t w, uint32_t h, lv_color_format_t cf, uint32_t stride,
                                               lv_draw_buf_import_flag_t flags);
static lv_draw_buf_t * handlers_import_unaligned(const lv_draw_buf_interface_t * ifc, void * data, uint32_t data_size,
                                                 uint32_t w, uint32_t h, lv_color_format_t cf, uint32_t stride,
                                                 lv_draw_buf_import_flag_t flags);

static uint32_t handlers_import_stride(const lv_draw_buf_interface_t * ifc, uint32_t w, lv_color_format_t cf);

/**********************
 *  GLOBAL VARIABLES
 **********************/

const lv_draw_buf_interface_t lv_draw_buf_handlers_interface = {
    .map_cb = handlers_map,
    .unmap_cb = handlers_unmap,
    .finish_cb = NULL,
    .alloc_display_cb = handlers_alloc_default,
    .alloc_layer_cb = handlers_alloc_default,
    .alloc_image_cb = handlers_alloc_image,
    .alloc_glyph_cb = handlers_alloc_glyph,
    .free_cb = handlers_free,
    .import_cb = handlers_import_aligned,
    .import_unaligned_cb = handlers_import_unaligned,
    .import_stride_cb = handlers_import_stride,
};

/**********************
 *   STATIC FUNCTIONS
 **********************/

static lv_result_t handlers_map(const lv_draw_buf_interface_t * ifc, lv_draw_buf_t * buf, const lv_area_t * area,
                                lv_draw_buf_access_t access, lv_draw_buf_mapping_t * mapping)
{
    LV_UNUSED(ifc);
    LV_UNUSED(access);
    LV_CHECK_ARG(buf->data != NULL, return LV_RESULT_INVALID);   /* moved out of the core */
    lv_draw_buf_invalidate_cache(buf, area);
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

static void handlers_unmap(const lv_draw_buf_interface_t * ifc, lv_draw_buf_mapping_t * mapping)
{
    LV_UNUSED(ifc);
    if(mapping->access != LV_DRAW_BUF_ACCESS_READ) lv_draw_buf_flush_cache(mapping->buf, &mapping->area);
}

static lv_draw_buf_t * handlers_alloc_default(const lv_draw_buf_interface_t * ifc, uint32_t w, uint32_t h,
                                              lv_color_format_t cf)
{
    LV_UNUSED(ifc);
    return lv_draw_buf_create_ex(lv_draw_buf_get_handlers(), w, h, cf, LV_STRIDE_AUTO);
}

static lv_draw_buf_t * handlers_alloc_image(const lv_draw_buf_interface_t * ifc, uint32_t w, uint32_t h,
                                            lv_color_format_t cf)
{
    LV_UNUSED(ifc);
    return lv_draw_buf_create_ex(lv_draw_buf_get_image_handlers(), w, h, cf, LV_STRIDE_AUTO);
}

static lv_draw_buf_t * handlers_alloc_glyph(const lv_draw_buf_interface_t * ifc, uint32_t w, uint32_t h,
                                            lv_color_format_t cf)
{
    LV_UNUSED(ifc);
    return lv_draw_buf_create_ex(lv_draw_buf_get_font_handlers(), w, h, cf, LV_STRIDE_AUTO);
}

static void handlers_free(const lv_draw_buf_interface_t * ifc, lv_draw_buf_t * draw_buf)
{
    LV_UNUSED(ifc);
    LV_ASSERT_NULL(draw_buf->handlers);
    if(!draw_buf->imported) {
        draw_buf_free(draw_buf->handlers, draw_buf->unaligned_data);
    }
    draw_buf->unaligned_data = NULL;
    draw_buf->data = NULL;

    /*Poison the magic before freeing so UAF access can be detected*/
    draw_buf->header.magic = LV_IMAGE_HEADER_DEADBEEF;
    lv_free(draw_buf);
}

static void draw_buf_free(const lv_draw_buf_handlers_t * handlers, void * buf)
{
    if(handlers->buf_free_cb)
        handlers->buf_free_cb(buf);
}

static lv_draw_buf_t * handlers_import(void * data, uint32_t data_size, uint32_t w, uint32_t h, lv_color_format_t cf,
                                       uint32_t stride)
{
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
    draw_buf->handlers = lv_draw_buf_get_handlers();
    return draw_buf;
}

static lv_draw_buf_t * handlers_import_aligned(const lv_draw_buf_interface_t * ifc, void * data, uint32_t data_size,
                                               uint32_t w, uint32_t h, lv_color_format_t cf, uint32_t stride,
                                               lv_draw_buf_import_flag_t flags)
{
    LV_UNUSED(ifc);
    LV_UNUSED(flags);
    return handlers_import(data, data_size, w, h, cf, stride);
}

static lv_draw_buf_t * handlers_import_unaligned(const lv_draw_buf_interface_t * ifc, void * data, uint32_t data_size,
                                                 uint32_t w, uint32_t h, lv_color_format_t cf, uint32_t stride,
                                                 lv_draw_buf_import_flag_t flags)
{
    LV_UNUSED(ifc);
    LV_UNUSED(flags);
    lv_draw_buf_t * draw_buf = handlers_import(data, data_size, w, h, cf, stride);
    if(!draw_buf) {
        return NULL;
    }
    draw_buf->unaligned_data = data;
    draw_buf->imported = 1;
    return draw_buf;
}

static uint32_t handlers_import_stride(const lv_draw_buf_interface_t * ifc, uint32_t w, lv_color_format_t cf)
{
    LV_UNUSED(ifc);
    return lv_draw_buf_width_to_stride(w, cf);
}
