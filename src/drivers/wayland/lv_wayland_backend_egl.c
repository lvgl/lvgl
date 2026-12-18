/** @file lv_wayland_backend_egl.c
 *
 */

/*********************
 *      INCLUDES
 *********************/

#include "lv_wayland_private.h"

#if LV_WAYLAND_USE_EGL

#include "../../display/lv_display_private.h"
#include "../opengles/lv_opengles_texture_private.h"
#include "../opengles/lv_opengles_egl_private.h"

#include <wayland-egl.h>

/*********************
 *      DEFINES
 *********************/

/**********************
 *      TYPEDEFS
 **********************/

typedef struct {
    /* GPU render target, or software upload target. */
    lv_opengles_texture_t texture;

    struct wl_egl_window * egl_window;
    lv_opengles_egl_t * egl_ctx;
} lv_wl_egl_display_data_t;

/**********************
 *  STATIC PROTOTYPES
 **********************/

static lv_result_t wl_egl_init(void ** backend_data);
static void wl_egl_deinit(void * backend_ctx);
static void * wl_egl_init_display(void * backend_ctx, lv_display_t * display, int32_t width, int32_t height);
static void * wl_egl_resize_display(void * backend_ctx, lv_display_t * display);
static void wl_egl_deinit_display(void * backend_ctx, lv_display_t * display);
static void wl_egl_global_handler(void * backend_ctx, struct wl_registry * registry, uint32_t name,
                                  const char * interface, uint32_t version);

static void present(lv_display_t * disp);
#if LV_USE_DRAW_NANOVG || LV_USE_DRAW_OPENGLES
    static void egl_draw_buf_flush_cb(lv_display_t * disp, const lv_area_t * area, lv_draw_buf_t * draw_buf);
#else
    static void egl_flush_cb(lv_display_t * disp, const lv_area_t * area, uint8_t * px_map);
#endif
static void flush_wait_cb(lv_display_t * disp);
static void frame_done(void * data, struct wl_callback * callback, uint32_t time);

static lv_wl_egl_display_data_t * egl_create_display_data(lv_display_t * display,
                                                          int32_t width, int32_t height);
static void egl_destroy_display_data(lv_wl_egl_display_data_t * ddata);

static lv_egl_interface_t wl_egl_get_interface(lv_display_t * display);
static void * wl_egl_create_window(void * driver_data, const lv_egl_native_window_properties_t * properties);
static void wl_egl_destroy_window(void * driver_data, void * native_window);
static size_t wl_egl_select_config_cb(void * driver_data, const lv_egl_config_t * configs, size_t config_count);
static void wl_egl_flip_cb(void * driver_data, bool vsync);

/**********************
 *  STATIC VARIABLES
 **********************/


/* TODO: the opengl driver doesn't support multiple instances
 * so we can only handle one display per EGL instance
 * WIP: https://github.com/lvgl/lvgl/pull/9854 */
static bool has_display;
static const struct wl_callback_listener frame_listener = {
    .done = frame_done,
};

const lv_wayland_backend_ops_t wl_egl_ops = {
    .init = wl_egl_init,
    .deinit = wl_egl_deinit,
    .global_handler = wl_egl_global_handler,
};

const lv_wayland_backend_display_ops_t wl_egl_display_ops = {
    .init_display = wl_egl_init_display,
    .deinit_display = wl_egl_deinit_display,
    .resize_display = wl_egl_resize_display,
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

static void frame_done(void * data, struct wl_callback * callback, uint32_t time)
{
    LV_UNUSED(time);
    lv_display_t * display = data;
    wl_callback_destroy(callback);
    lv_display_flush_ready(display);
}

static lv_result_t wl_egl_init(void ** backend_data)
{
    LV_UNUSED(backend_data);
    *backend_data = NULL;
    has_display = false;
    return LV_RESULT_OK;
}

static void wl_egl_deinit(void * backend_ctx)
{
    LV_UNUSED(backend_ctx);
    has_display = false;
}

static lv_wl_egl_display_data_t * egl_create_display_data(lv_display_t * display,
                                                          int32_t width, int32_t height)
{
    lv_wl_egl_display_data_t * ddata = lv_zalloc(sizeof(*ddata));
    if(!ddata) {
        LV_LOG_WARN("Failed to allocate data for display");
        return NULL;
    }

    /* Set the backend display data immediately as we will need it
     * in the EGL window creation callback */
    lv_wayland_set_backend_display_data(display, ddata);

    lv_opengles_egl_set_display_color_format(display);

    /* Create EGL context */
    lv_egl_interface_t egl_interface = wl_egl_get_interface(display);
    ddata->egl_ctx = lv_opengles_egl_context_create(&egl_interface);
    if(!ddata->egl_ctx) {
        LV_LOG_WARN("Failed to create EGL context");
        goto egl_ctx_err;
    }
    lv_opengles_display_set_draw_unit(display);

    /* Let the opengles texture driver handle the texture lifetime */
    ddata->texture.is_texture_owner = true;

    /*Initialize the draw buffers and texture*/
    lv_result_t res = lv_opengles_texture_reshape(&ddata->texture, display, width, height);
    if(res != LV_RESULT_OK) {
        LV_LOG_WARN("Failed to create draw buffers");
        goto texture_err;
    }

    has_display = true;
    return ddata;

texture_err:
    lv_opengles_egl_context_destroy(ddata->egl_ctx);
egl_ctx_err:
    lv_wayland_set_backend_display_data(display, NULL);
    lv_free(ddata);
    return NULL;
}

static void egl_destroy_display_data(lv_wl_egl_display_data_t * ddata)
{
    if(!ddata) {
        return;
    }

    lv_opengles_texture_deinit(&ddata->texture);

    if(ddata->egl_ctx) {
        lv_opengles_egl_context_destroy(ddata->egl_ctx);
        ddata->egl_ctx = NULL;
    }

    LV_LOG_INFO("Deleted EGL display data");
    lv_free(ddata);
    has_display = false;
}

static void flush_wait_cb(lv_display_t * disp)
{
    while(disp->flushing) {
        wl_display_dispatch(lv_wl_ctx.wl_display);
    }
}

#if LV_USE_DRAW_NANOVG || LV_USE_DRAW_OPENGLES
/**
 * The draw unit has drawn into the texture of the display's buffer, which is shown
 */
static void egl_draw_buf_flush_cb(lv_display_t * disp, const lv_area_t * area, lv_draw_buf_t * draw_buf)
{
    LV_UNUSED(area);
    LV_UNUSED(draw_buf);
    present(disp);
}
#else
static void egl_flush_cb(lv_display_t * disp, const lv_area_t * area, uint8_t * px_map)
{
    LV_UNUSED(area);
    LV_UNUSED(px_map);
    present(disp);
}
#endif

/**
 * Show the rendered frame once its last area is flushed. The frame callback reports the flush ready
 */
static void present(lv_display_t * disp)
{
    if(!lv_display_flush_is_last(disp)) {
        lv_display_flush_ready(disp);
        return;
    }

    lv_wl_egl_display_data_t * ddata = lv_wayland_get_backend_display_data(disp);
    struct wl_surface * surface = lv_wayland_get_window_surface(disp);

    if(!surface) {
        lv_display_flush_ready(disp);
        return;
    }

    lv_opengles_texture_render_display(&ddata->texture, disp);

    /* Swap buffers through EGL */
    lv_opengles_egl_update(ddata->egl_ctx);

    /* Request frame callback for vsync */
    struct wl_callback * callback = wl_surface_frame(surface);
    wl_callback_add_listener(callback, &frame_listener, disp);
    wl_surface_damage(surface, 0, 0, lv_display_get_original_horizontal_resolution(disp),
                      lv_display_get_original_vertical_resolution(disp));
    wl_surface_commit(surface);
}

static void * wl_egl_init_display(void * backend_ctx, lv_display_t * display, int32_t width, int32_t height)
{
    LV_UNUSED(backend_ctx);
    if(has_display) {
        LV_LOG_INFO("The EGL backend can only handle one display at a time");
        return NULL;
    }
    lv_wl_egl_display_data_t * ddata = egl_create_display_data(display, width, height);
    if(!ddata) {
        LV_LOG_WARN("Failed to create display data");
        return NULL;
    }

#if LV_USE_DRAW_NANOVG || LV_USE_DRAW_OPENGLES
    lv_display_set_draw_buf_flush_cb(display, egl_draw_buf_flush_cb);
#else
    lv_display_set_flush_cb(display, egl_flush_cb);
#endif
    lv_display_set_flush_wait_cb(display, flush_wait_cb);
    lv_display_set_render_mode(display, LV_DISPLAY_RENDER_MODE_DIRECT);

    has_display = true;
    return ddata;
}

static void * wl_egl_resize_display(void * backend_ctx, lv_display_t * display)
{
    LV_UNUSED(backend_ctx);
    lv_wl_egl_display_data_t * ddata = lv_wayland_get_backend_display_data(display);

    int32_t width = lv_display_get_original_horizontal_resolution(display);
    int32_t height = lv_display_get_original_vertical_resolution(display);
    lv_result_t res = lv_opengles_texture_reshape(&ddata->texture, display, width, height);
    if(res != LV_RESULT_OK) {
        LV_LOG_ERROR("Failed to resize display");
        return ddata;
    }

    wl_egl_window_resize(ddata->egl_window, width, height, 0, 0);
    return ddata;
}

static void wl_egl_deinit_display(void * backend_ctx, lv_display_t * display)
{
    LV_UNUSED(backend_ctx);
    lv_wl_egl_display_data_t * ddata = lv_wayland_get_backend_display_data(display);

    egl_destroy_display_data(ddata);
    has_display = false;
}

static void wl_egl_global_handler(void * backend_ctx, struct wl_registry * registry, uint32_t name,
                                  const char * interface, uint32_t version)
{
    LV_UNUSED(backend_ctx);
    LV_UNUSED(registry);
    LV_UNUSED(name);
    LV_UNUSED(interface);
    LV_UNUSED(version);

    /* No specific Wayland globals needed for basic EGL support */
}

static lv_egl_interface_t wl_egl_get_interface(lv_display_t * display)
{
    return (lv_egl_interface_t) {
        .driver_data = display,
        .native_display = lv_wl_ctx.wl_display,
        .egl_platform = EGL_PLATFORM_WAYLAND_KHR,
        .select_config = wl_egl_select_config_cb,
        .flip_cb = wl_egl_flip_cb,
        .create_window_cb = wl_egl_create_window,
        .destroy_window_cb = wl_egl_destroy_window,
    };
}

static size_t wl_egl_select_config_cb(void * driver_data, const lv_egl_config_t * configs, size_t config_count)
{
    lv_display_t * display = (lv_display_t *)driver_data;
    return lv_opengles_egl_display_select_config(display, configs, config_count);
}

static void * wl_egl_create_window(void * driver_data, const lv_egl_native_window_properties_t * properties)
{
    LV_UNUSED(properties);
    lv_display_t * display = (lv_display_t *)driver_data;

    struct wl_surface * wl_surface = lv_wayland_get_window_surface(display);
    lv_wl_egl_display_data_t * ddata = lv_wayland_get_backend_display_data(display);

    if(!wl_surface) {
        LV_LOG_WARN("Failed to get Wayland surface");
        return NULL;
    }

    ddata->egl_window = wl_egl_window_create(wl_surface,
                                             lv_display_get_original_horizontal_resolution(display),
                                             lv_display_get_original_vertical_resolution(display));
    if(!ddata->egl_window) {
        LV_LOG_WARN("Failed to create wl_egl_window");
        return NULL;
    }

    return ddata->egl_window;
}

static void wl_egl_destroy_window(void * driver_data, void * native_window)
{
    lv_display_t * display = (lv_display_t *)driver_data;
    lv_wl_egl_display_data_t * ddata = lv_wayland_get_backend_display_data(display);

    LV_ASSERT(ddata->egl_window == native_window);
    LV_UNUSED(native_window);

    if(ddata->egl_window) {
        wl_egl_window_destroy(ddata->egl_window);
        ddata->egl_window = NULL;
    }
}

static void wl_egl_flip_cb(void * driver_data, bool vsync)
{
    LV_UNUSED(driver_data);
    LV_UNUSED(vsync);

    /* For Wayland, buffer swapping is handled by the compositor
     * through wl_surface_commit() which is called in the flush callback */
}

#endif /*LV_WAYLAND_USE_EGL*/
