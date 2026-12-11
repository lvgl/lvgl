/**
 * @file lv_draw_buf_cpu.c
 *
 */

/*********************
 *      INCLUDES
 *********************/

#include "lv_draw_buf_private.h"
#include "../misc/lv_area_private.h"
#include "../dcache/lv_dcache_private.h"

/*********************
 *      DEFINES
 *********************/

/**********************
 *      TYPEDEFS
 **********************/

/**********************
 *  STATIC PROTOTYPES
 **********************/

static lv_draw_buf_t * cpu_import_unaligned(const lv_draw_buf_interface_t * ifc, void * data, uint32_t data_size,
                                            uint32_t w, uint32_t h, lv_color_format_t cf, uint32_t stride,
                                            lv_draw_buf_import_flag_t flags);

static uint32_t lcm(uint32_t a, uint32_t b);
static lv_draw_buf_t * cpu_alloc(const lv_draw_buf_interface_t * ifc, uint32_t w, uint32_t h, lv_color_format_t cf,
                                 uint32_t stride);
/**********************
 *  STATIC VARIABLES
 **********************/

const lv_draw_buf_interface_t lv_draw_buf_cpu_interface = {
    .map_cb = lv_draw_buf_cpu_map,
    .finish_cb = NULL,
    .alloc_display_cb = lv_draw_buf_cpu_alloc,
    .alloc_layer_cb = lv_draw_buf_cpu_alloc,
    .alloc_image_cb = lv_draw_buf_cpu_alloc,
    .alloc_glyph_cb = lv_draw_buf_cpu_alloc,
    .free_cb = lv_draw_buf_cpu_free,
    .import_cb = lv_draw_buf_cpu_import,
    .import_unaligned_cb = cpu_import_unaligned,
};

/**********************
 *      MACROS
 **********************/

/**********************
 *   GLOBAL FUNCTIONS
 **********************/

lv_draw_buf_t * lv_draw_buf_cpu_alloc(const lv_draw_buf_interface_t * ifc, uint32_t w, uint32_t h, lv_color_format_t cf)
{
    return cpu_alloc(ifc, w, h, cf, lv_draw_buf_get_stride(ifc, w, cf));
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

/**********************
 *   STATIC FUNCTIONS
 **********************/

static lv_draw_buf_t * cpu_import_unaligned(const lv_draw_buf_interface_t * ifc, void * data, uint32_t data_size,
                                            uint32_t w, uint32_t h, lv_color_format_t cf, uint32_t stride,
                                            lv_draw_buf_import_flag_t flags)
{
    lv_draw_buf_t * draw_buf = lv_draw_buf_cpu_import(ifc, data, data_size, w, h, cf, stride, flags);
    if(!draw_buf) {
        return NULL;
    }
    draw_buf->imported = 1;
    draw_buf->unaligned_data = data;
    return draw_buf;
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

static lv_draw_buf_t * cpu_alloc(const lv_draw_buf_interface_t * ifc, uint32_t w, uint32_t h, lv_color_format_t cf,
                                 uint32_t stride)
{
    lv_draw_buf_t * draw_buf = lv_malloc_zeroed(sizeof(lv_draw_buf_t));
    if(draw_buf == NULL) {
        return NULL;
    }

    const uint32_t line_size = lv_dcache_get_line_size();
    const uint32_t align = lcm(lv_draw_buf_get_align(ifc), line_size);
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
    return draw_buf;
}
