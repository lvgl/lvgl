/**
 * @file lv_draw_buf_opengles.c
 *
 */

/*********************
 *      INCLUDES
 *********************/

#include "lv_draw_opengles_private.h"

#if LV_USE_DRAW_OPENGLES

#include "../lv_draw_buf_private.h"
#include "../../drivers/opengles/lv_opengles_debug.h"
#include "../../drivers/opengles/lv_opengles_private.h"
#include "../../misc/lv_area_private.h"

/*********************
 *      DEFINES
 *********************/

/**********************
 *      TYPEDEFS
 **********************/

/**********************
 *  STATIC PROTOTYPES
 **********************/

static lv_draw_buf_t * buf_alloc_layer(const lv_draw_buf_interface_t * ifc, uint32_t w, uint32_t h,
                                       lv_color_format_t cf);
static void buf_free(const lv_draw_buf_interface_t * ifc, lv_draw_buf_t * buf);
static lv_result_t buf_reshape(const lv_draw_buf_interface_t * ifc, lv_draw_buf_t * buf, lv_color_format_t cf,
                               uint32_t w, uint32_t h, uint32_t stride);
static lv_draw_buf_t * buf_import(const lv_draw_buf_interface_t * ifc, void * data, uint32_t data_size,
                                  uint32_t w, uint32_t h, lv_color_format_t cf, uint32_t stride,
                                  lv_draw_buf_import_flag_t flags);
static lv_result_t buf_map(const lv_draw_buf_interface_t * ifc, lv_draw_buf_t * buf, const lv_area_t * area,
                           lv_draw_buf_access_t access, lv_draw_buf_mapping_t * mapping);
static void buf_unmap(const lv_draw_buf_interface_t * ifc, lv_draw_buf_mapping_t * mapping);
static lv_result_t buf_clear(const lv_draw_buf_interface_t * ifc, lv_draw_buf_t * buf, const lv_area_t * area);
static void read_back_area(lv_draw_opengles_buf_t * buf, const lv_area_t * area, uint8_t * dest, uint32_t stride);
static void upload_area(lv_draw_opengles_buf_t * buf, const lv_area_t * area, const uint8_t * src, uint32_t stride);
static void clear_texture_area(lv_draw_opengles_unit_t * u, unsigned int texture, int32_t tex_h,
                               const lv_area_t * area);

/**********************
 *  STATIC VARIABLES
 **********************/

/**********************
 *      MACROS
 **********************/

/**********************
 *   GLOBAL FUNCTIONS
 **********************/

/*
 * Map downloads an area of a texture into CPU memory and unmap uploads it back after a write, so that the CPU can
 * reach the pixels while OpenGL ES keeps drawing into GPU memory.
 */
void lv_draw_buf_opengles_init_interface(lv_draw_opengles_unit_t * u)
{
    /*Layers and displays are textures OpenGL ES draws into: the display driver shows the display's texture.
     *Images and glyphs are CPU memory the SW leaves read*/
    u->buf_ifc = (lv_draw_buf_interface_t) {
        .alloc_layer_cb = buf_alloc_layer,
        .alloc_display_cb = buf_alloc_layer,
        .alloc_image_cb = lv_draw_buf_cpu_alloc,
        .alloc_glyph_cb = lv_draw_buf_cpu_alloc,
        .free_cb = buf_free,
        .import_cb = buf_import,
        .import_unaligned_cb = lv_draw_buf_import_copy,
        .reshape_cb = buf_reshape,
        .map_cb = buf_map,
        .unmap_cb = buf_unmap,
        .clear_cb = buf_clear,
        .ctx = u,
    };
}

lv_draw_opengles_buf_t * lv_draw_buf_opengles_create_texture(uint32_t w, uint32_t h, lv_color_format_t cf,
                                                             uint32_t stride)
{
    LV_PROFILER_DRAW_BEGIN;
    lv_draw_opengles_buf_t * buf = lv_malloc_zeroed(sizeof(*buf));
    if(buf == NULL) {
        LV_PROFILER_DRAW_END;
        return NULL;
    }

    lv_draw_buf_t * base = &buf->base;
    base->header.magic = LV_DRAW_BUF_HEADER_MAGIC;
    base->header.w = w;
    base->header.h = h;
    base->header.cf = cf;
    base->header.stride = stride;
    LV_PROFILER_DRAW_END;
    return buf;
}

bool lv_draw_buf_opengles_cf_is_texture_readable(lv_color_format_t cf)
{
    switch(cf) {
        case LV_COLOR_FORMAT_ARGB8888:
        case LV_COLOR_FORMAT_ARGB8888_PREMULTIPLIED:
        case LV_COLOR_FORMAT_XRGB8888:
        case LV_COLOR_FORMAT_RGB888:
        case LV_COLOR_FORMAT_RGB565:
        case LV_COLOR_FORMAT_A8:
            return true;
        default:
            return false;
    }
}

/**********************
 *   STATIC FUNCTIONS
 **********************/

/*
 * Allocate a buffer for a layer or a display: a texture buffer (`lv_draw_opengles_buf_t`) when the format can be read
 * back (`lv_draw_buf_opengles_cf_is_texture_readable()`), CPU memory otherwise. The texture is owned by the buffer and
 * `buf_free()` deletes it. A texture buffer has no CPU address and no `finish_cb`.
 */
static lv_draw_buf_t * buf_alloc_layer(const lv_draw_buf_interface_t * ifc, uint32_t w, uint32_t h,
                                       lv_color_format_t cf)
{
    LV_PROFILER_DRAW_BEGIN;
    if(w * h == 0 || !lv_draw_buf_opengles_cf_is_texture_readable(cf)) {
        lv_draw_buf_t * ret_ = lv_draw_buf_cpu_alloc(ifc, w, h, cf);
        LV_PROFILER_DRAW_END;
        return ret_;
    }

    lv_draw_opengles_buf_t * buf = lv_draw_buf_opengles_create_texture(w, h, cf, lv_draw_buf_get_stride(ifc, w, cf));
    if(buf == NULL) {
        LV_PROFILER_DRAW_END;
        return NULL;
    }

    buf->texture = lv_draw_opengles_create_texture((int32_t)w, (int32_t)h, NULL);
    if(buf->texture == 0) {
        lv_free(buf);
        LV_PROFILER_DRAW_END;
        return NULL;
    }
    buf->texture_px_capacity = w * h;
    buf->owns_texture = true;
    LV_PROFILER_DRAW_END;
    return &buf->base;
}

static void buf_free(const lv_draw_buf_interface_t * ifc, lv_draw_buf_t * buf)
{
    LV_PROFILER_DRAW_BEGIN;
    if(buf->is_cpu_buf) {
        lv_draw_buf_cpu_free(ifc, buf);
        LV_PROFILER_DRAW_END;
        return;
    }

    lv_draw_opengles_buf_t * gl_buf = (lv_draw_opengles_buf_t *)buf;
    if(gl_buf->owns_texture) {
        GL_CALL(glDeleteTextures(1, &gl_buf->texture));
    }
    gl_buf->texture = 0;

    /*Poison the magic before freeing so UAF access can be detected*/
    buf->header.magic = LV_IMAGE_HEADER_DEADBEEF;
    lv_free(buf);
    LV_PROFILER_DRAW_END;
}

/*
 * Reshape without losing the buffer. A CPU buffer only needs the shape to fit `data_size`. A texture buffer is
 * refused when the texture belongs to the application, when its format can't be read back, when the shape is empty or
 * when it has more pixels than the texture was created with (`texture_px_capacity`). Another size reallocates the
 * texture storage with glTexImage2D, so the content is lost.
 */
static lv_result_t buf_reshape(const lv_draw_buf_interface_t * ifc, lv_draw_buf_t * buf, lv_color_format_t cf,
                               uint32_t w, uint32_t h, uint32_t stride)
{
    LV_UNUSED(ifc);
    LV_PROFILER_DRAW_BEGIN;
    if(buf->is_cpu_buf) {
        const lv_draw_buf_cpu_t * cpu_buf = (const lv_draw_buf_cpu_t *)buf;
        const bool fits = lv_draw_buf_calculate_size(w, h, cf, stride) <= cpu_buf->data_size;
        LV_PROFILER_DRAW_END;
        return fits ? LV_RESULT_OK : LV_RESULT_INVALID;
    }
    lv_draw_opengles_buf_t * gl_buf = (lv_draw_opengles_buf_t *)buf;

    /*The application's texture keeps its size, and a texture holds only the formats it can be read in*/
    if(!gl_buf->owns_texture || !lv_draw_buf_opengles_cf_is_texture_readable(cf) || w * h == 0) {
        LV_PROFILER_DRAW_END;
        return LV_RESULT_INVALID;
    }
    /*Like CPU memory, a buffer doesn't grow*/
    if(w * h > gl_buf->texture_px_capacity) {
        LV_PROFILER_DRAW_END;
        return LV_RESULT_INVALID;
    }
    if(w == buf->header.w && h == buf->header.h) {
        LV_PROFILER_DRAW_END;
        return LV_RESULT_OK;
    }

    /*A texture has the size of its buffer: give it the new size, its content is lost*/
    GL_CALL(glBindTexture(GL_TEXTURE_2D, gl_buf->texture));
    GL_CALL(glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, (GLsizei)w, (GLsizei)h, 0, GL_RGBA, GL_UNSIGNED_BYTE, NULL));
    GL_CALL(glBindTexture(GL_TEXTURE_2D, 0));
    LV_PROFILER_DRAW_END;
    return LV_RESULT_OK;
}

/*
 * Import memory as CPU memory, never into a texture: this unit draws into textures only. The stride and alignment
 * checks are the core's.
 */
static lv_draw_buf_t * buf_import(const lv_draw_buf_interface_t * ifc, void * data, uint32_t data_size,
                                  uint32_t w, uint32_t h, lv_color_format_t cf, uint32_t stride,
                                  lv_draw_buf_import_flag_t flags)
{
    /*OpenGL ES draws only during a display refresh, never into imported memory: wrap it as it is*/
    return lv_draw_buf_cpu_import(ifc, data, data_size, w, h, cf, stride, flags);
}

/*
 * Map an area of a texture as a packed block. READ and RW fill it from the texture with `read_back_area()`, WRITE
 * leaves it uninitialized, so a WRITE mapping must write every pixel it maps.
 */
static lv_result_t buf_map(const lv_draw_buf_interface_t * ifc, lv_draw_buf_t * buf, const lv_area_t * area,
                           lv_draw_buf_access_t access, lv_draw_buf_mapping_t * mapping)
{
    LV_PROFILER_DRAW_BEGIN;
    if(buf->is_cpu_buf) {
        lv_result_t ret_ = lv_draw_buf_cpu_map(ifc, buf, area, access, mapping);
        LV_PROFILER_DRAW_END;
        return ret_;
    }
    lv_draw_opengles_buf_t * gl_buf = (lv_draw_opengles_buf_t *)buf;

    /*A texture has no CPU address: map a copy of the area, unmap uploads it after a write*/
    const uint32_t stride = lv_area_get_width(area) * lv_color_format_get_size(buf->header.cf);
    uint8_t * block = lv_malloc(stride * lv_area_get_height(area));
    if(block == NULL) {
        LV_LOG_WARN("No memory to map %"LV_PRId32"x%"LV_PRId32, lv_area_get_width(area), lv_area_get_height(area));
        LV_PROFILER_DRAW_END;
        return LV_RESULT_INVALID;
    }

    if(access != LV_DRAW_BUF_ACCESS_WRITE) {
        read_back_area(gl_buf, area, block, stride);
    }
    mapping->data = block;
    mapping->stride = stride;
    LV_PROFILER_DRAW_END;
    return LV_RESULT_OK;
}

/*
 * Unmap an area. After WRITE or RW the block is uploaded to the texture with `upload_area()` and then freed.
 * `draw_image()` uses the `write_count` of a draw buffer source as part of its texture cache entry, so a write makes
 * the cached texture stale.
 */
static void buf_unmap(const lv_draw_buf_interface_t * ifc, lv_draw_buf_mapping_t * mapping)
{
    LV_UNUSED(ifc);
    LV_PROFILER_DRAW_BEGIN;
    if(mapping->buf->is_cpu_buf) {
        LV_PROFILER_DRAW_END;
        return;
    }
    lv_draw_opengles_buf_t * gl_buf = (lv_draw_opengles_buf_t *)mapping->buf;

    if(mapping->access != LV_DRAW_BUF_ACCESS_READ) {
        upload_area(gl_buf, &mapping->area, mapping->data, mapping->stride);
    }
    lv_free(mapping->data);
    LV_PROFILER_DRAW_END;
}

/*
 * Clear the area of a texture to zero with `clear_texture_area()`. CPU buffers return LV_RESULT_INVALID, so the core
 * clears them through a mapping.
 */
static lv_result_t buf_clear(const lv_draw_buf_interface_t * ifc, lv_draw_buf_t * buf, const lv_area_t * area)
{
    LV_UNUSED(ifc);
    LV_PROFILER_DRAW_BEGIN;
    if(buf->is_cpu_buf) {
        LV_PROFILER_DRAW_END;
        return LV_RESULT_INVALID;
    }
    lv_draw_opengles_buf_t * gl_buf = (lv_draw_opengles_buf_t *)buf;

    clear_texture_area(ifc->ctx, gl_buf->texture, (int32_t)buf->header.h, area);
    LV_PROFILER_DRAW_END;
    return LV_RESULT_OK;
}

static void read_back_area(lv_draw_opengles_buf_t * buf, const lv_area_t * area, uint8_t * dest, uint32_t stride)
{
    const lv_color_format_t cf = buf->base.header.cf;
    const int32_t buf_h = (int32_t)buf->base.header.h;
    const int32_t w = lv_area_get_width(area);

    uint8_t * rgba = lv_malloc(w * 4);
    if(rgba == NULL) {
        LV_LOG_WARN("Couldn't allocate the read back row buffer");
        return;
    }

    LV_PROFILER_DRAW_BEGIN;
    GLint prev_fbo = 0;
    GL_CALL(glGetIntegerv(GL_FRAMEBUFFER_BINDING, &prev_fbo));
    GL_CALL(glBindFramebuffer(GL_FRAMEBUFFER, lv_draw_opengles_get_framebuffer(buf->base.ifc->ctx)));
    GL_CALL(glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, buf->texture, 0));
    GL_CALL(glPixelStorei(GL_PACK_ALIGNMENT, 1));

    for(int32_t y = area->y1; y <= area->y2; y++) {
        uint8_t * row = dest + (y - area->y1) * stride;
        /*GL ES only guarantees RGBA8 reads: read that and convert*/
        GL_CALL(glReadPixels(area->x1, buf_h - 1 - y, w, 1, GL_RGBA, GL_UNSIGNED_BYTE, rgba));
        const uint8_t * src = rgba;
        int32_t x;
        switch(cf) {
            case LV_COLOR_FORMAT_ARGB8888:
            case LV_COLOR_FORMAT_ARGB8888_PREMULTIPLIED:
            case LV_COLOR_FORMAT_XRGB8888:
                lv_memcpy(row, rgba, w * 4);
                break;
            case LV_COLOR_FORMAT_RGB888:
                for(x = 0; x < w; x++, src += 4) {
                    row[x * 3 + 0] = src[0];
                    row[x * 3 + 1] = src[1];
                    row[x * 3 + 2] = src[2];
                }
                break;
            case LV_COLOR_FORMAT_RGB565: {
                    lv_color16_t * px = (lv_color16_t *)row;
                    for(x = 0; x < w; x++, src += 4) {
                        px[x].blue = src[0] >> 3;
                        px[x].green = src[1] >> 2;
                        px[x].red = src[2] >> 3;
                    }
                    break;
                }
            case LV_COLOR_FORMAT_A8:
                for(x = 0; x < w; x++, src += 4) {
                    row[x] = src[3];
                }
                break;
            default:
                break;
        }
    }

    GL_CALL(glBindFramebuffer(GL_FRAMEBUFFER, (GLuint)prev_fbo));
    lv_free(rgba);
    LV_PROFILER_DRAW_END;
}

static void upload_area(lv_draw_opengles_buf_t * buf, const lv_area_t * area, const uint8_t * src, uint32_t stride)
{
    const lv_color_format_t cf = buf->base.header.cf;
    const int32_t buf_h = (int32_t)buf->base.header.h;
    const int32_t w = lv_area_get_width(area);

    uint8_t * rgba = lv_malloc(w * 4);
    if(rgba == NULL) {
        LV_LOG_WARN("Couldn't allocate the upload row buffer");
        return;
    }

    LV_PROFILER_DRAW_BEGIN;
    GL_CALL(glBindTexture(GL_TEXTURE_2D, buf->texture));
    GL_CALL(glPixelStorei(GL_UNPACK_ALIGNMENT, 1));

    for(int32_t y = area->y1; y <= area->y2; y++) {
        const uint8_t * row = src + (y - area->y1) * stride;
        uint8_t * dst = rgba;
        int32_t x;
        switch(cf) {
            case LV_COLOR_FORMAT_ARGB8888:
            case LV_COLOR_FORMAT_ARGB8888_PREMULTIPLIED:
                lv_memcpy(rgba, row, w * 4);
                break;
            case LV_COLOR_FORMAT_XRGB8888:
                for(x = 0; x < w; x++, row += 4) {
                    *dst++ = row[0];
                    *dst++ = row[1];
                    *dst++ = row[2];
                    *dst++ = 0xFF;
                }
                break;
            case LV_COLOR_FORMAT_RGB888:
                for(x = 0; x < w; x++, row += 3) {
                    *dst++ = row[0];
                    *dst++ = row[1];
                    *dst++ = row[2];
                    *dst++ = 0xFF;
                }
                break;
            case LV_COLOR_FORMAT_RGB565: {
                    const lv_color16_t * px = (const lv_color16_t *)row;
                    for(x = 0; x < w; x++) {
                        *dst++ = (uint8_t)((px[x].blue << 3) | (px[x].blue >> 2));
                        *dst++ = (uint8_t)((px[x].green << 2) | (px[x].green >> 4));
                        *dst++ = (uint8_t)((px[x].red << 3) | (px[x].red >> 2));
                        *dst++ = 0xFF;
                    }
                    break;
                }
            case LV_COLOR_FORMAT_A8:
                for(x = 0; x < w; x++) {
                    *dst++ = 0;
                    *dst++ = 0;
                    *dst++ = 0;
                    *dst++ = row[x];
                }
                break;
            default:
                break;
        }
        GL_CALL(glTexSubImage2D(GL_TEXTURE_2D, 0, area->x1, buf_h - 1 - y, w, 1, GL_RGBA, GL_UNSIGNED_BYTE, rgba));
    }

    GL_CALL(glBindTexture(GL_TEXTURE_2D, 0));
    lv_free(rgba);
    LV_PROFILER_DRAW_END;
}

static void clear_texture_area(lv_draw_opengles_unit_t * u, unsigned int texture, int32_t tex_h,
                               const lv_area_t * area)
{
    LV_PROFILER_DRAW_BEGIN;
    const int32_t w = lv_area_get_width(area);
    const int32_t h = lv_area_get_height(area);

    GLint prev_fbo = 0;
    GLint prev_scissor_box[4] = {0};
    GLfloat prev_clear_color[4] = {0};
    GLboolean prev_scissor_test = glIsEnabled(GL_SCISSOR_TEST);
    GL_CALL(glGetIntegerv(GL_FRAMEBUFFER_BINDING, &prev_fbo));
    GL_CALL(glGetIntegerv(GL_SCISSOR_BOX, prev_scissor_box));
    GL_CALL(glGetFloatv(GL_COLOR_CLEAR_VALUE, prev_clear_color));

    GL_CALL(glBindFramebuffer(GL_FRAMEBUFFER, lv_draw_opengles_get_framebuffer(u)));
    GL_CALL(glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, texture, 0));

    GL_CALL(glEnable(GL_SCISSOR_TEST));
    GL_CALL(glScissor(area->x1, tex_h - area->y1 - h, w, h));
    GL_CALL(glClearColor(0.0f, 0.0f, 0.0f, 0.0f));
    GL_CALL(glClear(GL_COLOR_BUFFER_BIT));

    /*Restore previous GL state.*/
    if(!prev_scissor_test) {
        GL_CALL(glDisable(GL_SCISSOR_TEST));
    }
    GL_CALL(glScissor(prev_scissor_box[0], prev_scissor_box[1], prev_scissor_box[2], prev_scissor_box[3]));
    GL_CALL(glClearColor(prev_clear_color[0], prev_clear_color[1], prev_clear_color[2], prev_clear_color[3]));
    GL_CALL(glBindFramebuffer(GL_FRAMEBUFFER, (GLuint)prev_fbo));
    LV_PROFILER_DRAW_END;
}

#endif /*LV_USE_DRAW_OPENGLES*/
