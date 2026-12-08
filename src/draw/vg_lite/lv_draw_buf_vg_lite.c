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

#endif /*LV_USE_DRAW_VG_LITE*/
