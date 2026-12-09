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

static void cpu_unmap(const lv_draw_buf_interface_t * ifc, lv_draw_buf_mapping_t * mapping);
static lv_draw_buf_t * cpu_import_unaligned(const lv_draw_buf_interface_t * ifc, void * data, uint32_t data_size,
                                            uint32_t w, uint32_t h, lv_color_format_t cf, uint32_t stride,
                                            lv_draw_buf_import_flag_t flags);

/**********************
 *  STATIC VARIABLES
 **********************/

const lv_draw_buf_interface_t lv_draw_buf_cpu_interface = {
    .map_cb = lv_draw_buf_cpu_map,
    .unmap_cb = cpu_unmap,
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

/**********************
 *   STATIC FUNCTIONS
 **********************/

static void cpu_unmap(const lv_draw_buf_interface_t * ifc, lv_draw_buf_mapping_t * mapping)
{
    LV_UNUSED(ifc);
    LV_UNUSED(mapping);
}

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
