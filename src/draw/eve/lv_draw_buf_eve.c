/**
 * @file lv_draw_buf_eve.c
 *
 */

/*********************
 *      INCLUDES
 *********************/

#include "lv_draw_eve_private.h"

#if LV_USE_DRAW_EVE

#include "../lv_draw_buf_private.h"

/*********************
 *      DEFINES
 *********************/

/**********************
 *      TYPEDEFS
 **********************/

/**********************
 *  STATIC PROTOTYPES
 **********************/

static lv_draw_buf_t * buf_alloc_no_memory(const lv_draw_buf_interface_t * ifc, uint32_t w, uint32_t h,
                                           lv_color_format_t cf);
static lv_result_t buf_map(const lv_draw_buf_interface_t * ifc, lv_draw_buf_t * buf, const lv_area_t * area,
                           lv_draw_buf_access_t access, lv_draw_buf_mapping_t * mapping);
static lv_result_t buf_reshape(const lv_draw_buf_interface_t * ifc, lv_draw_buf_t * buf, lv_color_format_t cf,
                               uint32_t w, uint32_t h, uint32_t stride);
static void buf_free(const lv_draw_buf_interface_t * ifc, lv_draw_buf_t * buf);

/**********************
 *  STATIC VARIABLES
 **********************/

/**********************
 *      MACROS
 **********************/

/**********************
 *   GLOBAL FUNCTIONS
 **********************/

void lv_draw_buf_eve_init_interface(lv_draw_eve_unit_t * u)
{
    /*The display and layers are drawn into EVE's display list, so their buffers hold no pixels.
     *Images and glyphs are CPU memory: EVE uploads them to RAM_G when it draws them.
     *EVE can't draw into CPU memory, so it can't import it*/
    u->buf_ifc = (lv_draw_buf_interface_t) {
        .alloc_display_cb = buf_alloc_no_memory,
        .alloc_layer_cb = buf_alloc_no_memory,
        .alloc_image_cb = lv_draw_buf_cpu_alloc,
        .alloc_glyph_cb = lv_draw_buf_cpu_alloc,
        .free_cb = buf_free,
        .map_cb = buf_map,
        .reshape_cb = buf_reshape,
        .ctx = u,
    };
}

/**********************
 *   STATIC FUNCTIONS
 **********************/

/*
 * Allocate a buffer with a header and no pixels, for the display and layers.
 */
static lv_draw_buf_t * buf_alloc_no_memory(const lv_draw_buf_interface_t * ifc, uint32_t w, uint32_t h,
                                           lv_color_format_t cf)
{
    LV_PROFILER_DRAW_BEGIN;
    lv_draw_buf_t * buf = lv_malloc_zeroed(sizeof(*buf));
    if(buf == NULL) {
        LV_PROFILER_DRAW_END;
        return NULL;
    }

    const uint32_t stride = lv_draw_buf_get_stride(ifc, w, cf);
    buf->header.magic = LV_DRAW_BUF_HEADER_MAGIC;
    buf->header.w = w;
    buf->header.h = h;
    buf->header.cf = cf;
    buf->header.stride = stride;
    LV_PROFILER_DRAW_END;
    return buf;
}

/*
 * Map a CPU buffer. A buffer without memory returns LV_RESULT_INVALID, because the display list can't be read back,
 * so a clear or a copy does nothing for it.
 */
static lv_result_t buf_map(const lv_draw_buf_interface_t * ifc, lv_draw_buf_t * buf, const lv_area_t * area,
                           lv_draw_buf_access_t access, lv_draw_buf_mapping_t * mapping)
{
    /*The display list can't be read back, so buffers without memory can't be mapped*/
    if(!buf->is_cpu_buf) return LV_RESULT_INVALID;
    return lv_draw_buf_cpu_map(ifc, buf, area, access, mapping);
}

/*
 * Any shape fits a buffer without memory, as there is no content to keep. A CPU buffer must fit its `data_size`.
 */
static lv_result_t buf_reshape(const lv_draw_buf_interface_t * ifc, lv_draw_buf_t * buf, lv_color_format_t cf,
                               uint32_t w, uint32_t h, uint32_t stride)
{
    LV_UNUSED(ifc);
    /*The display and layers hold no pixels, so any shape fits*/
    if(!buf->is_cpu_buf) return LV_RESULT_OK;
    const lv_draw_buf_cpu_t * cpu_buf = (const lv_draw_buf_cpu_t *)buf;
    return lv_draw_buf_calculate_size(w, h, cf, stride) <= cpu_buf->data_size ? LV_RESULT_OK : LV_RESULT_INVALID;
}

/*
 * Free a buffer without memory, or hand a CPU buffer to `lv_draw_buf_cpu_free()`.
 */
static void buf_free(const lv_draw_buf_interface_t * ifc, lv_draw_buf_t * buf)
{
    LV_PROFILER_DRAW_BEGIN;
    if(buf->is_cpu_buf) {
        lv_draw_buf_cpu_free(ifc, buf);
        LV_PROFILER_DRAW_END;
        return;
    }

    /*Poison the magic before freeing so UAF access can be detected*/
    buf->header.magic = LV_IMAGE_HEADER_DEADBEEF;
    lv_free(buf);
    LV_PROFILER_DRAW_END;
}

#endif /*LV_USE_DRAW_EVE*/
