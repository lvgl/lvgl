/**
 * @file lv_draw_buf_vg_lite.c
 *
 */

/*********************
 *      INCLUDES
 *********************/

#include "lv_draw_vg_lite.h"

#if LV_USE_DRAW_VG_LITE

#include "../lv_draw_buf_private.h"
#include "lv_vg_lite_utils.h"
#include "lv_draw_vg_lite_type.h"

/*********************
 *      DEFINES
 *********************/

/**********************
 *      TYPEDEFS
 **********************/

/**********************
 *  STATIC PROTOTYPES
 **********************/

static void init_handlers(lv_draw_buf_handlers_t * handlers);

static uint32_t width_to_stride(uint32_t w, lv_color_format_t color_format);

static void buf_finish(const lv_draw_buf_interface_t * ifc, lv_draw_buf_t * buf, lv_draw_buf_access_t access);
static uint32_t buf_import_stride(const lv_draw_buf_interface_t * ifc, uint32_t w, lv_color_format_t cf);
static lv_result_t buf_clear(const lv_draw_buf_interface_t * ifc, lv_draw_buf_t * buf, const lv_area_t * area);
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

void lv_draw_buf_vg_lite_init_handlers(void)
{
    init_handlers(lv_draw_buf_get_handlers());
    init_handlers(lv_draw_buf_get_font_handlers());
    init_handlers(lv_draw_buf_get_image_handlers());
}

/*
 * Shared memory model (see `lv_draw_buf_shared_map()`).
 * The stride is the one the GPU expects (`lv_vg_lite_width_to_stride()`) and the start is aligned to 64 bytes. A
 * format VG-Lite never draws gets the CPU renderer's stride.
 * `buf_finish()` (`finish_cb`) calls `lv_vg_lite_finish()` before every map, and `buf_free()` waits with
 * `vg_lite_finish()` and frees the resources the unit still queued for the buffer.
 * `buf_clear()` clears with the GPU inside a scissor on the area. For indexed formats and formats the GPU can't draw
 * it returns `LV_RESULT_INVALID`, so the core clears them on the CPU.
 */
void lv_draw_buf_vg_lite_init_interface(struct _lv_draw_vg_lite_unit_t * u)
{
    u->buf_ifc = (lv_draw_buf_interface_t) {
        .alloc_display_cb = lv_draw_buf_cpu_alloc,
        .alloc_glyph_cb = lv_draw_buf_cpu_alloc,
        .alloc_image_cb = lv_draw_buf_cpu_alloc,
        .alloc_layer_cb = lv_draw_buf_cpu_alloc,
        .free_cb = buf_free,
        .finish_cb = buf_finish,
        .map_cb = lv_draw_buf_shared_map,
        .unmap_cb = lv_draw_buf_shared_unmap,
        .import_cb = lv_draw_buf_cpu_import,
        .import_unaligned_cb = lv_draw_buf_import_copy,
        .stride_cb = buf_import_stride,
        .align = 64,
        .clear_cb = buf_clear,
        /*TODO: Use the GPU to copy, for now let it fallback to CPU*/
        .copy_cb = NULL,
        .ctx = u,
    } ;
}


/**********************
 *   STATIC FUNCTIONS
 **********************/

static uint32_t width_to_stride(uint32_t w, lv_color_format_t color_format)
{
    vg_lite_buffer_format_t fmt;
    if(!lv_vg_lite_try_vg_fmt(color_format, &fmt)) {
        /*VG-Lite never reads or writes this format, so use the stride the CPU renderer uses*/
        uint32_t width_byte = (w * lv_color_format_get_bpp(color_format) + 7) >> 3;
        return LV_ROUND_UP(width_byte, LV_DRAW_BUF_STRIDE_ALIGN);
    }

    return lv_vg_lite_width_to_stride(w, fmt);
}

static void init_handlers(lv_draw_buf_handlers_t * handlers)
{
    LV_ASSERT_NULL(handlers);
    handlers->width_to_stride_cb = width_to_stride;
}

static uint32_t buf_import_stride(const lv_draw_buf_interface_t * ifc, uint32_t w, lv_color_format_t cf)
{
    LV_UNUSED(ifc);
    return width_to_stride(w, cf);
}

static void buf_finish(const lv_draw_buf_interface_t * ifc, lv_draw_buf_t * buf, lv_draw_buf_access_t access)
{
    LV_UNUSED(buf);
    LV_UNUSED(access);
    lv_draw_vg_lite_unit_t * u = (lv_draw_vg_lite_unit_t *)ifc->ctx;
    lv_vg_lite_finish(u);
}

static lv_result_t buf_clear(const lv_draw_buf_interface_t * ifc, lv_draw_buf_t * buf, const lv_area_t * area)
{
    vg_lite_buffer_format_t fmt;
    if(LV_COLOR_FORMAT_IS_INDEXED(buf->header.cf) || !lv_vg_lite_try_vg_fmt(buf->header.cf, &fmt)) {
        return LV_RESULT_INVALID;
    }
    lv_draw_vg_lite_unit_t * u = (lv_draw_vg_lite_unit_t *)ifc->ctx;
    vg_lite_buffer_t vg_buf;
    lv_vg_lite_buffer_from_draw_buf(&vg_buf, buf);

    lv_area_t old_scissor_area = u->current_scissor_area;
    lv_vg_lite_set_scissor_area(u, area);
    lv_vg_lite_clear(&vg_buf, area, 0);
    lv_vg_lite_set_scissor_area(u, &old_scissor_area);
    return LV_RESULT_OK;
}

static void buf_free(const lv_draw_buf_interface_t * ifc, lv_draw_buf_t * buf)
{
    /* vg_lite_finish instead of lv_vg_lite_finish(): it releases the
     * unit's pending resources, which destroys buffers, and it resets the scissor cache */
    LV_VG_LITE_CHECK_ERROR(vg_lite_finish(), {});
    lv_draw_buf_cpu_free(ifc, buf);
}

#endif /*LV_USE_DRAW_VG_LITE*/
