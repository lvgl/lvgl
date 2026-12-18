/**
 * @file lv_opengles_texture.c
 *
 */

/*********************
 *      INCLUDES
 *********************/

#include "../../lvgl_public.h"

#if LV_USE_OPENGLES

#include "lv_opengles_debug.h"

#include "lv_opengles_private.h"
#include "lv_opengles_texture_private.h"
#include "../../draw/opengles/lv_draw_opengles.h"
#include "../../draw/nanovg/lv_draw_nanovg.h"
#include "../../display/lv_display_private.h"

#include <stdlib.h>

/*********************
 *      DEFINES
 *********************/

/*With a GPU draw unit the display's buffer is a texture the unit draws into, else the display's buffer is uploaded
 *into the texture*/
#define DISPLAY_BUF_IS_TEXTURE (LV_USE_DRAW_NANOVG || LV_USE_DRAW_OPENGLES)

/**********************
 *      TYPEDEFS
 **********************/

/**********************
 *  STATIC PROTOTYPES
 **********************/

static lv_display_t * lv_opengles_texture_create_common(int32_t w, int32_t h, unsigned int texture_id);
static lv_result_t lv_opengles_texture_create_draw_buffers(lv_opengles_texture_t * texture, lv_display_t * display);
#if DISPLAY_BUF_IS_TEXTURE
    static void draw_buf_flush_cb(lv_display_t * disp, const lv_area_t * area, lv_draw_buf_t * draw_buf);
#else
    static void lv_opengles_texture_attach_to_display(lv_opengles_texture_t * texture, lv_display_t * disp);
    static unsigned int create_texture(int32_t w, int32_t h, lv_color_format_t cf);
    static void flush_cb(lv_display_t * disp, const lv_area_t * area, uint8_t * px_map);
#endif
static void release_disp_cb(lv_event_t * e);
static inline unsigned int lv_opengles_texture_get_texture_id_internal(lv_display_t * disp);

/**********************
 *  STATIC VARIABLES
 **********************/

/**********************
 *      MACROS
 **********************/

/**********************
 *   GLOBAL FUNCTIONS
 **********************/

lv_display_t * lv_opengles_texture_create(int32_t w, int32_t h)
{
    lv_display_t * display = lv_opengles_texture_create_common(w, h, 0);
    if(!display) {
        LV_LOG_ERROR("Failed to create display");
        return NULL;
    }
#if !DISPLAY_BUF_IS_TEXTURE
    lv_opengles_texture_t * texture = lv_display_get_driver_data(display);
    unsigned int texture_id = create_texture(w, h, lv_display_get_color_format(display));
    if(texture_id == GL_NONE) {
        LV_LOG_ERROR("Failed to create texture");
        lv_display_delete(display);
        return NULL;
    }
    texture->texture_id = texture_id;
    texture->is_texture_owner = true;
    /* Attach the texture to the display after the texture id has been set*/
    lv_opengles_texture_attach_to_display(texture, display);
#endif /*!DISPLAY_BUF_IS_TEXTURE*/
    return display;
}

lv_display_t * lv_opengles_texture_create_from_texture_id(int32_t w, int32_t h, unsigned int texture_id)
{
#if LV_USE_DRAW_NANOVG
    LV_UNUSED(w);
    LV_UNUSED(h);
    LV_UNUSED(texture_id);
    LV_LOG_WARN("NanoVG draws into its own FBO: a display can't use an existing texture");
    return NULL;
#else
    lv_display_t * display = lv_opengles_texture_create_common(w, h, texture_id);
    if(!display) {
        LV_LOG_ERROR("Failed to create display");
        return NULL;
    }
#if !LV_USE_DRAW_OPENGLES
    /* Attach the texture to the display after the texture id has been set*/
    lv_opengles_texture_attach_to_display(lv_display_get_driver_data(display), display);
#endif /*!LV_USE_DRAW_OPENGLES*/
    return display;
#endif /*LV_USE_DRAW_NANOVG*/
}

lv_result_t lv_opengles_texture_reshape(lv_opengles_texture_t * texture, lv_display_t * display, int32_t width,
                                        int32_t height)
{
    LV_ASSERT(display != NULL);
    LV_ASSERT(texture != NULL);
#if DISPLAY_BUF_IS_TEXTURE
    /*The display gets a buffer of the new resolution. The application's texture keeps its size, so the display
     *gets its own texture instead*/
    LV_UNUSED(width);
    LV_UNUSED(height);
    texture->texture_id = 0;
#if LV_USE_DRAW_OPENGLES
    lv_draw_buf_t * app_buf = texture->app_buf;
    texture->app_buf = NULL;
    lv_result_t res = lv_opengles_texture_create_draw_buffers(texture, display);
    lv_draw_buf_destroy(app_buf);
    return res;
#else
    return lv_opengles_texture_create_draw_buffers(texture, display);
#endif /*LV_USE_DRAW_OPENGLES*/
#else
    unsigned int new_texture = create_texture(width, height, lv_display_get_color_format(display));
    if(new_texture == GL_NONE) {
        LV_LOG_ERROR("Failed to reshape texture. Couldn't acquire new texture from GPU");
        return LV_RESULT_INVALID;
    }

    uint32_t stride = lv_draw_buf_get_stride(lv_display_get_draw_buf_interface(display), width,
                                             lv_display_get_color_format(display));
    uint32_t buf_size = stride * height;
    uint8_t * buffer = lv_realloc(texture->fb1, buf_size);
    LV_ASSERT_MALLOC(buffer);
    if(!buffer) {
        GL_CALL(glDeleteTextures(1, &new_texture));
        LV_LOG_ERROR("Failed to reshape texture. Couldn't resize buffer");
        return LV_RESULT_INVALID;
    }
    texture->fb1 = buffer;

    lv_display_set_buffers(display, texture->fb1, NULL, buf_size, lv_display_get_render_mode(display));

    if(texture->is_texture_owner && texture->texture_id != 0) {
        GL_CALL(glDeleteTextures(1, &texture->texture_id));
    }
    texture->texture_id = new_texture;
    lv_opengles_texture_attach_to_display(texture, display);
    return LV_RESULT_OK;
#endif /*DISPLAY_BUF_IS_TEXTURE*/
}

#if !DISPLAY_BUF_IS_TEXTURE
static void lv_opengles_texture_attach_to_display(lv_opengles_texture_t * texture, lv_display_t * display)
{
    LV_ASSERT(display != NULL);
    display->layer_head->user_data = (void *)(lv_uintptr_t)texture->texture_id;
}
#endif /*!DISPLAY_BUF_IS_TEXTURE*/

static lv_result_t lv_opengles_texture_create_draw_buffers(lv_opengles_texture_t * texture, lv_display_t * display)
{
#if DISPLAY_BUF_IS_TEXTURE
#if LV_USE_DRAW_OPENGLES
    if(texture->texture_id != 0) {
        /*OpenGL ES draws into the application's texture*/
        lv_draw_buf_t * buf = lv_draw_opengles_buf_create_from_texture(texture->texture_id,
                                                                       lv_display_get_horizontal_resolution(display),
                                                                       lv_display_get_vertical_resolution(display),
                                                                       lv_display_get_color_format(display));
        if(buf == NULL) {
            return LV_RESULT_INVALID;
        }
        lv_display_set_draw_buffers(display, buf, NULL, NULL);
        lv_display_set_render_mode(display, LV_DISPLAY_RENDER_MODE_DIRECT);
        texture->app_buf = buf;
        return LV_RESULT_OK;
    }
#else
    LV_UNUSED(texture);
#endif /*LV_USE_DRAW_OPENGLES*/
    /*The texture keeps its content between frames, so only the changed areas are drawn*/
    lv_display_render_mode_t mode = display->render_mode;
    if(mode == LV_DISPLAY_RENDER_MODE_PARTIAL) mode = LV_DISPLAY_RENDER_MODE_DIRECT;
    return lv_display_create_draw_buffers(display, 1, 0, mode);
#else
    int32_t w = lv_display_get_horizontal_resolution(display);
    int32_t h = lv_display_get_vertical_resolution(display);
    uint32_t stride = lv_draw_buf_get_stride(lv_display_get_draw_buf_interface(display), w,
                                             lv_display_get_color_format(display));
    uint32_t buf_size = stride * h;
    texture->fb1 = lv_malloc(buf_size);
    LV_ASSERT_MALLOC(texture->fb1);
    if(!texture->fb1) {
        return LV_RESULT_INVALID;
    }
    lv_display_set_buffers(display, texture->fb1, NULL, buf_size, LV_DISPLAY_RENDER_MODE_DIRECT);
    return LV_RESULT_OK;
#endif /*DISPLAY_BUF_IS_TEXTURE*/
}

void lv_opengles_texture_deinit(lv_opengles_texture_t * texture)
{
#if LV_USE_DRAW_OPENGLES
    lv_draw_buf_destroy(texture->app_buf);
    texture->app_buf = NULL;
#elif !LV_USE_DRAW_NANOVG
    lv_free(texture->fb1);
#endif

    if(texture->is_texture_owner && texture->texture_id != 0) {
        GL_CALL(glDeleteTextures(1, &texture->texture_id));
    }
}

void lv_opengles_texture_render_display(lv_opengles_texture_t * texture, lv_display_t * display)
{
    LV_ASSERT(texture != NULL);
    LV_ASSERT(display != NULL);

    /*The rotation is applied while rendering, so the viewport is never rotated*/
    lv_opengles_viewport(0, 0, lv_display_get_original_horizontal_resolution(display),
                         lv_display_get_original_vertical_resolution(display));

    lv_opengles_render_params_t params;
    lv_opengles_render_params_init(&params);
#if DISPLAY_BUF_IS_TEXTURE
    /*The draw unit has rendered into the texture of the display's buffer: draw it into the window*/
    LV_UNUSED(texture);
    params.texture = lv_opengles_texture_get_texture_id_internal(display);
    if(params.texture == 0) {
        return;
    }
    /*The texture has GL's bottom-up rows*/
    params.v_flip = true;
#if LV_USE_DRAW_NANOVG
    GL_CALL(glBindFramebuffer(GL_FRAMEBUFFER, 0));
    lv_opengles_reinit_state();
    /*The FBO holds premultiplied RGBA*/
    params.rb_swap = false;
    params.cf = LV_COLOR_FORMAT_ARGB8888_PREMULTIPLIED;
#else
    /*OpenGL ES keeps LVGL's channel order in the texture*/
    params.rb_swap = true;
#endif /*LV_USE_DRAW_NANOVG*/
#else
    /*Upload the software rendered buffer of the display, then render it*/
    if(lv_opengles_texture_upload_display_buf(texture->texture_id, display, texture->fb1) != LV_RESULT_OK) {
        return;
    }

    const lv_color_format_t cf = lv_display_get_color_format(display);
    params.h_flip = false;
    params.v_flip = false;
    params.rb_swap = lv_opengles_color_format_is_rb_swap(cf);
    params.cf = cf;
#endif /*DISPLAY_BUF_IS_TEXTURE*/
    lv_opengles_render_display(display, &params);
}

unsigned int lv_opengles_texture_get_texture_id(lv_display_t * disp)
{
    LV_CHECK_ARG(disp != NULL, return 0);
    return lv_opengles_texture_get_texture_id_internal(disp);
}

lv_display_t * lv_opengles_texture_get_from_texture_id(unsigned int texture_id)
{
    lv_display_t * disp = NULL;
    while(NULL != (disp = lv_display_get_next(disp))) {
        unsigned int disp_texture_id = lv_opengles_texture_get_texture_id_internal(disp);
        if(disp_texture_id == texture_id) {
            return disp;
        }
    }
    return NULL;
}

/**********************
 *   STATIC FUNCTIONS
 **********************/

static lv_display_t * lv_opengles_texture_create_common(int32_t w, int32_t h, unsigned int texture_id)
{
    lv_display_t * disp = lv_display_create(w, h);
    if(!disp) {
        LV_LOG_ERROR("Failed to create display");
        return NULL;
    }
    lv_opengles_init();
    lv_opengles_display_set_draw_unit(disp);
    lv_opengles_texture_t * texture = lv_malloc_zeroed(sizeof(lv_opengles_texture_t));
    LV_ASSERT_MALLOC(texture);
    if(!texture) {
        LV_LOG_ERROR("Failed to create texture");
        lv_display_delete(disp);
        return NULL;
    }
    /*The application owns its texture*/
    texture->texture_id = texture_id;
    texture->is_texture_owner = false;
    lv_result_t res = lv_opengles_texture_create_draw_buffers(texture, disp);
    if(res != LV_RESULT_OK) {
        LV_LOG_ERROR("Failed to create draw buffers");
        lv_free(texture);
        lv_display_delete(disp);
        return NULL;
    }
    lv_display_set_resolution(disp, w, h);
#if DISPLAY_BUF_IS_TEXTURE
    lv_display_set_draw_buf_flush_cb(disp, draw_buf_flush_cb);
#else
    lv_display_set_flush_cb(disp, flush_cb);
#endif
    lv_display_set_driver_data(disp, texture);
    lv_display_add_event_cb(disp, release_disp_cb, LV_EVENT_DELETE, disp);
    return disp;
}

#if !DISPLAY_BUF_IS_TEXTURE
static unsigned int create_texture(int32_t w, int32_t h, lv_color_format_t cf)
{
    unsigned int texture;
    GL_CALL(glGenTextures(1, &texture));
    GL_CALL(glBindTexture(GL_TEXTURE_2D, texture));
    GL_CALL(glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST));
    GL_CALL(glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST));
    GL_CALL(glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE));
    GL_CALL(glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE));

    /* set the dimensions and format to complete the texture */
    if(lv_opengles_texture_upload_buf(texture, NULL, w, h, 0, cf) != LV_RESULT_OK) {
        GL_CALL(glDeleteTextures(1, &texture));
        return GL_NONE;
    }

#if 0
    GL_CALL(glGenerateMipmap(GL_TEXTURE_2D));
    GL_CALL(glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAX_LEVEL, 20));
    GL_CALL(glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST_MIPMAP_NEAREST));
#else
    GL_CALL(glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST));
#endif

    GL_CALL(glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST));
    GL_CALL(glBindTexture(GL_TEXTURE_2D, GL_NONE));
    return texture;
}
#endif /*!DISPLAY_BUF_IS_TEXTURE*/

#if DISPLAY_BUF_IS_TEXTURE
/**
 * The draw unit has drawn into the display's texture, which is shown by whoever uses the display: nothing to send
 */
static void draw_buf_flush_cb(lv_display_t * disp, const lv_area_t * area, lv_draw_buf_t * draw_buf)
{
    LV_UNUSED(area);
    LV_UNUSED(draw_buf);
    lv_display_flush_ready(disp);
}
#else
static void flush_cb(lv_display_t * disp, const lv_area_t * area, uint8_t * px_map)
{
    LV_UNUSED(area);
    LV_UNUSED(px_map);

    if(lv_display_flush_is_last(disp)) {
        lv_opengles_texture_t * texture = lv_display_get_driver_data(disp);
        lv_opengles_texture_upload_display_buf(texture->texture_id, disp, texture->fb1);
    }

    lv_display_flush_ready(disp);
}
#endif /*DISPLAY_BUF_IS_TEXTURE*/

static void release_disp_cb(lv_event_t * e)
{
    lv_display_t * disp = lv_event_get_user_data(e);
    lv_opengles_texture_t * texture = lv_display_get_driver_data(disp);
    lv_opengles_texture_deinit(texture);
    lv_free(texture);
}

static inline unsigned int lv_opengles_texture_get_texture_id_internal(lv_display_t * disp)
{
    LV_ASSERT(disp != NULL);
    /*With a GPU draw unit, rows are bottom-up in the texture of the display's buffer*/
#if LV_USE_DRAW_NANOVG
    return lv_draw_nanovg_buf_get_texture(lv_display_get_buf_active(disp));
#elif LV_USE_DRAW_OPENGLES
    return lv_draw_opengles_buf_get_texture(lv_display_get_buf_active(disp));
#else
    return (unsigned int)(lv_uintptr_t)disp->layer_head->user_data;
#endif
}

#endif /*LV_USE_OPENGLES*/
