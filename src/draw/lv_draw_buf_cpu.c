/**
 * @file lv_draw_buf_cpu.c
 *
 */

/*********************
 *      INCLUDES
 *********************/

#include "lv_draw_buf_private.h"
#include "../core/lv_global.h"

/*********************
 *      DEFINES
 *********************/
#define cpu_draw_buf_handlers LV_GLOBAL_DEFAULT()->cpu_draw_buf_handlers

/**********************
 *      TYPEDEFS
 **********************/

/**********************
 *  STATIC PROTOTYPES
 **********************/

static lv_result_t cpu_map(const lv_draw_buf_interface_t * ifc, lv_draw_buf_t * buf, const lv_area_t * area,
                           lv_draw_buf_access_t access, lv_draw_buf_mapping_t * mapping);
static void cpu_unmap(const lv_draw_buf_interface_t * ifc, lv_draw_buf_mapping_t * mapping);
static lv_draw_buf_t * cpu_alloc(const lv_draw_buf_interface_t * ifc, uint32_t w, uint32_t h, lv_color_format_t cf);
static void cpu_free(const lv_draw_buf_interface_t * ifc, lv_draw_buf_t * draw_buf);

static lv_draw_buf_t * cpu_import(void * data, uint32_t data_size, uint32_t w, uint32_t h, lv_color_format_t cf,
                                  uint32_t stride);
static lv_draw_buf_t * cpu_import_aligned(const lv_draw_buf_interface_t * ifc, void * data, uint32_t data_size,
                                          uint32_t w, uint32_t h, lv_color_format_t cf, uint32_t stride,
                                          lv_draw_buf_import_flag_t flags);

static lv_draw_buf_t * cpu_import_unaligned(const lv_draw_buf_interface_t * ifc, void * data, uint32_t data_size,
                                            uint32_t w, uint32_t h, lv_color_format_t cf, uint32_t stride,
                                            lv_draw_buf_import_flag_t flags);

static lv_result_t cpu_copy(const lv_draw_buf_interface_t * ifc, lv_draw_buf_t * dest, const lv_area_t * dest_area,
                            const lv_draw_buf_t * src, const lv_area_t * src_area);

static lv_result_t cpu_clear(const lv_draw_buf_interface_t * ifc, lv_draw_buf_t * buf, const lv_area_t * area);

/**********************
 *  STATIC VARIABLES
 **********************/

const lv_draw_buf_interface_t lv_draw_buf_cpu_interface = {
    .map_cb = cpu_map,
    .unmap_cb = cpu_unmap,
    .finish_cb = NULL,
    .alloc_display_cb = cpu_alloc,
    .alloc_layer_cb = cpu_alloc,
    .alloc_image_cb = cpu_alloc,
    .alloc_glyph_cb = cpu_alloc,
    .free_cb = cpu_free,
    .import_cb = cpu_import_aligned,
    .import_unaligned_cb = cpu_import_unaligned,
    .copy_cb = cpu_copy,
    .clear_cb = cpu_clear,
};

/**********************
 *      MACROS
 **********************/

/**********************
 *   GLOBAL FUNCTIONS
 **********************/

/**********************
 *   STATIC FUNCTIONS
 **********************/

static lv_result_t cpu_map(const lv_draw_buf_interface_t * ifc, lv_draw_buf_t * buf, const lv_area_t * area,
                           lv_draw_buf_access_t access, lv_draw_buf_mapping_t * mapping)
{
    LV_UNUSED(ifc);
    LV_UNUSED(access);
    if(LV_COLOR_FORMAT_IS_INDEXED(buf->header.cf)) {
        mapping->palette = (lv_color32_t *) buf->data;
    }
    mapping->data = lv_draw_buf_data_goto_xy(buf->data, area->x1, area->y1, buf->header.stride, buf->header.cf);
    mapping->stride = buf->header.stride;
    return LV_RESULT_OK;
}

static void cpu_unmap(const lv_draw_buf_interface_t * ifc, lv_draw_buf_mapping_t * mapping)
{
    LV_UNUSED(ifc);
    LV_UNUSED(mapping);
}

static lv_draw_buf_t * cpu_alloc(const lv_draw_buf_interface_t * ifc, uint32_t w, uint32_t h, lv_color_format_t cf)
{
    LV_UNUSED(ifc);
    return lv_draw_buf_create_ex(&cpu_draw_buf_handlers, w, h, cf, LV_STRIDE_AUTO);
}

static void cpu_free(const lv_draw_buf_interface_t * ifc, lv_draw_buf_t * draw_buf)
{
    LV_UNUSED(ifc);
    if(!draw_buf->imported) {
        cpu_draw_buf_handlers.buf_free_cb(draw_buf->unaligned_data);
    }
    draw_buf->unaligned_data = NULL;
    draw_buf->data = NULL;

    /*Poison the magic before freeing so UAF access can be detected*/
    draw_buf->header.magic = LV_IMAGE_HEADER_DEADBEEF;
    lv_free(draw_buf);
}

static lv_draw_buf_t * cpu_import(void * data, uint32_t data_size, uint32_t w, uint32_t h, lv_color_format_t cf,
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
    draw_buf->handlers = &cpu_draw_buf_handlers;
    return draw_buf;
}
static lv_draw_buf_t * cpu_import_aligned(const lv_draw_buf_interface_t * ifc, void * data, uint32_t data_size,
                                          uint32_t w, uint32_t h, lv_color_format_t cf, uint32_t stride,
                                          lv_draw_buf_import_flag_t flags)
{
    LV_UNUSED(ifc);
    LV_UNUSED(flags);
    return cpu_import(data, data_size, w, h, cf, stride);
}

static lv_draw_buf_t * cpu_import_unaligned(const lv_draw_buf_interface_t * ifc, void * data, uint32_t data_size,
                                            uint32_t w, uint32_t h, lv_color_format_t cf, uint32_t stride,
                                            lv_draw_buf_import_flag_t flags)
{
    LV_UNUSED(ifc);
    LV_UNUSED(flags);
    lv_draw_buf_t * draw_buf = cpu_import(data, data_size, w, h, cf, stride);
    if(!draw_buf) {
        return NULL;
    }
    draw_buf->imported = 1;
    draw_buf->unaligned_data = data;
    return draw_buf;
}

static lv_result_t cpu_copy(const lv_draw_buf_interface_t * ifc, lv_draw_buf_t * dest, const lv_area_t * dest_area,
                            const lv_draw_buf_t * src, const lv_area_t * src_area)
{
    LV_UNUSED(ifc);
    lv_draw_buf_data_copy(lv_draw_buf_goto_xy(dest, dest_area->x1, dest_area->y1), dest->header.stride,
                          lv_draw_buf_goto_xy(src, src_area->x1, src_area->y1), src->header.stride,
                          dest->header.cf, lv_area_get_width(dest_area), lv_area_get_height(dest_area));

    if(LV_COLOR_FORMAT_IS_INDEXED(dest->header.cf) &&
       dest_area->x1 == 0 && dest_area->y1 == 0 &&
       lv_area_get_width(dest_area) == (int32_t)dest->header.w &&
       lv_area_get_height(dest_area) == (int32_t)dest->header.h) {
        lv_memcpy(dest->data, src->data, LV_COLOR_INDEXED_PALETTE_SIZE(dest->header.cf) * sizeof(lv_color32_t));
    }
    return LV_RESULT_OK;
}

static lv_result_t cpu_clear(const lv_draw_buf_interface_t * ifc, lv_draw_buf_t * buf, const lv_area_t * area)
{
    LV_UNUSED(ifc);
    lv_draw_buf_data_clear(lv_draw_buf_goto_xy(buf, area->x1, area->y1), buf->header.stride, buf->header.cf,
                           lv_area_get_width(area), lv_area_get_height(area));
    return LV_RESULT_OK;
}
