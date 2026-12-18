/**
 * @file lv_opengles_pbuffer.c
 *
 */

/*********************
 *      INCLUDES
 *********************/
#include "../../lvgl_public.h"

#if LV_USE_OPENGLES_PBUFFER

#include "lv_opengles_pbuffer.h"
#include "glad/include/glad/egl.h"
#include "lv_opengles_private.h"
#include "lv_opengles_egl_private.h"
#include "../../draw/lv_draw_buf_private.h"

/*********************
 *      DEFINES
 *********************/

/**********************
 *      TYPEDEFS
 **********************/

struct _lv_opengles_pbuffer {
    lv_opengles_egl_t * egl_ctx;
    lv_egl_interface_t egl_interface;
    lv_draw_buf_t * draw_buf;
    int32_t width;
    int32_t height;
};

typedef struct _lv_opengles_pbuffer lv_pbuffer_ctx_t;

/**********************
 *  STATIC PROTOTYPES
 **********************/

static void flush_cb(lv_display_t * disp, const lv_area_t * area, lv_draw_buf_t * draw_buf);
static void display_delete_cb(lv_event_t * e);
static void * create_surface_cb(void * driver_data, const lv_egl_create_surface_params_t * params);
static size_t select_config_cb(void * driver_data, const lv_egl_config_t * configs, size_t config_count);
static void flip_cb(void * driver_data, bool vsync);

/**********************
 *  STATIC VARIABLES
 **********************/

/**********************
 *      MACROS
 **********************/

/**********************
 *   GLOBAL FUNCTIONS
 **********************/

lv_display_t * lv_opengles_pbuffer_create(int32_t hor_res, int32_t ver_res)
{
    lv_pbuffer_ctx_t * ctx = lv_zalloc(sizeof(*ctx));
    LV_ASSERT_MALLOC(ctx);
    if(!ctx) {
        LV_LOG_ERROR("Failed to allocate the pbuffer context");
        return NULL;
    }

    ctx->width = hor_res;
    ctx->height = ver_res;

    lv_display_t * disp = lv_display_create(hor_res, ver_res);
    if(!disp) {
        LV_LOG_ERROR("Failed to create the pbuffer display");
        lv_free(ctx);
        return NULL;
    }

    ctx->egl_interface = (lv_egl_interface_t) {
        .driver_data = ctx,
        .native_display = EGL_DEFAULT_DISPLAY,
        .egl_platform = EGL_PLATFORM_SURFACELESS_MESA,
        .select_config = select_config_cb,
        .flip_cb = flip_cb,
        .create_surface_cb = create_surface_cb,
        .destroy_surface_cb = NULL, /* default eglDestroySurface */
        .create_window_cb = NULL,
        .destroy_window_cb = NULL,
    };

    ctx->egl_ctx = lv_opengles_egl_context_create(&ctx->egl_interface);
    if(!ctx->egl_ctx) {
        LV_LOG_ERROR("Failed to create the EGL context for the pbuffer display");
        lv_display_delete(disp);
        lv_free(ctx);
        return NULL;
    }
    lv_opengles_display_set_draw_unit(disp);

    ctx->draw_buf = lv_draw_buf_create_display(lv_display_get_draw_buf_interface(disp),
                                               hor_res, ver_res, LV_COLOR_FORMAT_XRGB8888);
    if(!ctx->draw_buf) {
        LV_LOG_ERROR("Failed to create the pbuffer draw buffer");
        lv_display_delete(disp);
        lv_opengles_pbuffer_destroy(ctx);
        return NULL;
    }

    lv_display_set_driver_data(disp, ctx);
    lv_display_set_color_format(disp, LV_COLOR_FORMAT_XRGB8888);
    lv_display_set_draw_buffers(disp, ctx->draw_buf, NULL, NULL);
    lv_display_add_event_cb(disp, display_delete_cb, LV_EVENT_DELETE, ctx);
    lv_display_set_render_mode(disp, LV_DISPLAY_RENDER_MODE_FULL);
    lv_display_set_draw_buf_flush_cb(disp, flush_cb);

    LV_LOG_INFO("EGL pbuffer display created (%" LV_PRId32 "x%" LV_PRId32 ", OpenGL ES %d)",
                hor_res, ver_res, (int)lv_opengles_egl_get_gles_version(ctx->egl_ctx));

    return disp;
}

lv_result_t lv_opengles_pbuffer_read_to_draw_buf(lv_display_t * display, lv_draw_buf_t * draw_buf)
{
    lv_pbuffer_ctx_t * ctx = lv_display_get_driver_data(display);
    if(!ctx || !draw_buf) {
        return LV_RESULT_INVALID;
    }

    const int32_t w = draw_buf->header.w;
    const int32_t h = draw_buf->header.h;

    if(w != ctx->width || h != ctx->height) {
        LV_LOG_ERROR("Draw buffer size mismatch: expected %" LV_PRId32 "x%" LV_PRId32
                     ", got %" LV_PRId32 "x%" LV_PRId32,
                     ctx->width, ctx->height, w, h);
        return LV_RESULT_INVALID;
    }

    if(draw_buf->header.cf != ctx->draw_buf->header.cf) {
        LV_LOG_ERROR("Unsupported color format for readback: %d", (int)draw_buf->header.cf);
        return LV_RESULT_INVALID;
    }

    if(draw_buf == ctx->draw_buf) {
        return LV_RESULT_OK;
    }

    lv_draw_buf_mapping_t src;
    if(lv_draw_buf_map(ctx->draw_buf, NULL, LV_DRAW_BUF_ACCESS_READ, &src) != LV_RESULT_OK) {
        LV_LOG_ERROR("Couldn't map the display's draw buffer");
        return LV_RESULT_INVALID;
    }
    lv_draw_buf_mapping_t dest;
    if(lv_draw_buf_map(draw_buf, NULL, LV_DRAW_BUF_ACCESS_WRITE, &dest) != LV_RESULT_OK) {
        LV_LOG_ERROR("Couldn't map the draw buffer for readback");
        lv_draw_buf_unmap(&src);
        return LV_RESULT_INVALID;
    }

    const uint32_t row_size = w * lv_color_format_get_size(draw_buf->header.cf);
    for(int32_t y = 0; y < h; y++) {
        lv_memcpy(lv_draw_buf_mapping_goto_xy(&dest, 0, y), lv_draw_buf_mapping_goto_xy(&src, 0, y), row_size);
    }
    lv_draw_buf_unmap(&dest);
    lv_draw_buf_unmap(&src);

    return LV_RESULT_OK;
}

uint8_t lv_opengles_pbuffer_get_gles_version(lv_display_t * display)
{
    lv_pbuffer_ctx_t * ctx = lv_display_get_driver_data(display);
    if(!ctx) {
        return 0;
    }
    return lv_opengles_egl_get_gles_version(ctx->egl_ctx);
}

lv_opengles_pbuffer_t * lv_opengles_pbuffer_get_handle(lv_display_t * display)
{
    return lv_display_get_driver_data(display);
}

void lv_opengles_pbuffer_destroy(lv_opengles_pbuffer_t * pbuffer)
{
    if(!pbuffer) {
        return;
    }

    lv_opengles_deinit();
    lv_opengles_egl_context_destroy(pbuffer->egl_ctx);

    /* Left only if the display wasn't fully created: otherwise it went with the display */
    lv_draw_buf_destroy(pbuffer->draw_buf);
    pbuffer->draw_buf = NULL;
    lv_free(pbuffer);
}

/**********************
 *   STATIC FUNCTIONS
 **********************/

/**
 * NanoVG has drawn into the FBO of the display's buffer, which is read through a mapping: nothing to show
 */
static void flush_cb(lv_display_t * disp, const lv_area_t * area, lv_draw_buf_t * draw_buf)
{
    LV_UNUSED(area);
    LV_UNUSED(draw_buf);
    lv_display_flush_ready(disp);
}

/**
 * Free the draw buffer with the display: lv_deinit() deletes the displays before the draw units,
 * and the buffer belongs to a draw unit's interface
 */
static void display_delete_cb(lv_event_t * e)
{
    lv_pbuffer_ctx_t * ctx = lv_event_get_user_data(e);
    lv_draw_buf_destroy(ctx->draw_buf);
    ctx->draw_buf = NULL;
}

static void * create_surface_cb(void * driver_data, const lv_egl_create_surface_params_t * params)
{
    lv_pbuffer_ctx_t * ctx = (lv_pbuffer_ctx_t *)driver_data;

    const EGLint pbuffer_attribs[] = {
        EGL_WIDTH, ctx->width,
        EGL_HEIGHT, ctx->height,
        EGL_NONE
    };

    return eglCreatePbufferSurface(params->display, params->config, pbuffer_attribs);
}

static size_t select_config_cb(void * driver_data, const lv_egl_config_t * configs, size_t config_count)
{
    lv_pbuffer_ctx_t * ctx = (lv_pbuffer_ctx_t *)driver_data;

    for(size_t i = 0; i < config_count; ++i) {
        LV_LOG_TRACE("Got config %zu %#x %dx%d RGBA(%d,%d,%d,%d) buffer size %d depth %d samples %d stencil %d "
                     "surface type %#x renderable type %#x",
                     i, configs[i].id, configs[i].max_width, configs[i].max_height,
                     configs[i].r_bits, configs[i].g_bits, configs[i].b_bits, configs[i].a_bits,
                     configs[i].buffer_size, configs[i].depth, configs[i].samples, configs[i].stencil,
                     configs[i].surface_type, configs[i].renderable_type);
    }

    for(size_t i = 0; i < config_count; ++i) {
        const bool is_pbuffer = (configs[i].surface_type & EGL_PBUFFER_BIT) != 0;
        const bool resolution_fits = configs[i].max_width >= ctx->width &&
                                     configs[i].max_height >= ctx->height;
        const bool is_rgb8 = configs[i].r_bits == 8 && configs[i].g_bits == 8 && configs[i].b_bits == 8;
        const bool is_es2_capable = (configs[i].renderable_type & EGL_OPENGL_ES2_BIT) != 0;

        if(is_pbuffer && resolution_fits && is_rgb8 && is_es2_capable && configs[i].samples == 0) {
            LV_LOG_INFO("Choosing pbuffer config %zu (%#x)", i, configs[i].id);
            return i;
        }
    }

    LV_LOG_ERROR("Failed to find a suitable pbuffer EGL config");
    return config_count;
}

static void flip_cb(void * driver_data, bool vsync)
{
    LV_UNUSED(driver_data);
    LV_UNUSED(vsync);
    /* Nothing to present: the pbuffer is off-screen. */
}

#endif /*LV_USE_OPENGLES_PBUFFER*/
