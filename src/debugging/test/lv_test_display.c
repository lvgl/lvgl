/**
 * @file lv_test_display.c
 *
 */

/*********************
 *      INCLUDES
 *********************/
#include "../../lvgl_public.h"
#if LV_USE_TEST

#include "../../core/lv_global.h"
#include "../../lvgl_private.h"
#include <stdlib.h>

/*********************
 *      DEFINES
 *********************/

/**********************
 *      TYPEDEFS
 **********************/

typedef struct {
    void * mem;                 /**< The memory from `malloc()` the draw buffer imports */
    lv_draw_buf_t * draw_buf;
} test_display_ctx_t;

/**********************
 *  STATIC PROTOTYPES
 **********************/
static void dummy_flush_cb(lv_display_t * disp, const lv_area_t * area, uint8_t * color_p);

static lv_result_t set_new_buffer(lv_display_t * disp, lv_color_format_t cf, int32_t hor_res, int32_t ver_res);
static void buf_changed_event_cb(lv_event_t * e);
static void delete_event_cb(lv_event_t * e);

/**********************
 *  STATIC VARIABLES
 **********************/

/**********************
 *      MACROS
 **********************/

/**********************
 *   GLOBAL FUNCTIONS
 **********************/

lv_display_t * lv_test_display_create(int32_t hor_res, int32_t ver_res)
{

    lv_display_t * disp = lv_display_create(hor_res, ver_res);
    lv_display_set_color_format(disp, LV_COLOR_FORMAT_XRGB8888);
    test_display_ctx_t * ctx = calloc(1, sizeof(test_display_ctx_t));
    if(ctx == NULL) {
        lv_display_delete(disp);
        return NULL;
    }
    lv_display_set_driver_data(disp, ctx);
    if(set_new_buffer(disp, LV_COLOR_FORMAT_XRGB8888, hor_res, ver_res) != LV_RESULT_OK) {
        lv_display_delete(disp);
        free(ctx);
        return NULL;
    }
    lv_display_set_render_mode(disp, LV_DISPLAY_RENDER_MODE_DIRECT);

    lv_display_set_flush_cb(disp, dummy_flush_cb);

    lv_display_add_event_cb(disp, buf_changed_event_cb, LV_EVENT_COLOR_FORMAT_CHANGED, NULL);
    lv_display_add_event_cb(disp, buf_changed_event_cb, LV_EVENT_RESOLUTION_CHANGED, NULL);
    lv_display_add_event_cb(disp, delete_event_cb, LV_EVENT_DELETE, NULL);

    return disp;
}

/**********************
 *   STATIC FUNCTIONS
 **********************/

/**
 * Import fresh memory as the display's only draw buffer, then free the previous buffer and its memory.
 * The memory comes from `malloc()` so the tests' checks of LVGL's heap don't count it.
 */
static lv_result_t set_new_buffer(lv_display_t * disp, lv_color_format_t cf, int32_t hor_res, int32_t ver_res)
{
    test_display_ctx_t * ctx = lv_display_get_driver_data(disp);
    const lv_draw_buf_interface_t * ifc = lv_display_get_draw_buf_interface(disp);
    uint32_t buf_size = lv_draw_buf_get_import_size(ifc, hor_res, ver_res, cf);
    void * mem = malloc(buf_size);
    LV_ASSERT_MALLOC(mem);
    if(mem == NULL) return LV_RESULT_INVALID;

    lv_draw_buf_t * draw_buf = lv_draw_buf_import(ifc, mem, buf_size, hor_res, ver_res, cf, LV_STRIDE_AUTO, 0);
    if(draw_buf == NULL) {
        free(mem);
        return LV_RESULT_INVALID;
    }

    lv_display_set_draw_buffers(disp, draw_buf, NULL, NULL);

    lv_draw_buf_destroy(ctx->draw_buf);
    free(ctx->mem);
    ctx->draw_buf = draw_buf;
    ctx->mem = mem;
    return LV_RESULT_OK;
}

static void buf_changed_event_cb(lv_event_t * e)
{
    lv_display_t * disp = lv_event_get_target(e);
    lv_color_format_t cf = lv_display_get_color_format(disp);
    int32_t hor_res = lv_display_get_original_horizontal_resolution(disp);
    int32_t ver_res = lv_display_get_original_vertical_resolution(disp);

    set_new_buffer(disp, cf, hor_res, ver_res);
}

static void delete_event_cb(lv_event_t * e)
{
    lv_display_t * disp = lv_event_get_target(e);
    test_display_ctx_t * ctx = lv_display_get_driver_data(disp);
    lv_draw_buf_destroy(ctx->draw_buf);
    free(ctx->mem);
    free(ctx);
}

static void dummy_flush_cb(lv_display_t * disp, const lv_area_t * area, uint8_t * color_p)
{
    LV_UNUSED(area);
    LV_UNUSED(color_p);
    lv_display_flush_ready(disp);
}

#endif /*LV_USE_TEST*/
