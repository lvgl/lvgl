/**
 * @file lv_draw_nanovg.c
 *
 */

/*********************
 *      INCLUDES
 *********************/

#include "lv_draw_nanovg.h"

#if LV_USE_DRAW_NANOVG

#include "../../core/lv_refr_private.h"
#include "../lv_draw_buf_private.h"
#include "lv_draw_nanovg_private.h"
#include "lv_nanovg_utils.h"
#include "lv_nanovg_image_cache.h"
#include "lv_nanovg_fbo_cache.h"

#if LV_USE_OPENGLES && LV_USE_EGL
    #include "../../drivers/opengles/lv_opengles_private.h"
#else
    #define NANOVG_GL_STATIC_LINK
#endif

#if defined(NANOVG_GL2_IMPLEMENTATION)
    #ifdef NANOVG_GL_STATIC_LINK
        #include <GL/glew.h>
    #endif
    #define NVG_CTX_CREATE nvgCreateGL2
    #define NVG_CTX_DELETE nvgDeleteGL2
#elif defined(NANOVG_GL3_IMPLEMENTATION)
    #ifdef NANOVG_GL_STATIC_LINK
        #include <GL/glew.h>
    #endif
    #define NVG_CTX_CREATE nvgCreateGL3
    #define NVG_CTX_DELETE nvgDeleteGL3
#elif defined(NANOVG_GLES2_IMPLEMENTATION)
    #ifdef NANOVG_GL_STATIC_LINK
        #include <GLES2/gl2.h>
    #endif
    #define NVG_CTX_CREATE nvgCreateGLES2
    #define NVG_CTX_DELETE nvgDeleteGLES2
#elif defined(NANOVG_GLES3_IMPLEMENTATION)
    #ifdef NANOVG_GL_STATIC_LINK
        #include <GLES3/gl3.h>
    #endif
    #define NVG_CTX_CREATE nvgCreateGLES3
    #define NVG_CTX_DELETE nvgDeleteGLES3
#else
    #error "No NanoVG implementation defined"
#endif

#include "../../libs/nanovg/nanovg_gl.h"
#include "../../libs/nanovg/nanovg_gl_utils.h"

/* GL_BGRA may not be defined on all platforms */
#ifndef GL_BGRA
    #ifdef GL_BGRA_EXT
        #define GL_BGRA GL_BGRA_EXT
    #else
        #define GL_BGRA 0x80E1
    #endif
#endif

/*********************
 *      DEFINES
 *********************/


/**********************
 *      TYPEDEFS
 **********************/

/**********************
 *  STATIC PROTOTYPES
 **********************/

static int32_t wait_for_finish(lv_draw_unit_t * draw_unit);
static bool can_draw_blur(lv_draw_unit_t * draw_unit, lv_layer_t * layer, const lv_draw_blur_dsc_t * dsc);
static int32_t draw_delete(lv_draw_unit_t * draw_unit);
static void draw_event_cb(lv_event_t * e);
static void gpu_buf_clear_cb(lv_draw_buf_t * draw_buf, const lv_area_t * a, lv_layer_t * layer);
static void bind_layer_framebuffer(lv_layer_t * layer);
static void on_layer_changed(lv_layer_t * new_layer);
static void draw_fill(lv_draw_unit_t * draw_unit, lv_layer_t * layer, const lv_area_t * clip_area,
                      const lv_draw_fill_dsc_t * dsc, const lv_area_t * coords);
static void draw_border(lv_draw_unit_t * draw_unit, lv_layer_t * layer, const lv_area_t * clip_area,
                        const lv_draw_border_dsc_t * dsc, const lv_area_t * coords);
static void draw_box_shadow(lv_draw_unit_t * draw_unit, lv_layer_t * layer, const lv_area_t * clip_area,
                            const lv_draw_box_shadow_dsc_t * dsc, const lv_area_t * coords);
static void draw_letter(lv_draw_unit_t * draw_unit, lv_layer_t * layer, const lv_area_t * clip_area,
                        const lv_draw_letter_dsc_t * dsc, const lv_area_t * coords);
static void draw_label(lv_draw_unit_t * draw_unit, lv_layer_t * layer, const lv_area_t * clip_area,
                       const lv_draw_label_dsc_t * dsc, const lv_area_t * coords);
static void draw_image(lv_draw_unit_t * draw_unit, lv_layer_t * layer, const lv_area_t * clip_area,
                       const lv_draw_image_dsc_t * dsc, const lv_area_t * coords);
static void draw_layer(lv_draw_unit_t * draw_unit, lv_layer_t * layer, const lv_area_t * clip_area,
                       const lv_draw_image_dsc_t * dsc, const lv_area_t * coords);
static void draw_arc(lv_draw_unit_t * draw_unit, lv_layer_t * layer, const lv_area_t * clip_area,
                     const lv_draw_arc_dsc_t * dsc, const lv_area_t * coords);
static void draw_line(lv_draw_unit_t * draw_unit, lv_layer_t * layer, const lv_area_t * clip_area,
                      const lv_draw_line_dsc_t * dsc);
static void draw_triangle(lv_draw_unit_t * draw_unit, lv_layer_t * layer, const lv_area_t * clip_area,
                          const lv_draw_triangle_dsc_t * dsc);
static void draw_mask_rect(lv_draw_unit_t * draw_unit, lv_layer_t * layer, const lv_area_t * clip_area,
                           const lv_draw_mask_rect_dsc_t * dsc);
static void draw_blur(lv_draw_unit_t * draw_unit, lv_layer_t * layer, const lv_area_t * clip_area,
                      const lv_draw_blur_dsc_t * dsc, const lv_area_t * coords);
#if LV_USE_VECTOR_GRAPHIC
static void draw_vector(lv_draw_unit_t * draw_unit, lv_layer_t * layer, const lv_area_t * clip_area,
                        const lv_draw_vector_dsc_t * dsc);
#endif
#if LV_USE_3DTEXTURE
static void draw_3d(lv_draw_unit_t * draw_unit, lv_layer_t * layer, const lv_area_t * clip_area,
                    const lv_draw_3d_dsc_t * dsc, const lv_area_t * coords);
#endif

/**********************
 *  STATIC VARIABLES
 **********************/

static lv_draw_nanovg_unit_t * g_unit;
static lv_draw_buf_handlers_t gpu_draw_buf_handlers;

static const lv_draw_unit_draw_cbs_t draw_cbs = {
    .draw_fill_cb = draw_fill,
    .draw_border_cb = draw_border,
    .draw_box_shadow_cb = draw_box_shadow,
    .draw_letter_cb = draw_letter,
    .draw_label_cb = draw_label,
    .draw_image_cb = draw_image,
    .draw_layer_cb = draw_layer,
    .draw_arc_cb = draw_arc,
    .draw_line_cb = draw_line,
    .draw_triangle_cb = draw_triangle,
    .draw_mask_rect_cb = draw_mask_rect,
    .draw_blur_cb = draw_blur,
    .can_draw_blur_cb = can_draw_blur,
#if LV_USE_VECTOR_GRAPHIC
    .draw_vector_cb = draw_vector,
#endif
#if LV_USE_3DTEXTURE
    .draw_3d_cb = draw_3d,
#endif
};

/**********************
 *      MACROS
 **********************/

/**********************
 *   GLOBAL FUNCTIONS
 **********************/

void lv_draw_nanovg_init(void)
{
    static bool initialized = false;
    if(initialized) return;
    initialized = true;

    lv_draw_nanovg_unit_t * unit = lv_draw_create_unit(sizeof(lv_draw_nanovg_unit_t));
    unit->base_unit.wait_for_finish_cb = wait_for_finish;
    unit->base_unit.delete_cb = draw_delete;
    unit->base_unit.event_cb = draw_event_cb;
    unit->base_unit.draw_cbs = &draw_cbs;
    /*No software fallback: drop the descriptors NanoVG can't draw*/
    unit->base_unit.fallback = NULL;
    unit->base_unit.name = "NANOVG";

    unit->vg = NVG_CTX_CREATE(0);
    LV_ASSERT_MSG(unit->vg != NULL, "NanoVG init failed");

    lv_nanovg_utils_init(unit);
    lv_nanovg_image_cache_init(unit);
    lv_nanovg_fbo_cache_init(unit);
    lv_draw_nanovg_label_init(unit);
    lv_draw_nanovg_blur_init(unit);

    lv_draw_buf_init_with_default_handlers(&gpu_draw_buf_handlers);
    gpu_draw_buf_handlers.buf_clear_cb = gpu_buf_clear_cb;

    g_unit = unit;
}

const lv_draw_buf_handlers_t * lv_draw_nanovg_get_draw_buf_handlers(void)
{
    return &gpu_draw_buf_handlers;
}

int lv_nanovg_fb_get_image_handle(struct NVGLUframebuffer * fb)
{
    LV_ASSERT_NULL(fb);
    return fb->image;
}

/**********************
 *   STATIC FUNCTIONS
 **********************/

/**
 * Prepare NanoVG to draw on `layer`: bind its framebuffer, start a frame and set the transform and clip area
 */
static void draw_begin(lv_draw_nanovg_unit_t * u, lv_layer_t * layer, const lv_area_t * clip_area)
{
    if(u->current_layer != layer) {
        /* Flush any draws still queued for the previous layer before
         * rebinding to the new layer's FBO. Otherwise those queued draws
         * get rerouted to the new FBO when nvgEndFrame is eventually
         * called (and the previous layer ends up missing them). */
        lv_nanovg_end_frame(u);
        on_layer_changed(layer);
        u->current_layer = layer;
    }

    if(!u->is_started) {
        const int32_t buf_w = lv_area_get_width(&layer->buf_area);
        const int32_t buf_h = lv_area_get_height(&layer->buf_area);

        glViewport(0, 0, buf_w, buf_h);
        LV_PROFILER_DRAW_BEGIN_TAG("nvgBeginFrame");
        nvgBeginFrame(u->vg, buf_w, buf_h, 1.0f);
        LV_PROFILER_DRAW_END_TAG("nvgBeginFrame");
        u->is_started = true;
    }

    lv_matrix_t global_matrix;
    lv_matrix_identity(&global_matrix);
    if(layer->buf_area.x1 || layer->buf_area.y1) {
        lv_matrix_translate(&global_matrix, -layer->buf_area.x1, -layer->buf_area.y1);
    }

#if LV_DRAW_TRANSFORM_USE_MATRIX
    lv_matrix_t layer_matrix = layer->matrix;
    lv_matrix_multiply(&global_matrix, &layer_matrix);
#endif

    /* NanoVG will output premultiplied image, set the flag correspondingly. */
    if(layer->draw_buf) {
        lv_draw_buf_set_flag(layer->draw_buf, LV_IMAGE_FLAGS_PREMULTIPLIED);
    }

    nvgReset(u->vg);
    lv_nanovg_transform(u->vg, &global_matrix);

    lv_nanovg_set_clip_area(u->vg, clip_area);
}

static void draw_fill(lv_draw_unit_t * draw_unit, lv_layer_t * layer, const lv_area_t * clip_area,
                      const lv_draw_fill_dsc_t * dsc, const lv_area_t * coords)
{
    draw_begin((lv_draw_nanovg_unit_t *)draw_unit, layer, clip_area);
    lv_draw_nanovg_fill(draw_unit, layer, clip_area, dsc, coords);
}

static void draw_border(lv_draw_unit_t * draw_unit, lv_layer_t * layer, const lv_area_t * clip_area,
                        const lv_draw_border_dsc_t * dsc, const lv_area_t * coords)
{
    draw_begin((lv_draw_nanovg_unit_t *)draw_unit, layer, clip_area);
    lv_draw_nanovg_border(draw_unit, layer, clip_area, dsc, coords);
}

static void draw_box_shadow(lv_draw_unit_t * draw_unit, lv_layer_t * layer, const lv_area_t * clip_area,
                            const lv_draw_box_shadow_dsc_t * dsc, const lv_area_t * coords)
{
    draw_begin((lv_draw_nanovg_unit_t *)draw_unit, layer, clip_area);
    lv_draw_nanovg_box_shadow(draw_unit, layer, clip_area, dsc, coords);
}

static void draw_letter(lv_draw_unit_t * draw_unit, lv_layer_t * layer, const lv_area_t * clip_area,
                        const lv_draw_letter_dsc_t * dsc, const lv_area_t * coords)
{
    draw_begin((lv_draw_nanovg_unit_t *)draw_unit, layer, clip_area);
    lv_draw_nanovg_letter(draw_unit, layer, clip_area, dsc, coords);
}

static void draw_label(lv_draw_unit_t * draw_unit, lv_layer_t * layer, const lv_area_t * clip_area,
                       const lv_draw_label_dsc_t * dsc, const lv_area_t * coords)
{
    draw_begin((lv_draw_nanovg_unit_t *)draw_unit, layer, clip_area);
    lv_draw_nanovg_label(draw_unit, layer, clip_area, dsc, coords);
}

static void draw_image(lv_draw_unit_t * draw_unit, lv_layer_t * layer, const lv_area_t * clip_area,
                       const lv_draw_image_dsc_t * dsc, const lv_area_t * coords)
{
    draw_begin((lv_draw_nanovg_unit_t *)draw_unit, layer, clip_area);
    lv_draw_nanovg_image(draw_unit, layer, clip_area, dsc, coords, -1);
}

static void draw_layer(lv_draw_unit_t * draw_unit, lv_layer_t * layer, const lv_area_t * clip_area,
                       const lv_draw_image_dsc_t * dsc, const lv_area_t * coords)
{
    draw_begin((lv_draw_nanovg_unit_t *)draw_unit, layer, clip_area);
    lv_draw_nanovg_layer(draw_unit, layer, clip_area, dsc, coords);
}

static void draw_arc(lv_draw_unit_t * draw_unit, lv_layer_t * layer, const lv_area_t * clip_area,
                     const lv_draw_arc_dsc_t * dsc, const lv_area_t * coords)
{
    draw_begin((lv_draw_nanovg_unit_t *)draw_unit, layer, clip_area);
    lv_draw_nanovg_arc(draw_unit, layer, clip_area, dsc, coords);
}

static void draw_line(lv_draw_unit_t * draw_unit, lv_layer_t * layer, const lv_area_t * clip_area,
                      const lv_draw_line_dsc_t * dsc)
{
    draw_begin((lv_draw_nanovg_unit_t *)draw_unit, layer, clip_area);
    lv_draw_line_iterate(layer, clip_area, dsc, lv_draw_nanovg_line, draw_unit);
}

static void draw_triangle(lv_draw_unit_t * draw_unit, lv_layer_t * layer, const lv_area_t * clip_area,
                          const lv_draw_triangle_dsc_t * dsc)
{
    draw_begin((lv_draw_nanovg_unit_t *)draw_unit, layer, clip_area);
    lv_draw_nanovg_triangle(draw_unit, layer, clip_area, dsc);
}

static void draw_mask_rect(lv_draw_unit_t * draw_unit, lv_layer_t * layer, const lv_area_t * clip_area,
                           const lv_draw_mask_rect_dsc_t * dsc)
{
    draw_begin((lv_draw_nanovg_unit_t *)draw_unit, layer, clip_area);
    lv_draw_nanovg_mask_rect(draw_unit, layer, clip_area, dsc);
}

static void draw_blur(lv_draw_unit_t * draw_unit, lv_layer_t * layer, const lv_area_t * clip_area,
                      const lv_draw_blur_dsc_t * dsc, const lv_area_t * coords)
{
    draw_begin((lv_draw_nanovg_unit_t *)draw_unit, layer, clip_area);
    lv_draw_nanovg_blur(draw_unit, layer, clip_area, dsc, coords);
}

#if LV_USE_VECTOR_GRAPHIC
static void draw_vector(lv_draw_unit_t * draw_unit, lv_layer_t * layer, const lv_area_t * clip_area,
                        const lv_draw_vector_dsc_t * dsc)
{
    draw_begin((lv_draw_nanovg_unit_t *)draw_unit, layer, clip_area);
    lv_draw_nanovg_vector(draw_unit, layer, clip_area, dsc);
}
#endif

#if LV_USE_3DTEXTURE
static void draw_3d(lv_draw_unit_t * draw_unit, lv_layer_t * layer, const lv_area_t * clip_area,
                    const lv_draw_3d_dsc_t * dsc, const lv_area_t * coords)
{
    draw_begin((lv_draw_nanovg_unit_t *)draw_unit, layer, clip_area);
    lv_draw_nanovg_3d(draw_unit, layer, clip_area, dsc, coords);
}
#endif

static void bind_layer_framebuffer(lv_layer_t * layer)
{
    if(!layer->user_data) {
        /* Bind the default framebuffer for normal rendering */
        nvgluBindFramebuffer(NULL);
        return;
    }

    LV_PROFILER_BEGIN_TAG("nvgBindFramebuffer");
    nvgluBindFramebuffer(lv_nanovg_fbo_cache_entry_to_fb(layer->user_data));
    LV_PROFILER_END_TAG("nvgBindFramebuffer");
}

static void on_layer_changed(lv_layer_t * new_layer)
{
    LV_PROFILER_DRAW_BEGIN;

    bind_layer_framebuffer(new_layer);

    if(new_layer->user_data) lv_nanovg_fbo_cache_set_drawn(new_layer->user_data, true);

    LV_PROFILER_DRAW_END;
}

/**
 * Upload the current content of a layer's draw buffer into its framebuffer.
 */
static void layer_upload(lv_layer_t * layer, struct NVGLUframebuffer * fb)
{
    lv_draw_buf_t * draw_buf = layer->draw_buf;
    const lv_color_format_t cf = draw_buf->header.cf;

    switch(cf) {
        case LV_COLOR_FORMAT_ARGB8888:
        case LV_COLOR_FORMAT_ARGB8888_PREMULTIPLIED:
        case LV_COLOR_FORMAT_XRGB8888:
        case LV_COLOR_FORMAT_RGB888:
        case LV_COLOR_FORMAT_RGB565:
            break;
        default:
            LV_LOG_WARN("Unsupported color format: %d", cf);
            return;
    }

    const int32_t w = lv_area_get_width(&layer->buf_area);
    const int32_t h = lv_area_get_height(&layer->buf_area);

    uint8_t * rgba = lv_malloc(w * 4);
    if(rgba == NULL) {
        LV_LOG_WARN("Couldn't allocate the upload row buffer");
        return;
    }

    LV_PROFILER_DRAW_BEGIN_TAG("glTexSubImage2D");
    glBindTexture(GL_TEXTURE_2D, fb->texture);
    for(int32_t y = 0; y < h; y++) {
        /* GL puts the origin at the bottom left, LVGL at the top left */
        const void * row = lv_draw_buf_goto_xy(draw_buf, 0, h - 1 - y);
        uint8_t * dst = rgba;

        switch(cf) {
            case LV_COLOR_FORMAT_ARGB8888:
            case LV_COLOR_FORMAT_ARGB8888_PREMULTIPLIED:
            case LV_COLOR_FORMAT_XRGB8888: {
                    const lv_color32_t * src = row;
                    const bool opaque = cf == LV_COLOR_FORMAT_XRGB8888;
                    for(int32_t x = 0; x < w; x++) {
                        *dst++ = src[x].red;
                        *dst++ = src[x].green;
                        *dst++ = src[x].blue;
                        *dst++ = opaque ? 0xFF : src[x].alpha;
                    }
                    break;
                }
            case LV_COLOR_FORMAT_RGB888: {
                    const lv_color_t * src = row;
                    for(int32_t x = 0; x < w; x++) {
                        *dst++ = src[x].red;
                        *dst++ = src[x].green;
                        *dst++ = src[x].blue;
                        *dst++ = 0xFF;
                    }
                    break;
                }
            case LV_COLOR_FORMAT_RGB565: {
                    const lv_color16_t * src = row;
                    for(int32_t x = 0; x < w; x++) {
                        *dst++ = (uint8_t)((src[x].red << 3) | (src[x].red >> 2));
                        *dst++ = (uint8_t)((src[x].green << 2) | (src[x].green >> 4));
                        *dst++ = (uint8_t)((src[x].blue << 3) | (src[x].blue >> 2));
                        *dst++ = 0xFF;
                    }
                    break;
                }
            default:
                break;
        }

        glTexSubImage2D(GL_TEXTURE_2D, 0, 0, y, w, 1, GL_RGBA, GL_UNSIGNED_BYTE, rgba);
    }
    glBindTexture(GL_TEXTURE_2D, 0);
    LV_PROFILER_DRAW_END_TAG("glTexSubImage2D");

    lv_free(rgba);
}

static void on_layer_created(lv_draw_nanovg_unit_t * u, lv_layer_t * layer)
{
    struct NVGLUframebuffer * fb = lv_nanovg_fbo_cache_entry_to_fb(layer->user_data);
    if(!fb) return;

    LV_PROFILER_DRAW_BEGIN;

    /* Raw OpenGL so that so that we don't disturb any on-going nanovg tasks. */
    nvgluBindFramebuffer(fb);

    /* Clear the framebuffer as it might still have data from the previous usage */
    GLfloat prev_clear_color[4] = {0};
    glGetFloatv(GL_COLOR_CLEAR_VALUE, prev_clear_color);

    LV_PROFILER_DRAW_BEGIN_TAG("glClear");
    glClearColor(0, 0, 0, 0);
    glClear(GL_COLOR_BUFFER_BIT | GL_STENCIL_BUFFER_BIT);
    LV_PROFILER_DRAW_END_TAG("glClear");

    glClearColor(prev_clear_color[0], prev_clear_color[1], prev_clear_color[2], prev_clear_color[3]);
    nvgluBindFramebuffer(NULL);

    if(layer->draw_buf) layer_upload(layer, fb);

    /* Restore the framebuffer the unit was rendering into */
    if(u->current_layer) {
        bind_layer_framebuffer(u->current_layer);
    }
    else {
        nvgluBindFramebuffer(NULL);
    }

    LV_PROFILER_DRAW_END;
}

static void gpu_buf_clear_cb(lv_draw_buf_t * draw_buf, const lv_area_t * a, lv_layer_t * layer)
{
    LV_UNUSED(draw_buf);

    if(g_unit == NULL || layer == NULL) return;

    LV_PROFILER_DRAW_BEGIN;

    lv_nanovg_end_frame(g_unit);

    bind_layer_framebuffer(layer);
    g_unit->current_layer = NULL;

    const int32_t buf_w = lv_area_get_width(&layer->buf_area);
    const int32_t buf_h = lv_area_get_height(&layer->buf_area);

    lv_area_t buf_bounds;
    lv_area_set(&buf_bounds, 0, 0, buf_w - 1, buf_h - 1);

    /* `a` is relative to the draw buffer, which matches the framebuffer origin. */
    lv_area_t clear_area;
    if(a == NULL) {
        clear_area = buf_bounds;
    }
    else if(!lv_area_intersect(&clear_area, a, &buf_bounds)) {
        LV_PROFILER_DRAW_END;
        return;
    }

    const int32_t w = lv_area_get_width(&clear_area);
    const int32_t h = lv_area_get_height(&clear_area);
    if(w <= 0 || h <= 0) {
        LV_PROFILER_DRAW_END;
        return;
    }

    GLboolean prev_scissor_test = glIsEnabled(GL_SCISSOR_TEST);
    GLint prev_scissor_box[4] = {0};
    GLfloat prev_clear_color[4] = {0};
    glGetIntegerv(GL_SCISSOR_BOX, prev_scissor_box);
    glGetFloatv(GL_COLOR_CLEAR_VALUE, prev_clear_color);

    LV_PROFILER_DRAW_BEGIN_TAG("glClear");
    glEnable(GL_SCISSOR_TEST);
    /* GL puts the origin at the bottom left */
    glScissor(clear_area.x1, buf_h - clear_area.y1 - h, w, h);
    glClearColor(0, 0, 0, 0);
    glClear(GL_COLOR_BUFFER_BIT | GL_STENCIL_BUFFER_BIT);
    LV_PROFILER_DRAW_END_TAG("glClear");

    if(!prev_scissor_test) glDisable(GL_SCISSOR_TEST);
    glScissor(prev_scissor_box[0], prev_scissor_box[1], prev_scissor_box[2], prev_scissor_box[3]);
    glClearColor(prev_clear_color[0], prev_clear_color[1], prev_clear_color[2], prev_clear_color[3]);

    LV_PROFILER_DRAW_END;
}

static void on_layer_readback(lv_draw_nanovg_unit_t * u, lv_layer_t * layer)
{
    LV_PROFILER_DRAW_BEGIN;
    LV_UNUSED(u);
    LV_ASSERT_NULL(layer);

    lv_nanovg_fbo_t * entry = layer->user_data;

    if(!entry) {
        LV_LOG_WARN("No entry available for layer: %p", (void *)layer);
        LV_PROFILER_DRAW_END;
        return;
    }

    /*Keep the buffer's content if NanoVG didn't draw into the layer: its FBO holds nothing for it*/
    if(!lv_nanovg_fbo_cache_is_drawn(entry)) {
        LV_PROFILER_DRAW_END;
        return;
    }

    if(!layer->draw_buf) {
        LV_LOG_WARN("No draw buffer available for layer: %p", (void *)layer);
        LV_PROFILER_DRAW_END;
        return;
    }

    struct NVGLUframebuffer * fb = lv_nanovg_fbo_cache_entry_to_fb(entry);
    if(!fb) {
        LV_LOG_ERROR("No framebuffer available for layer: %p", (void *)layer);
        LV_PROFILER_DRAW_END;
        return;
    }

    /* Bind the FBO for reading */
    nvgluBindFramebuffer(fb);

    int32_t w = lv_area_get_width(&layer->buf_area);
    int32_t h = lv_area_get_height(&layer->buf_area);
    lv_draw_buf_t * draw_buf = layer->draw_buf;

    /* Read pixels from FBO */
    GLenum format;
    GLenum type;

    /* OpenGL reads bottom-to-top, but LVGL expects top-to-bottom */
    switch(draw_buf->header.cf) {
        case LV_COLOR_FORMAT_ARGB8888:
        case LV_COLOR_FORMAT_XRGB8888:
        case LV_COLOR_FORMAT_ARGB8888_PREMULTIPLIED:
            format = GL_BGRA;
            type = GL_UNSIGNED_BYTE;
            break;

        case LV_COLOR_FORMAT_RGB888:
            format = GL_RGB;
            type = GL_UNSIGNED_BYTE;
            break;

        case LV_COLOR_FORMAT_RGB565:
            format = GL_RGB;
            type = GL_UNSIGNED_SHORT_5_6_5;
            break;

        default:
            LV_LOG_WARN("Unsupported color format: %d", draw_buf->header.cf);
            LV_PROFILER_DRAW_END;
            return;
    }

    for(int32_t y = 0; y < h; y++) {
        /* Reverse Y coordinate */
        void * row = lv_draw_buf_goto_xy(draw_buf, 0, h - 1 - y);
        LV_PROFILER_DRAW_BEGIN_TAG("glReadPixels");
        glReadPixels(0, y, w, 1, format, type, row);
        LV_PROFILER_DRAW_END_TAG("glReadPixels");

        if(draw_buf->header.cf == LV_COLOR_FORMAT_RGB888) {
            /* Swizzle RGB -> BGR */
            lv_color_t * px = row;
            for(int32_t x = 0; x < w; x++) {
                uint8_t r = px->blue;
                px->blue = px->red;
                px->red = r;
                px++;
            }
        }
    }

    /* Bind back to default framebuffer */
    nvgluBindFramebuffer(NULL);

    /* Mark draw_buf as modified */
    lv_draw_buf_flush_cache(draw_buf, NULL);

    LV_PROFILER_DRAW_END;
}

static int32_t wait_for_finish(lv_draw_unit_t * draw_unit)
{
    /*Render everything NanoVG has queued in the current frame*/
    lv_nanovg_end_frame((lv_draw_nanovg_unit_t *)draw_unit);
    return 0;
}

static bool can_draw_blur(lv_draw_unit_t * draw_unit, lv_layer_t * layer, const lv_draw_blur_dsc_t * dsc)
{
    LV_UNUSED(layer);
    LV_UNUSED(dsc);
    lv_draw_nanovg_unit_t * u = (lv_draw_nanovg_unit_t *)draw_unit;
    /* Only accept blur if FBO support is available (blur_state was created) */
    return u->blur_state != NULL;
}

static int32_t draw_delete(lv_draw_unit_t * draw_unit)
{
    lv_draw_nanovg_unit_t * unit = (lv_draw_nanovg_unit_t *)draw_unit;
    lv_draw_nanovg_blur_deinit(unit);
    lv_draw_nanovg_label_deinit(unit);
    lv_nanovg_fbo_cache_deinit(unit);
    lv_nanovg_image_cache_deinit(unit);
    lv_nanovg_utils_deinit(unit);
    NVG_CTX_DELETE(unit->vg);
    unit->vg = NULL;
    return 0;
}

static void draw_event_cb(lv_event_t * e)
{
    lv_draw_nanovg_unit_t * u = lv_event_get_current_target(e);
    lv_layer_t * layer = lv_event_get_param(e);

    switch(lv_event_get_code(e)) {
        case LV_EVENT_CANCEL:
            LV_PROFILER_DRAW_BEGIN_TAG("nvgCancelFrame");
            nvgCancelFrame(u->vg);
            LV_PROFILER_DRAW_END_TAG("nvgCancelFrame");
            lv_nanovg_clean_up(u);
            break;
        case LV_EVENT_CHILD_CREATED: {
                /* The internal rendering uses RGBA format, which is switched to LVGL BGRA format during readback. */
                lv_nanovg_fbo_t * entry = lv_nanovg_fbo_cache_get(u, lv_area_get_width(&layer->buf_area),
                                                                  lv_area_get_height(&layer->buf_area), 0, NVG_TEXTURE_RGBA);
                layer->user_data = entry;
                if(entry) {
                    lv_nanovg_fbo_cache_set_drawn(entry, false);
                    on_layer_created(u, layer);
                }
            }
            break;
        case LV_EVENT_CHILD_DELETED: {
                lv_nanovg_fbo_t * entry = layer->user_data;
                if(entry) {
                    lv_nanovg_fbo_cache_release(u, entry);
                    layer->user_data = NULL;
                }

                /**
                 * Clear current_layer if it's being deleted, so next dispatch
                 * will properly call on_layer_changed even if layer address is reused
                 */
                if(u->current_layer == layer) {
                    u->current_layer = NULL;
                }
            }
            break;
        case LV_EVENT_SCREEN_LOAD_START:
            on_layer_readback(u, layer);
            break;
        case LV_EVENT_INVALIDATE_AREA:
            lv_nanovg_image_cache_drop(u, lv_event_get_param(e));
            break;
        default:
            break;
    }
}

#endif /* LV_USE_DRAW_NANOVG */
