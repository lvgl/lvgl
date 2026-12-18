/**
 * @file lv_opengles_driver.c
 *
 */

/*********************
 *      INCLUDES
 *********************/

#include "lv_opengles_private.h"

#if LV_USE_OPENGLES

#include "lv_opengles_debug.h"

#include "../../display/lv_display_private.h"
#include "../../draw/nanovg/lv_draw_nanovg.h"
#include "../../draw/opengles/lv_draw_opengles.h"
#include "../../misc/lv_area_private.h"
#include "opengl_shader/lv_opengl_shader_internal.h"
#include "assets/lv_opengles_shader.h"

/*********************
 *      DEFINES
 *********************/

#define LV_OPENGLES_VERTEX_BUFFER_LEN 16

/**********************
 *      TYPEDEFS
 **********************/

/**********************
 *  STATIC PROTOTYPES
 **********************/

static void lv_opengles_enable_blending(bool blend_opt);
static void lv_opengles_disable_blending(void);
static void lv_opengles_vertex_buffer_init(const void * data, unsigned int size);
static void lv_opengles_vertex_buffer_deinit(void);
static void lv_opengles_vertex_buffer_bind(void);
static void lv_opengles_vertex_buffer_unbind(void);
static void lv_opengles_vertex_array_init(void);
static void lv_opengles_vertex_array_deinit(void);
static void lv_opengles_vertex_array_bind(void);
static void lv_opengles_vertex_array_unbind(void);
static void lv_opengles_vertex_array_add_buffer(void);
static void lv_opengles_index_buffer_init(const unsigned int * data, unsigned int count);
static void lv_opengles_index_buffer_deinit(void);
static unsigned int lv_opengles_index_buffer_get_count(void);
static void lv_opengles_index_buffer_bind(void);
static void lv_opengles_index_buffer_unbind(void);
static unsigned int lv_opengles_shader_manager_init(void);
static lv_result_t lv_opengles_shader_init(void);
static void lv_opengles_shader_deinit(void);
static void lv_opengles_shader_bind(void);
static void lv_opengles_shader_unbind(void);
static int lv_opengles_shader_get_uniform_location(const char * name);
static void lv_opengles_shader_set_uniform1i(const char * name, int value);
static void lv_opengles_shader_set_uniformmatrix3fv(const char * name, int count, const float * values);
static void lv_opengles_shader_set_uniform1f(const char * name, float value);
static void lv_opengles_shader_set_uniform3f(const char * name, float value_0, float value_1, float value_2);
static void lv_opengles_render_draw(void);
static float lv_opengles_map_float(float x, float min_in, float max_in, float min_out, float max_out);
static void populate_vertex_buffer(float vertex_buffer[LV_OPENGLES_VERTEX_BUFFER_LEN],
                                   lv_rotation_t rotation, float clip_x1, float clip_y1, float clip_x2, float clip_y2);

/***********************
 *   GLOBAL PROTOTYPES
 ***********************/

/**********************
 *  STATIC VARIABLES
 **********************/
static bool is_init;

static lv_opengl_shader_manager_t shader_manager;

static unsigned int vertex_buffer_id = 0;

static unsigned int vertex_array_id = 0;

static unsigned int index_buffer_id = 0;
static unsigned int index_buffer_count = 0;

static unsigned int shader_id;

static const char * shader_names[] = { "u_Texture", "u_ColorDepth", "u_VertexTransform", "u_Opa", "u_IsFill", "u_FillColor", "u_SwapRB", "u_PremultipliedSrc", "u_Hue", "u_Saturation", "u_Value" };
static int shader_location[] = { 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 };

/**********************
 *      MACROS
 **********************/

/**********************
 *   GLOBAL FUNCTIONS
 **********************/

lv_result_t lv_opengles_init(void)
{
    if(is_init) {
        return LV_RESULT_OK;
    }

    lv_opengles_enable_blending(false);

    unsigned int indices[] = {
        0, 1, 2,
        2, 3, 0
    };

    lv_opengles_vertex_buffer_init(NULL, sizeof(float) * LV_OPENGLES_VERTEX_BUFFER_LEN);

    lv_opengles_vertex_array_init();
    lv_opengles_vertex_array_add_buffer();

    lv_opengles_index_buffer_init(indices, 6);

    lv_result_t res = lv_opengles_shader_init();
    if(res != LV_RESULT_OK) {
        lv_opengles_index_buffer_deinit();
        lv_opengles_vertex_array_deinit();
        lv_opengles_vertex_buffer_deinit();
        LV_LOG_ERROR("failed to initialize shaders");
        return LV_RESULT_INVALID;
    }

    lv_opengles_shader_bind();

    /* unbind everything */
    lv_opengles_vertex_array_unbind();
    lv_opengles_vertex_buffer_unbind();
    lv_opengles_index_buffer_unbind();
    lv_opengles_shader_unbind();

#if LV_USE_DRAW_NANOVG
    lv_draw_nanovg_init();
#endif /*LV_USE_DRAW_NANOVG*/

    is_init = true;
    return LV_RESULT_OK;
}

void lv_opengles_display_set_draw_unit(lv_display_t * disp)
{
    LV_ASSERT(disp != NULL);
    lv_draw_unit_t * unit = lv_draw_nanovg_get_draw_unit();
    if(unit == NULL) {
        unit = lv_draw_opengles_get_draw_unit();
    }

    if(unit != NULL) {
        lv_display_set_draw_unit(disp, unit);
    }
}

void lv_opengles_deinit(void)
{
    if(!is_init) return;

    lv_opengles_shader_deinit();
    lv_opengles_index_buffer_deinit();
    lv_opengles_vertex_buffer_deinit();
    lv_opengles_vertex_array_deinit();

    is_init = false;
}

void lv_opengles_render_params_init(lv_opengles_render_params_t * params)
{
    LV_ASSERT(params != NULL);
    lv_memzero(params, sizeof(lv_opengles_render_params_t));
    params->cf = LV_COLOR_FORMAT_ARGB8888;
}

lv_result_t lv_opengles_gl_format_from_color_format(lv_color_format_t cf, lv_opengles_gl_format_t * gl_format)
{
    LV_ASSERT(gl_format != NULL);

    switch(cf) {
        case LV_COLOR_FORMAT_L8:
            gl_format->internal_format = GL_R8;
            gl_format->format = GL_RED;
            gl_format->type = GL_UNSIGNED_BYTE;
            gl_format->rb_swap = false;
            gl_format->premultiplied = false;
            return LV_RESULT_OK;
        case LV_COLOR_FORMAT_RGB565:
            gl_format->internal_format = GL_RGB565;
            gl_format->format = GL_RGB;
            gl_format->type = GL_UNSIGNED_SHORT_5_6_5;
            gl_format->rb_swap = false;
            gl_format->premultiplied = false;
            return LV_RESULT_OK;
        case LV_COLOR_FORMAT_RGB565_SWAPPED:
            gl_format->internal_format = GL_RGB565;
            gl_format->format = GL_RGB;
            gl_format->type = GL_UNSIGNED_SHORT_5_6_5;
            gl_format->rb_swap = true;
            gl_format->premultiplied = false;
            return LV_RESULT_OK;
        case LV_COLOR_FORMAT_RGB888:
            gl_format->internal_format = GL_RGB;
            gl_format->format = GL_RGB;
            gl_format->type = GL_UNSIGNED_BYTE;
            /* RGB is actually stored as BGR in memory */
            gl_format->rb_swap = true;
            gl_format->premultiplied = false;
            return LV_RESULT_OK;
        case LV_COLOR_FORMAT_XRGB8888:
        case LV_COLOR_FORMAT_ARGB8888:
        case LV_COLOR_FORMAT_ARGB8888_PREMULTIPLIED:
            gl_format->internal_format = GL_RGBA;
            gl_format->format = GL_RGBA;
            gl_format->type = GL_UNSIGNED_BYTE;
            /* RGB is actually stored as BGR in memory */
            gl_format->rb_swap = true;
            gl_format->premultiplied = cf == LV_COLOR_FORMAT_ARGB8888_PREMULTIPLIED;
            return LV_RESULT_OK;
        default:
            LV_LOG_WARN("Color format 0x%02x has no OpenGL equivalent", cf);
            return LV_RESULT_INVALID;
    }
}

bool lv_opengles_color_format_is_rb_swap(lv_color_format_t cf)
{
    lv_opengles_gl_format_t gl_format = {0};
    if(lv_opengles_gl_format_from_color_format(cf, &gl_format) != LV_RESULT_OK) {
        return false;
    }
    return gl_format.rb_swap;
}

bool lv_opengles_color_format_is_premultiplied(lv_color_format_t cf)
{
    lv_opengles_gl_format_t gl_format = {0};
    if(lv_opengles_gl_format_from_color_format(cf, &gl_format) != LV_RESULT_OK) {
        return false;
    }
    return gl_format.premultiplied;
}

lv_result_t lv_opengles_texture_upload_buf(unsigned int texture_id, const void * buf, int32_t w, int32_t h,
                                           uint32_t stride, lv_color_format_t cf)
{
    lv_opengles_gl_format_t gl_format;
    if(lv_opengles_gl_format_from_color_format(cf, &gl_format) != LV_RESULT_OK) {
        return LV_RESULT_INVALID;
    }

    LV_PROFILER_DRAW_BEGIN;
    GL_CALL(glBindTexture(GL_TEXTURE_2D, texture_id));
    GL_CALL(glPixelStorei(GL_UNPACK_ALIGNMENT, 1));
    GL_CALL(glPixelStorei(GL_UNPACK_ROW_LENGTH, (GLint)(stride / lv_color_format_get_size(cf))));
    GL_CALL(glTexImage2D(GL_TEXTURE_2D, 0, gl_format.internal_format, w, h, 0, gl_format.format, gl_format.type, buf));

    GL_CALL(glPixelStorei(GL_UNPACK_ROW_LENGTH, 0));
    LV_PROFILER_DRAW_END;
    return LV_RESULT_OK;
}

lv_result_t lv_opengles_texture_upload_display_buf(unsigned int texture_id, lv_display_t * display, const void * buf)
{
    LV_ASSERT(display != NULL);
    const lv_color_format_t cf = lv_display_get_color_format(display);
    const int32_t w = lv_display_get_horizontal_resolution(display);
    const int32_t h = lv_display_get_vertical_resolution(display);
    const lv_draw_buf_interface_t * ifc = lv_display_get_draw_buf_interface(display);
    return lv_opengles_texture_upload_buf(texture_id, buf, w, h, lv_draw_buf_get_stride(ifc, w, cf), cf);
}

void lv_opengles_render_texture(unsigned int texture, const lv_area_t * texture_area, lv_opa_t opa, int32_t disp_w,
                                int32_t disp_h, const lv_area_t * texture_clip_area, bool h_flip, bool v_flip)
{
    LV_CHECK_ARG(texture_area != NULL, return);
    LV_CHECK_ARG(texture_clip_area != NULL, return);

    LV_PROFILER_DRAW_BEGIN;
    lv_opengles_render_params_t params;
    lv_opengles_render_params_init(&params);
    params.texture = texture;
    params.texture_area = texture_area;
    params.opa = opa;
    params.disp_w = disp_w;
    params.disp_h = disp_h;
    params.texture_clip_area = texture_clip_area;
    params.h_flip = h_flip;
    params.v_flip = v_flip;
    params.rb_swap = true;
    lv_opengles_render(&params);
    LV_PROFILER_DRAW_END;
}

void lv_opengles_render_texture_internal(unsigned int texture, const lv_area_t * texture_area, lv_opa_t opa,
                                         int32_t disp_w,
                                         int32_t disp_h, const lv_area_t * texture_clip_area, bool h_flip, bool v_flip)
{
    LV_ASSERT(texture_area != NULL);
    LV_ASSERT(texture_clip_area != NULL);

    LV_PROFILER_DRAW_BEGIN;
    lv_opengles_render_params_t params;
    lv_opengles_render_params_init(&params);
    params.texture = texture;
    params.texture_area = texture_area;
    params.opa = opa;
    params.disp_w = disp_w;
    params.disp_h = disp_h;
    params.texture_clip_area = texture_clip_area;
    params.h_flip = h_flip;
    params.v_flip = v_flip;
    lv_opengles_render(&params);
    LV_PROFILER_DRAW_END;
}

void lv_opengles_render_texture_cf(unsigned int texture, const lv_area_t * texture_area, lv_opa_t opa,
                                   int32_t disp_w, int32_t disp_h, const lv_area_t * texture_clip_area,
                                   bool h_flip, bool v_flip, lv_color_format_t cf)
{
    LV_ASSERT(texture_area != NULL);
    LV_ASSERT(texture_clip_area != NULL);
    LV_PROFILER_DRAW_BEGIN;
    lv_opengles_render_params_t params;
    lv_opengles_render_params_init(&params);
    params.texture = texture;
    params.texture_area = texture_area;
    params.opa = opa;
    params.disp_w = disp_w;
    params.disp_h = disp_h;
    params.texture_clip_area = texture_clip_area;
    params.h_flip = h_flip;
    params.v_flip = v_flip;
    params.rb_swap = lv_opengles_color_format_is_rb_swap(cf);
    params.cf = cf;
    lv_opengles_render(&params);
    LV_PROFILER_DRAW_END;
}

void lv_opengles_render_fill(lv_color_t color, const lv_area_t * area, lv_opa_t opa, int32_t disp_w, int32_t disp_h)
{
    LV_CHECK_ARG(area != NULL, return);

    LV_PROFILER_DRAW_BEGIN;
    lv_opengles_render_params_t params;
    lv_opengles_render_params_init(&params);
    params.texture_area = area;
    params.opa = opa;
    params.disp_w = disp_w;
    params.disp_h = disp_h;
    params.texture_clip_area = area;
    params.fill_color = color;
    params.rb_swap = true;
    lv_opengles_render(&params);
    LV_PROFILER_DRAW_END;
}

void lv_opengles_render_display(lv_display_t * display, const lv_opengles_render_params_t * params)
{
    LV_ASSERT(display != NULL);
    LV_ASSERT(params != NULL);
    LV_PROFILER_DRAW_BEGIN;
    /*Without a texture in the parameters, the display layer holds it*/
    unsigned int texture = params->texture ? params->texture : (lv_uintptr_t)display->layer_head->user_data;
    GL_CALL(glActiveTexture(GL_TEXTURE0));
    GL_CALL(glBindTexture(GL_TEXTURE_2D, texture));

    lv_rotation_t rotation = lv_display_get_matrix_rotation(display) ? LV_ROTATION_0 : lv_display_get_rotation(display);

    float vert_buffer[LV_OPENGLES_VERTEX_BUFFER_LEN];
    populate_vertex_buffer(vert_buffer, rotation, 0.f, 0.f, 1.f, 1.f);
    lv_opengles_vertex_buffer_init(vert_buffer, sizeof(vert_buffer));

    float hor_scale = 1.0f;
    float ver_scale = 1.0f;
    float hor_translate = 0.0f;
    float ver_translate = 0.0f;
    hor_scale = params->h_flip ? -hor_scale : hor_scale;
    ver_scale = params->v_flip ? ver_scale : -ver_scale;

    const float transposed_matrix[9] = {
        hor_scale,  0.0f,        0.0f,
        0.0f,       ver_scale,   0.0f,
        hor_translate, ver_translate, 1.0f
    };

    lv_opengles_shader_bind();
    lv_opengles_shader_set_uniform1f("u_ColorDepth", lv_color_format_get_bpp(params->cf));
    lv_opengles_shader_set_uniform1i("u_Texture", 0);
    lv_opengles_shader_set_uniformmatrix3fv("u_VertexTransform", 1, transposed_matrix);
    lv_opengles_shader_set_uniform1f("u_Opa", 1);
    lv_opengles_shader_set_uniform1i("u_IsFill", 0);
    lv_opengles_shader_set_uniform3f("u_FillColor", 1.0f, 1.0f, 1.0f);
    lv_opengles_shader_set_uniform1i("u_SwapRB", params->rb_swap);
    lv_opengles_shader_set_uniform1i("u_PremultipliedSrc", lv_opengles_color_format_is_premultiplied(params->cf));

    lv_opengles_render_draw();
    LV_PROFILER_DRAW_END;
}

void lv_opengles_render_display_texture(lv_display_t * display, bool h_flip, bool v_flip)
{
    /*TODO: Deprecate this function and make lv_opengles_render_display public instead*/
    LV_CHECK_ARG(display != NULL, return);
    lv_opengles_render_display_texture_internal(display, h_flip, v_flip);
}

void lv_opengles_render_display_texture_internal(lv_display_t * display, bool h_flip, bool v_flip)
{
    LV_ASSERT(display != NULL);
    lv_opengles_render_params_t params;
    lv_opengles_render_params_init(&params);
    params.h_flip = h_flip;
    params.v_flip = v_flip;
#if LV_USE_DRAW_OPENGLES
    /*OpenGL ES has drawn into the texture of the display's buffer, in LVGL's channel order*/
    params.texture = lv_draw_opengles_buf_get_texture(lv_display_get_buf_active(display));
    params.rb_swap = true;
#else
    /*The texture was uploaded from the buffer of the display*/
    params.cf = lv_display_get_color_format(display);
    params.rb_swap = lv_opengles_color_format_is_rb_swap(params.cf);
#endif /*LV_USE_DRAW_OPENGLES*/
    lv_opengles_render_display(display, &params);
}

void lv_opengles_render_clear(void)
{
    LV_PROFILER_DRAW_BEGIN;
    GL_CALL(glClear(GL_COLOR_BUFFER_BIT));
    LV_PROFILER_DRAW_END;
}

void lv_opengles_viewport(int32_t x, int32_t y, int32_t w, int32_t h)
{
    LV_PROFILER_DRAW_BEGIN;
    GL_CALL(glViewport(x, y, w, h));
    LV_PROFILER_DRAW_END;
}

void lv_opengles_reinit_state(void)
{
    LV_PROFILER_DRAW_BEGIN;

    /* Rebind VAO, VBO, IBO to restore state after NanoVG or other external GL operations */
    lv_opengles_vertex_array_bind();
    lv_opengles_vertex_buffer_bind();
    lv_opengles_index_buffer_bind();

    /* Re-setup vertex attributes since NanoVG may have modified them */
    for(unsigned int i = 0; i < 2; i++) {
        GL_CALL(glEnableVertexAttribArray(i));
        GL_CALL(glVertexAttribPointer(i, 2, GL_FLOAT, GL_FALSE, 16, (const void *)(intptr_t)(i * 2 * 4)));
    }

    LV_PROFILER_DRAW_END;
}

void lv_opengles_render(const lv_opengles_render_params_t * params)
{
    LV_ASSERT(params != NULL);
    LV_PROFILER_DRAW_BEGIN;
    lv_area_t intersection;
    if(!lv_area_intersect(&intersection, params->texture_area, params->texture_clip_area)) {
        LV_PROFILER_DRAW_END;
        return;
    }

    GL_CALL(glActiveTexture(GL_TEXTURE0));
    GL_CALL(glBindTexture(GL_TEXTURE_2D, params->texture));

    bool is_turned = false;
    if(params->matrix) {
        is_turned = params->matrix->m[0][0] == 0.f;
    }
    float tex_w, tex_h, full_w, full_h, inter_w, inter_h;
    full_w = (float)params->disp_w;
    full_h = (float)params->disp_h;
    if(is_turned) {
        tex_w = (float)lv_area_get_height(&intersection);
        tex_h = (float)lv_area_get_width(&intersection);
        inter_w = (float)intersection.y1;
        inter_h = (float)intersection.x1;
    }
    else {
        tex_w = (float)lv_area_get_width(&intersection);
        tex_h = (float)lv_area_get_height(&intersection);
        inter_w = (float)intersection.x1;
        inter_h = (float)intersection.y1;
    }

    float hor_scale = tex_w / full_w;
    float ver_scale = tex_h / full_h;
    float hor_translate = inter_w / full_w * 2.0f - (1.0f - hor_scale);
    float ver_translate = -(inter_h / full_h * 2.0f - (1.0f - ver_scale));
    hor_scale = params->h_flip ? -hor_scale : hor_scale;
    ver_scale = params->v_flip ? ver_scale : -ver_scale;

    if(params->texture != 0) {
        float clip_x1 = params->h_flip ? lv_opengles_map_float(params->texture_clip_area->x2, params->texture_area->x2,
                                                               params->texture_area->x1, 0.f, 1.f)
                        : lv_opengles_map_float(params->texture_clip_area->x1, params->texture_area->x1, params->texture_area->x2, 0.f, 1.f);
        float clip_x2 = params->h_flip ? lv_opengles_map_float(params->texture_clip_area->x1, params->texture_area->x2,
                                                               params->texture_area->x1, 0.f, 1.f)
                        : lv_opengles_map_float(params->texture_clip_area->x2, params->texture_area->x1, params->texture_area->x2, 0.f, 1.f);
        float clip_y1 = params->v_flip ? lv_opengles_map_float(params->texture_clip_area->y2, params->texture_area->y2,
                                                               params->texture_area->y1, 0.f, 1.f)
                        : lv_opengles_map_float(params->texture_clip_area->y1, params->texture_area->y1, params->texture_area->y2, 0.f, 1.f);
        float clip_y2 = params->v_flip ? lv_opengles_map_float(params->texture_clip_area->y1, params->texture_area->y2,
                                                               params->texture_area->y1, 0.f, 1.f)
                        : lv_opengles_map_float(params->texture_clip_area->y2, params->texture_area->y1, params->texture_area->y2, 0.f, 1.f);

        const float positions[LV_OPENGLES_VERTEX_BUFFER_LEN] = {
            -1.f,  1.0f, clip_x1, clip_y2,
            1.0f,  1.0f, clip_x2, clip_y2,
            1.0f, -1.0f, clip_x2, clip_y1,
            -1.f, -1.0f, clip_x1, clip_y1
        };
        lv_opengles_vertex_buffer_init(positions, sizeof(positions));
    }

    lv_matrix_t matrix;
    lv_matrix_identity(&matrix);

    if(params->matrix) {
        if(is_turned) {
            /* Display turned 90 or 270 */
            if(params->matrix->m[0][1] < 0.f) hor_translate = -hor_translate;
            if(params->matrix->m[1][0] < 0.f) ver_translate = -ver_translate;
            hor_scale = -hor_scale;
            ver_scale = -ver_scale;
            lv_matrix_translate(&matrix, hor_translate, ver_translate);
            lv_matrix_scale(&matrix, hor_scale, ver_scale);

            lv_matrix_t adj_matrix;
            lv_memcpy(&adj_matrix, params->matrix, sizeof(lv_matrix_t));
            adj_matrix.m[0][2] = 0.f;
            adj_matrix.m[1][2] = 0.f;
            lv_matrix_multiply(&matrix, &adj_matrix);

        }
        else {
            /* Display turned 0 or 180 */
            if(params->matrix->m[0][0] < -0.0001f) {
                ver_scale = -ver_scale;
                ver_translate = -ver_translate;
            }

            if(params->matrix->m[1][1] < -0.0001f) {
                hor_scale = -hor_scale;
                hor_translate = -hor_translate;
            }

            lv_matrix_translate(&matrix, hor_translate, ver_translate);
            lv_matrix_scale(&matrix, hor_scale, ver_scale);
        }
    }
    else {
        lv_matrix_translate(&matrix, hor_translate, ver_translate);
        lv_matrix_scale(&matrix, hor_scale, ver_scale);
    }

    lv_matrix_t gl_matrix;
    lv_matrix_transpose(&matrix, &gl_matrix);

    lv_opengles_shader_bind();
    lv_opengles_enable_blending(params->blend_opt);
    lv_opengles_shader_set_uniform1f("u_ColorDepth", lv_color_format_get_bpp(params->cf));
    lv_opengles_shader_set_uniform1i("u_Texture", 0);
    lv_opengles_shader_set_uniformmatrix3fv("u_VertexTransform", 1, (float *)&gl_matrix);
    lv_opengles_shader_set_uniform1f("u_Opa", (float)params->opa / (float)LV_OPA_100);
    lv_opengles_shader_set_uniform1i("u_IsFill", params->texture == 0);
    lv_opengles_shader_set_uniform3f("u_FillColor", (float)params->fill_color.red / 255.0f,
                                     (float)params->fill_color.green / 255.0f,
                                     (float)params->fill_color.blue / 255.0f);
    lv_opengles_shader_set_uniform1i("u_SwapRB", params->rb_swap ? 1 : 0);
    lv_opengles_shader_set_uniform1i("u_PremultipliedSrc", lv_opengles_color_format_is_premultiplied(params->cf));

    lv_opengles_render_draw();
    lv_opengles_disable_blending();
    LV_PROFILER_DRAW_END;
}

/**********************
 *   STATIC FUNCTIONS
 **********************/

static void lv_opengles_enable_blending(bool blend_opt)
{
    GL_CALL(glEnable(GL_BLEND));
    GL_CALL(glBlendFunc(blend_opt ? GL_SRC_ALPHA : GL_ONE, GL_ONE_MINUS_SRC_ALPHA));
}

static void lv_opengles_disable_blending(void)
{
    GL_CALL(glDisable(GL_BLEND));
}

static void lv_opengles_vertex_buffer_init(const void * data, unsigned int size)
{
    if(vertex_buffer_id == 0) GL_CALL(glGenBuffers(1, &vertex_buffer_id));
    GL_CALL(glBindBuffer(GL_ARRAY_BUFFER, vertex_buffer_id));
    GL_CALL(glBufferData(GL_ARRAY_BUFFER, size, data, GL_DYNAMIC_DRAW));
}

static void lv_opengles_vertex_buffer_deinit(void)
{
    if(vertex_buffer_id == 0) return;
    GL_CALL(glDeleteBuffers(1, &vertex_buffer_id));
    vertex_buffer_id = 0;
}

static void lv_opengles_vertex_buffer_bind(void)
{
    GL_CALL(glBindBuffer(GL_ARRAY_BUFFER, vertex_buffer_id));
}

static void lv_opengles_vertex_buffer_unbind(void)
{
    GL_CALL(glBindBuffer(GL_ARRAY_BUFFER, 0));
}

static void lv_opengles_vertex_array_init(void)
{
    if(vertex_array_id == 0) GL_CALL(glGenVertexArrays(1, &vertex_array_id));
}

static void lv_opengles_vertex_array_deinit(void)
{
    if(vertex_array_id == 0) return;
    GL_CALL(glDeleteVertexArrays(1, &vertex_array_id));
    vertex_array_id = 0;
}

static void lv_opengles_vertex_array_bind(void)
{
    GL_CALL(glBindVertexArray(vertex_array_id));
}

static void lv_opengles_vertex_array_unbind(void)
{
    GL_CALL(glBindVertexArray(0));
}

static void lv_opengles_vertex_array_add_buffer(void)
{
    lv_opengles_vertex_buffer_bind();
    intptr_t offset = 0;

    for(unsigned int i = 0; i < 2; i++) {
        lv_opengles_vertex_array_bind();
        GL_CALL(glEnableVertexAttribArray(i));
        GL_CALL(glVertexAttribPointer(i, 2, GL_FLOAT, GL_FALSE, 16, (const void *)offset));
        offset += 2 * 4;
    }
}

static void lv_opengles_index_buffer_init(const unsigned int * data, unsigned int count)
{
    index_buffer_count = count;
    if(index_buffer_id == 0) GL_CALL(glGenBuffers(1, &index_buffer_id));

    GL_CALL(glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, index_buffer_id));

    GL_CALL(glBufferData(GL_ELEMENT_ARRAY_BUFFER, count * sizeof(GLuint), data, GL_STATIC_DRAW));
}

static void lv_opengles_index_buffer_deinit(void)
{
    if(index_buffer_id == 0) return;
    GL_CALL(glDeleteBuffers(1, &index_buffer_id));
    index_buffer_id = 0;
}

static unsigned int lv_opengles_index_buffer_get_count(void)
{
    return index_buffer_count;
}

static void lv_opengles_index_buffer_bind(void)
{
    GL_CALL(glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, index_buffer_id));
}

static void lv_opengles_index_buffer_unbind(void)
{
    GL_CALL(glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, 0));
}

static unsigned int lv_opengles_shader_manager_init(void)
{
    for(lv_opengl_glsl_version_t version = LV_OPENGL_GLSL_VERSION_300ES; version < LV_OPENGL_GLSL_VERSION_LAST; ++version) {
        LV_LOG_INFO("Trying GLSL version %s", lv_opengles_glsl_version_to_string(version));
        {
            /* Initialize the shader manager*/
            lv_opengl_shader_portions_t portions;
            lv_opengles_shader_get_source(&portions, version);
            char * vertex_shader = lv_opengles_shader_get_vertex(version);
            char * frag_shader = lv_opengles_shader_get_fragment(version);
            lv_opengl_shader_manager_init(&shader_manager, portions.all, portions.count, vertex_shader, frag_shader);
            lv_free(vertex_shader);
            lv_free(frag_shader);
        }

        lv_opengl_shader_params_t frag_shader = {.name = "__MAIN__.frag"};
        lv_opengl_shader_params_t vert_shader = {.name = "__MAIN__.vert"};
        lv_opengl_shader_program_t * program = lv_opengl_shader_manager_compile_program(&shader_manager, &frag_shader,
                                                                                        &vert_shader, version);
        if(program) {
            LV_LOG_INFO("Compiled shaders with version %s", lv_opengles_glsl_version_to_string(version));
            return lv_opengl_shader_program_get_id(program);
        }
        lv_opengl_shader_manager_deinit(&shader_manager);
    }
    LV_LOG_ERROR("Failed to initialize shaders");
    return 0;
}

static lv_result_t lv_opengles_shader_init(void)
{
    if(shader_id != 0) {
        return LV_RESULT_OK;
    }
    shader_id = lv_opengles_shader_manager_init();
    return shader_id != 0 ? LV_RESULT_OK : LV_RESULT_INVALID;
}

static void lv_opengles_shader_deinit(void)
{
    if(shader_id == 0) return;
    /* The program is part of the manager and as such will be destroyed inside */
    lv_opengl_shader_manager_deinit(&shader_manager);
    shader_id = 0;
}

static void lv_opengles_shader_bind(void)
{
    GL_CALL(glUseProgram(shader_id));
}

static void lv_opengles_shader_unbind(void)
{
    GL_CALL(glUseProgram(0));
}

static int lv_opengles_shader_get_uniform_location(const char * name)
{
    int id = -1;
    for(size_t i = 0; i < sizeof(shader_location) / sizeof(int); i++) {
        if(lv_strcmp(shader_names[i], name) == 0) {
            id = i;
        }
    }

    LV_ASSERT_FORMAT_MSG(id > -1, "Uniform location doesn't exist for '%s'. Check `shader_location` array", name);

    if(shader_location[id] != 0) {
        return shader_location[id];
    }

    int location;
    GL_CALL(location = glGetUniformLocation(shader_id, name));
    if(location == -1)
        LV_LOG_WARN("Warning: uniform '%s' doesn't exist!", name);

    shader_location[id] = location;
    return location;
}

static void lv_opengles_shader_set_uniform1i(const char * name, int value)
{
    LV_PROFILER_DRAW_BEGIN;
    GL_CALL(glUniform1i(lv_opengles_shader_get_uniform_location(name), value));
    LV_PROFILER_DRAW_END;
}

static void lv_opengles_shader_set_uniformmatrix3fv(const char * name, int count, const float * values)
{
    LV_PROFILER_DRAW_BEGIN;
    /*
     * GLES2.0 doesn't support transposing the matrix via glUniformMatrix3fv so this is the transposed matrix
     * https://registry.khronos.org/OpenGL/specs/es/2.0/es_full_spec_2.0.pdf page 47
     */
    GL_CALL(glUniformMatrix3fv(lv_opengles_shader_get_uniform_location(name), count, GL_FALSE, values));
    LV_PROFILER_DRAW_END;
}

static void lv_opengles_shader_set_uniform1f(const char * name, float value)
{
    LV_PROFILER_DRAW_BEGIN;
    GL_CALL(glUniform1f(lv_opengles_shader_get_uniform_location(name), value));
    LV_PROFILER_DRAW_END;
}

static void lv_opengles_shader_set_uniform3f(const char * name, float value_0, float value_1, float value_2)
{
    LV_PROFILER_DRAW_BEGIN;
    GL_CALL(glUniform3f(lv_opengles_shader_get_uniform_location(name), value_0, value_1, value_2));
    LV_PROFILER_DRAW_END;
}

static void lv_opengles_render_draw(void)
{
    LV_PROFILER_DRAW_BEGIN;
    lv_opengles_shader_bind();
    lv_opengles_vertex_array_bind();
    lv_opengles_index_buffer_bind();
    unsigned int count = lv_opengles_index_buffer_get_count();
    GL_CALL(glDrawElements(GL_TRIANGLES, count, GL_UNSIGNED_INT, NULL));
    LV_PROFILER_DRAW_END;
}

/**
 * Copied from `lv_map` in lv_math.h to operate on floats
 */
static float lv_opengles_map_float(float x, float min_in, float max_in, float min_out, float max_out)
{
    if(max_in >= min_in && x >= max_in) return max_out;
    if(max_in >= min_in && x <= min_in) return min_out;

    if(max_in <= min_in && x <= max_in) return max_out;
    if(max_in <= min_in && x >= min_in) return min_out;

    /**
     * The equation should be:
     *   ((x - min_in) * delta_out) / delta in) + min_out
     * To avoid rounding error reorder the operations:
     *   (x - min_in) * (delta_out / delta_min) + min_out
     */

    float delta_in = max_in - min_in;
    float delta_out = max_out - min_out;

    return ((x - min_in) * delta_out) / delta_in + min_out;
}

static void populate_vertex_buffer(float vertex_buffer[LV_OPENGLES_VERTEX_BUFFER_LEN],
                                   lv_rotation_t rotation, float clip_x1, float clip_y1, float clip_x2, float clip_y2)
{
    switch(rotation) {
        case LV_ROTATION_0:
            vertex_buffer[0] = -1.f;
            vertex_buffer[1] = 1.0f;
            vertex_buffer[2] = clip_x1;
            vertex_buffer[3] = clip_y2;
            vertex_buffer[4] = 1.0f;
            vertex_buffer[5] = 1.0f;
            vertex_buffer[6] = clip_x2;
            vertex_buffer[7] = clip_y2;
            vertex_buffer[8] = 1.0f;
            vertex_buffer[9] = -1.0f;
            vertex_buffer[10] = clip_x2;
            vertex_buffer[11] = clip_y1;
            vertex_buffer[12] = -1.f;
            vertex_buffer[13] = -1.0f;
            vertex_buffer[14] = clip_x1;
            vertex_buffer[15] = clip_y1;
            break;

        case LV_ROTATION_270:
            vertex_buffer[0] = 1.0f;
            vertex_buffer[1] = 1.0f;
            vertex_buffer[2] = clip_x1;
            vertex_buffer[3] = clip_y2;
            vertex_buffer[4] = 1.0f;
            vertex_buffer[5] = -1.0f;
            vertex_buffer[6] = clip_x2;
            vertex_buffer[7] = clip_y2;
            vertex_buffer[8] = -1.f;
            vertex_buffer[9] = -1.0f;
            vertex_buffer[10] = clip_x2;
            vertex_buffer[11] = clip_y1;
            vertex_buffer[12] = -1.f;
            vertex_buffer[13] = 1.0f;
            vertex_buffer[14] = clip_x1;
            vertex_buffer[15] = clip_y1;
            break;

        case LV_ROTATION_180:
            vertex_buffer[0] = 1.0f;
            vertex_buffer[1] = -1.0f;
            vertex_buffer[2] = clip_x1;
            vertex_buffer[3] = clip_y2;
            vertex_buffer[4] = -1.f;
            vertex_buffer[5] = -1.0f;
            vertex_buffer[6] = clip_x2;
            vertex_buffer[7] = clip_y2;
            vertex_buffer[8] = -1.f;
            vertex_buffer[9] = 1.0f;
            vertex_buffer[10] = clip_x2;
            vertex_buffer[11] = clip_y1;
            vertex_buffer[12] = 1.0f;
            vertex_buffer[13] = 1.0f;
            vertex_buffer[14] = clip_x1;
            vertex_buffer[15] = clip_y1;
            break;
        case LV_ROTATION_90:
            vertex_buffer[0] = -1.f;
            vertex_buffer[1] = -1.0f;
            vertex_buffer[2] = clip_x1;
            vertex_buffer[3] = clip_y2;
            vertex_buffer[4] = -1.f;
            vertex_buffer[5] = 1.0f;
            vertex_buffer[6] = clip_x2;
            vertex_buffer[7] = clip_y2;
            vertex_buffer[8] = 1.0f;
            vertex_buffer[9] = 1.0f;
            vertex_buffer[10] = clip_x2;
            vertex_buffer[11] = clip_y1;
            vertex_buffer[12] = 1.0f;
            vertex_buffer[13] = -1.0f;
            vertex_buffer[14] = clip_x1;
            vertex_buffer[15] = clip_y1;
            break;
    }
}
#endif /* LV_USE_OPENGLES */
