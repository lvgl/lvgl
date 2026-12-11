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

/**********************
 *      TYPEDEFS
 **********************/

/**********************
 *  STATIC PROTOTYPES
 **********************/

static lv_display_t * lv_opengles_texture_create_common(int32_t w, int32_t h);
static lv_result_t lv_opengles_texture_create_draw_buffers(lv_opengles_texture_t * texture, lv_display_t * display);
static void lv_opengles_texture_attach_to_display(lv_opengles_texture_t * texture, lv_display_t * disp);
static unsigned int create_texture(int32_t w, int32_t h, lv_color_format_t cf);
static void flush_cb(lv_display_t * disp, const lv_area_t * area, uint8_t * px_map);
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
    lv_display_t * display = lv_opengles_texture_create_common(w, h);
    if(!display) {
        LV_LOG_ERROR("Failed to create display");
        return NULL;
    }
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
    return display;
}

lv_display_t * lv_opengles_texture_create_from_texture_id(int32_t w, int32_t h, unsigned int texture_id)
{
    lv_display_t * display = lv_opengles_texture_create_common(w, h);
    if(!display) {
        LV_LOG_ERROR("Failed to create display");
        return NULL;
    }
    lv_opengles_texture_t * texture = lv_display_get_driver_data(display);
    texture->texture_id = texture_id;
    texture->is_texture_owner = false;
    /* Attach the texture to the display after the texture id has been set*/
    lv_opengles_texture_attach_to_display(texture, display);
    return display;
}

lv_result_t lv_opengles_texture_reshape(lv_opengles_texture_t * texture, lv_display_t * display, int32_t width,
                                        int32_t height)
{
    LV_ASSERT(display != NULL);
    LV_ASSERT(texture != NULL);
    unsigned int new_texture = create_texture(width, height, lv_display_get_color_format(display));
    if(new_texture == GL_NONE) {
        LV_LOG_ERROR("Failed to reshape texture. Couldn't acquire new texture from GPU");
        return LV_RESULT_INVALID;
    }

#if LV_USE_DRAW_NANOVG
    static size_t LV_ATTRIBUTE_MEM_ALIGN dummy_buf;
    lv_display_set_buffers(display, &dummy_buf, NULL,
                           lv_draw_buf_width_to_stride(width, lv_display_get_color_format(display)) * height,
                           lv_display_get_render_mode(display));
    lv_display_set_draw_buf_handlers(display, lv_draw_nanovg_get_draw_buf_handlers());
#elif LV_USE_DRAW_OPENGLES
    static size_t LV_ATTRIBUTE_MEM_ALIGN dummy_buf;
    lv_display_set_buffers(display, &dummy_buf, NULL, width * height * 4, LV_DISPLAY_RENDER_MODE_DIRECT);
    lv_display_set_draw_buf_handlers(display, lv_draw_opengles_get_draw_buf_handlers());
#else
    uint32_t stride = lv_draw_buf_width_to_stride(width, lv_display_get_color_format(display));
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
#endif /*LV_USE_DRAW_NANOVG*/

    if(texture->is_texture_owner && texture->texture_id != 0) {
        GL_CALL(glDeleteTextures(1, &texture->texture_id));
    }
    texture->texture_id = new_texture;
    lv_opengles_texture_attach_to_display(texture, display);
    return LV_RESULT_OK;
}

static void lv_opengles_texture_attach_to_display(lv_opengles_texture_t * texture, lv_display_t * display)
{
    LV_ASSERT(display != NULL);
    LV_UNUSED(texture);
    if(!LV_USE_DRAW_NANOVG) {
        display->layer_head->user_data = (void *)(lv_uintptr_t)texture->texture_id;
    }
}

static lv_result_t lv_opengles_texture_create_draw_buffers(lv_opengles_texture_t * texture, lv_display_t * display)
{
    int32_t w = lv_display_get_horizontal_resolution(display);
    int32_t h = lv_display_get_vertical_resolution(display);

#if LV_USE_DRAW_NANOVG
    LV_UNUSED(texture);
    static size_t LV_ATTRIBUTE_MEM_ALIGN dummy_buf;
    lv_display_set_buffers(display, &dummy_buf, NULL,
                           lv_draw_buf_width_to_stride(w, lv_display_get_color_format(display)) * h,
                           LV_DISPLAY_RENDER_MODE_DIRECT);
    lv_display_set_draw_buf_handlers(display, lv_draw_nanovg_get_draw_buf_handlers());
#elif LV_USE_DRAW_OPENGLES
    LV_UNUSED(texture);
    static size_t LV_ATTRIBUTE_MEM_ALIGN dummy_buf;
    lv_display_set_buffers(display, &dummy_buf, NULL, w * h * 4, LV_DISPLAY_RENDER_MODE_DIRECT);
    lv_display_set_draw_buf_handlers(display, lv_draw_opengles_get_draw_buf_handlers());
#else
    uint32_t stride = lv_draw_buf_width_to_stride(w, lv_display_get_color_format(display));
    uint32_t buf_size = stride * h;
    texture->fb1 = lv_malloc(buf_size);
    LV_ASSERT_MALLOC(texture->fb1);
    if(!texture->fb1) {
        return LV_RESULT_INVALID;
    }
    lv_display_set_buffers(display, texture->fb1, NULL, buf_size, LV_DISPLAY_RENDER_MODE_DIRECT);
#endif /*LV_USE_DRAW_NANOVG*/
    return LV_RESULT_OK;
}

void lv_opengles_texture_deinit(lv_opengles_texture_t * texture)
{
#if !LV_USE_DRAW_OPENGLES && !LV_USE_DRAW_NANOVG
    lv_free(texture->fb1);
#endif /*!LV_USE_DRAW_OPENGLES && !LV_USE_DRAW_NANOVG*/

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

#if LV_USE_DRAW_OPENGLES
    /*The draw unit has rendered into the texture of the display already*/
    LV_UNUSED(texture);
    lv_opengles_render_display_texture_internal(display, false, true);
#elif LV_USE_DRAW_NANOVG
    /*NanoVG has rendered into the FBO of the display's buffer: draw its texture into the window*/
    LV_UNUSED(texture);
    lv_opengles_render_params_t params;
    lv_opengles_render_params_init(&params);
    params.texture = lv_draw_nanovg_buf_get_texture(lv_display_get_buf_active(display));
    if(params.texture == 0) {
        return;
    }
    GL_CALL(glBindFramebuffer(GL_FRAMEBUFFER, 0));
    lv_opengles_reinit_state();
    /*The FBO holds premultiplied RGBA with GL's bottom-up rows*/
    params.v_flip = true;
    params.rb_swap = false;
    params.cf = LV_COLOR_FORMAT_ARGB8888_PREMULTIPLIED;
    lv_opengles_render_display(display, &params);
#else
    /*Upload the software rendered buffer of the display, then render it*/
    if(lv_opengles_texture_upload_display_buf(texture->texture_id, display, texture->fb1) != LV_RESULT_OK) {
        return;
    }

    const lv_color_format_t cf = lv_display_get_color_format(display);
    lv_opengles_render_params_t params;
    lv_opengles_render_params_init(&params);
    params.h_flip = false;
    params.v_flip = false;
    params.rb_swap = lv_opengles_color_format_is_rb_swap(cf);
    params.cf = cf;
    lv_opengles_render_display(display, &params);
#endif /*LV_USE_DRAW_OPENGLES*/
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

static lv_display_t * lv_opengles_texture_create_common(int32_t w, int32_t h)
{
    lv_display_t * disp = lv_display_create(w, h);
    if(!disp) {
        LV_LOG_ERROR("Failed to create display");
        return NULL;
    }
    lv_opengles_texture_t * texture = lv_malloc_zeroed(sizeof(lv_opengles_texture_t));
    LV_ASSERT_MALLOC(texture);
    if(!texture) {
        LV_LOG_ERROR("Failed to create texture");
        lv_display_delete(disp);
        return NULL;
    }
    lv_result_t res = lv_opengles_texture_create_draw_buffers(texture, disp);
    if(res != LV_RESULT_OK) {
        LV_LOG_ERROR("Failed to create draw buffers");
        lv_free(texture);
        lv_display_delete(disp);
        return NULL;
    }
    lv_display_set_resolution(disp, w, h);
    lv_display_set_flush_cb(disp, flush_cb);
    lv_display_set_driver_data(disp, texture);
    lv_display_add_event_cb(disp, release_disp_cb, LV_EVENT_DELETE, disp);

    lv_opengles_init();
    return disp;
}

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

/**********************
 *   STATIC FUNCTIONS
 **********************/

static void flush_cb(lv_display_t * disp, const lv_area_t * area, uint8_t * px_map)
{
    LV_UNUSED(area);
    LV_UNUSED(px_map);

#if !LV_USE_DRAW_OPENGLES && !LV_USE_DRAW_NANOVG
    if(lv_display_flush_is_last(disp)) {

        lv_opengles_texture_t * texture = lv_display_get_driver_data(disp);
        lv_opengles_texture_upload_display_buf(texture->texture_id, disp, texture->fb1);
    }
#endif /* !LV_USE_DRAW_OPENGLES && !LV_USE_DRAW_NANOVG */

    lv_display_flush_ready(disp);
}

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
    return (unsigned int)(lv_uintptr_t)disp->layer_head->user_data;
}

#endif /*LV_USE_OPENGLES*/
