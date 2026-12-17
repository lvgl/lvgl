/**
 * @file lv_draw_buf_nanovg.c
 */

/*********************
 *      INCLUDES
 *********************/

#include "../lv_draw_buf_private.h"
#if LV_USE_DRAW_NANOVG

#include "lv_nanovg_fbo_cache.h"
#include "lv_nanovg_utils.h"
#include "lv_draw_nanovg_private.h"
#include "../../libs/nanovg/nanovg_gl_utils.h"
#include "../../drivers/opengles/lv_opengles_private.h"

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
static lv_draw_buf_t * buf_alloc_image(const lv_draw_buf_interface_t * ifc, uint32_t w, uint32_t h,
                                       lv_color_format_t cf);
static lv_draw_buf_t * buf_alloc_fbo(const lv_draw_buf_interface_t * ifc, uint32_t w, uint32_t h,
                                     lv_color_format_t cf);
static void buf_free(const lv_draw_buf_interface_t * ifc, lv_draw_buf_t * buf);
static lv_draw_buf_t * buf_import(const lv_draw_buf_interface_t * ifc, void * data, uint32_t data_size,
                                  uint32_t w, uint32_t h, lv_color_format_t cf, uint32_t stride,
                                  lv_draw_buf_import_flag_t flags);
static void buf_finish(const lv_draw_buf_interface_t * ifc, lv_draw_buf_t * buf, lv_draw_buf_access_t access);
static lv_result_t buf_reshape(const lv_draw_buf_interface_t * ifc, lv_draw_buf_t * buf, lv_color_format_t cf,
                               uint32_t w, uint32_t h, uint32_t stride);
static void release_fbo(lv_draw_nanovg_unit_t * u, lv_draw_nanovg_buf_t * nanovg_buf);
static lv_result_t buf_map(const lv_draw_buf_interface_t * ifc, lv_draw_buf_t * buf, const lv_area_t * area,
                           lv_draw_buf_access_t access, lv_draw_buf_mapping_t * mapping);
static void buf_unmap(const lv_draw_buf_interface_t * ifc, lv_draw_buf_mapping_t * mapping);
static lv_result_t buf_clear(const lv_draw_buf_interface_t * ifc, lv_draw_buf_t * buf, const lv_area_t * area);

static lv_draw_nanovg_buf_t * buf_create_fbo(uint32_t w, uint32_t h, lv_color_format_t cf, uint32_t stride);
static void read_back_area(lv_draw_nanovg_buf_t * buf, const lv_area_t * area, uint8_t * dest_buffer, uint32_t stride);
static void upload_area(lv_draw_nanovg_buf_t * buf, const lv_area_t * area, uint8_t * data, uint32_t stride);
static void rebind_current_fbo(lv_draw_nanovg_unit_t * u);

static bool cf_has_fbo(lv_color_format_t cf);
static bool cf_has_layer_fbo(lv_color_format_t cf);
static void apply_pending_premultiplication(lv_draw_nanovg_buf_t * nanovg_buf);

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
 * Map downloads an area of an FBO into CPU memory and unmap uploads it back after a write, so that the CPU can reach
 * the pixels while NanoVG keeps drawing into GPU memory.
 */
void lv_draw_nanovg_init_buf_interface(lv_draw_nanovg_unit_t * u)
{
    /*Layers, displays and images are GPU memory NanoVG draws into: an FBO each. The display driver shows the
     *display's FBO. Glyphs are CPU memory: the font engine writes them and NanoVG's caches upload them*/
    u->buf_ifc = (lv_draw_buf_interface_t) {
        .alloc_layer_cb = buf_alloc_layer,
        .alloc_display_cb = buf_alloc_image,
        .alloc_image_cb = buf_alloc_image,
        .alloc_glyph_cb = lv_draw_buf_cpu_alloc,
        .free_cb = buf_free,
        .import_cb = buf_import,
        .import_unaligned_cb = lv_draw_buf_import_copy,
        .finish_cb = buf_finish,
        .reshape_cb = buf_reshape,
        .map_cb = buf_map,
        .unmap_cb = buf_unmap,
        .clear_cb = buf_clear,
        .ctx = u,
    };
}

int lv_draw_nanovg_buf_get_image(const lv_draw_buf_t * buf, int flags)
{
    LV_PROFILER_DRAW_BEGIN;
    if(lv_draw_nanovg_buf_get_fbo(buf) == NULL) {
        LV_PROFILER_DRAW_END;
        return -1;
    }
    lv_draw_nanovg_buf_t * nanovg_buf = (lv_draw_nanovg_buf_t *)buf;
    struct NVGLUframebuffer * fb = lv_nanovg_fbo_cache_entry_to_fb(nanovg_buf->fbo);
    const lv_color_format_t cf = buf->header.cf;
    lv_draw_nanovg_unit_t * u = buf->ifc->ctx;
    lv_draw_nanovg_buf_begin_source(u, &nanovg_buf->base);

    /* Premultiplied pixels and formats without alpha are read as premultiplied,
     * straight alpha is premultiplied by NanoVG when it samples */
    const bool premultiplied = cf == LV_COLOR_FORMAT_ARGB8888_PREMULTIPLIED ||
                               lv_draw_buf_has_flag(buf, LV_IMAGE_FLAGS_PREMULTIPLIED) ||
                               !lv_color_format_has_alpha(cf);
    const int image_flags = (premultiplied ? NVG_IMAGE_PREMULTIPLIED : 0) | (flags & NVG_IMAGE_CLAMP_TO_BORDER);

    /* The FBO's own image covers the plain premultiplied case */
    if(image_flags == NVG_IMAGE_PREMULTIPLIED) {
        int ret_ = lv_nanovg_fb_get_image_handle(fb);
        LV_PROFILER_DRAW_END;
        return ret_;
    }

    /* The other combinations are images on the same texture, made on first use */
    const uint32_t index = (premultiplied ? 0 : 1) | ((flags & NVG_IMAGE_CLAMP_TO_BORDER) ? 2 : 0);
    if(nanovg_buf->image_handles[index] == 0) {
        nanovg_buf->image_handles[index] = lv_nanovg_fb_create_image(u->vg, fb, buf->header.w, buf->header.h, image_flags);
    }
    LV_PROFILER_DRAW_END;
    return nanovg_buf->image_handles[index];
}

/*
 * Make the buffer a draw target. It is stamped with the unit's `frame_id`, which is how `buf_finish()` knows the frame
 * must be ended before the CPU reads, and its mirror is marked stale. A buffer with `pending_premultiplication` is
 * mapped RW and premultiplied once, then flagged PREMULTIPLIED.
 */
void lv_draw_nanovg_buf_begin_target(lv_draw_nanovg_unit_t * u, lv_draw_buf_t * draw_buf)
{
    LV_PROFILER_DRAW_BEGIN;
    if(lv_draw_nanovg_buf_get_fbo(draw_buf) == NULL) {
        LV_PROFILER_DRAW_END;
        return;
    }

    if(draw_buf->ifc != &u->buf_ifc) {
        LV_PROFILER_DRAW_END;
        return;
    }

    lv_draw_nanovg_buf_t * nanovg_buf = (lv_draw_nanovg_buf_t *) draw_buf;
    apply_pending_premultiplication(nanovg_buf);

    nanovg_buf->frame_id = u->frame_id;
    nanovg_buf->mirror_stale = nanovg_buf->mirror != NULL;
    LV_PROFILER_DRAW_END;
}

/*
 * Make the buffer a draw source. It is stamped with the unit's `frame_id`, so `buf_finish()` ends the frame before the
 * CPU reads it.
 */
void lv_draw_nanovg_buf_begin_source(lv_draw_nanovg_unit_t * u, lv_draw_buf_t * draw_buf)
{
    LV_PROFILER_DRAW_BEGIN;
    if(lv_draw_nanovg_buf_get_fbo(draw_buf) == NULL) {
        LV_PROFILER_DRAW_END;
        return;
    }

    if(draw_buf->ifc != &u->buf_ifc) {
        LV_PROFILER_DRAW_END;
        return;
    }
    lv_draw_nanovg_buf_t * nanovg_buf = (lv_draw_nanovg_buf_t *) draw_buf;
    nanovg_buf->frame_id = u->frame_id;
    LV_PROFILER_DRAW_END;
}

/**********************
 *   STATIC FUNCTIONS
 **********************/

static lv_draw_buf_t * buf_alloc_layer(const lv_draw_buf_interface_t * ifc, uint32_t w, uint32_t h,
                                       lv_color_format_t cf)
{
    if(w * h == 0 || !cf_has_layer_fbo(cf)) {
        return lv_draw_buf_cpu_alloc(ifc, w, h, cf);
    }
    return buf_alloc_fbo(ifc, w, h, cf);
}

static lv_draw_buf_t * buf_alloc_image(const lv_draw_buf_interface_t * ifc, uint32_t w, uint32_t h,
                                       lv_color_format_t cf)
{
    if(!cf_has_fbo(cf) || w * h == 0) {
        return lv_draw_buf_cpu_alloc(ifc, w, h, cf);
    }
    return buf_alloc_fbo(ifc, w, h, cf);
}

static lv_draw_buf_t * buf_alloc_fbo(const lv_draw_buf_interface_t * ifc, uint32_t w, uint32_t h,
                                     lv_color_format_t cf)
{
    LV_PROFILER_DRAW_BEGIN;
    lv_draw_nanovg_unit_t * u = (lv_draw_nanovg_unit_t *)ifc->ctx;
    const uint32_t stride = lv_draw_buf_get_stride(ifc, w, cf);
    lv_draw_nanovg_buf_t * buf = buf_create_fbo(w, h, cf, stride);
    if(buf == NULL) {
        LV_PROFILER_DRAW_END;
        return NULL;
    }
    buf->fbo = lv_nanovg_fbo_cache_get(u, w, h, 0, NVG_TEXTURE_RGBA);
    buf->fbo_px_capacity = w * h;
    if(!buf->fbo) {
        lv_free(buf);
        LV_PROFILER_DRAW_END;
        return NULL;
    }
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

    lv_draw_nanovg_unit_t * u = (lv_draw_nanovg_unit_t *)ifc->ctx;
    release_fbo(u, (lv_draw_nanovg_buf_t *)buf);

    /*Poison the magic before freeing so UAF access can be detected*/
    buf->header.magic = LV_IMAGE_HEADER_DEADBEEF;
    lv_free(buf);
    LV_PROFILER_DRAW_END;
}

/*
 * Import memory. A format with no layer FBO is wrapped as CPU memory. Otherwise an FBO of the same size is made and
 * the memory is uploaded to it (`upload_area()`). A read-only import is copied into the FBO and the memory isn't used
 * again. A writable import isn't copied: the memory becomes the buffer's `mirror` and the buffer takes its stride.
 * The stride and alignment checks are the core's. An ARGB8888 import is marked `pending_premultiplication`.
 */
static lv_draw_buf_t * buf_import(const lv_draw_buf_interface_t * ifc, void * data, uint32_t data_size,
                                  uint32_t w, uint32_t h, lv_color_format_t cf, uint32_t stride,
                                  lv_draw_buf_import_flag_t flags)
{
    LV_PROFILER_DRAW_BEGIN;
    if(w * h == 0 || !cf_has_layer_fbo(cf)) {
        lv_draw_buf_t * ret_ = lv_draw_buf_cpu_import(ifc, data, data_size, w, h, cf, stride, flags);
        LV_PROFILER_DRAW_END;
        return ret_;
    }
    lv_draw_nanovg_buf_t * buf = (lv_draw_nanovg_buf_t *) buf_alloc_fbo(ifc, w, h, cf);
    if(!buf) {
        LV_PROFILER_DRAW_END;
        return NULL;
    }
    lv_area_t area;
    lv_area_set(&area, 0, 0, w - 1, h - 1);
    upload_area(buf, &area, data, stride);
    if(!(flags & LV_DRAW_BUF_IMPORT_FLAG_READ_ONLY)) {
        buf->mirror = data;
        buf->mirror_stride = stride;
    }

    buf->pending_premultiplication = cf == LV_COLOR_FORMAT_ARGB8888;
    buf->base.header.stride = stride;
    buf->base.imported = 1;
    LV_PROFILER_DRAW_END;
    return &buf->base;
}

/*
 * Make the FBO up to date for the CPU. If the buffer was used in the current frame (`frame_id`), end the NanoVG
 * frame so the queued draws reach the FBO. If the GPU wrote a mirrored buffer (`mirror_stale`), read the whole FBO
 * back into the mirror.
 */
static void buf_finish(const lv_draw_buf_interface_t * ifc, lv_draw_buf_t * buf, lv_draw_buf_access_t access)
{
    LV_PROFILER_DRAW_BEGIN;
    if(buf->is_cpu_buf) {
        LV_PROFILER_DRAW_END;
        return;
    }

    if(access == LV_DRAW_BUF_ACCESS_WRITE) {
        LV_PROFILER_DRAW_END;
        return;
    }

    lv_draw_nanovg_buf_t * nanovg_buf = (lv_draw_nanovg_buf_t *)buf;
    lv_draw_nanovg_unit_t * u = (lv_draw_nanovg_unit_t *)ifc->ctx;

    if(nanovg_buf->frame_id == u->frame_id) {
        lv_nanovg_end_frame(u);
    }

    if(nanovg_buf->mirror_stale) {
        LV_ASSERT(nanovg_buf->mirror != NULL);
        lv_area_t area;
        lv_area_set(&area, 0, 0, buf->header.w - 1, buf->header.h - 1);
        read_back_area(nanovg_buf, &area, nanovg_buf->mirror, nanovg_buf->mirror_stride);
        nanovg_buf->mirror_stale = false;
    }
    LV_PROFILER_DRAW_END;
}

/*
 * Reshape without losing the buffer. A CPU buffer only needs the shape to fit `data_size`. An FBO buffer is
 * refused when it has a mirror, when its format has no layer FBO, when the shape is empty or when it has more pixels
 * than the buffer was created with (`fbo_px_capacity`). A new size takes another FBO from the cache and releases the
 * old one, so the
 * content is lost.
 */
static lv_result_t buf_reshape(const lv_draw_buf_interface_t * ifc, lv_draw_buf_t * buf, lv_color_format_t cf,
                               uint32_t w, uint32_t h, uint32_t stride)
{
    LV_PROFILER_DRAW_BEGIN;
    lv_draw_nanovg_unit_t * u = (lv_draw_nanovg_unit_t *)ifc->ctx;
    if(buf->is_cpu_buf) {
        const lv_draw_buf_cpu_t * cpu_buf = (const lv_draw_buf_cpu_t *)buf;
        const bool fits = lv_draw_buf_calculate_size(w, h, cf, stride) <= cpu_buf->data_size;
        LV_PROFILER_DRAW_END;
        return fits ? LV_RESULT_OK : LV_RESULT_INVALID;
    }
    lv_draw_nanovg_buf_t * nanovg_buf = (lv_draw_nanovg_buf_t *)buf;

    /*Imported memory keeps its shape, and the FBO holds only the formats it was made for*/
    if(nanovg_buf->mirror || !cf_has_layer_fbo(cf) || w * h == 0) {
        LV_PROFILER_DRAW_END;
        return LV_RESULT_INVALID;
    }
    /*Like CPU memory, a buffer doesn't grow*/
    if(w * h > nanovg_buf->fbo_px_capacity) {
        LV_PROFILER_DRAW_END;
        return LV_RESULT_INVALID;
    }
    if(w == buf->header.w && h == buf->header.h) {
        LV_PROFILER_DRAW_END;
        return LV_RESULT_OK;
    }

    /*An FBO has the size of its buffer: another size needs another FBO*/
    lv_nanovg_fbo_t * fbo = lv_nanovg_fbo_cache_get(u, w, h, 0, NVG_TEXTURE_RGBA);
    if(fbo == NULL) {
        LV_PROFILER_DRAW_END;
        return LV_RESULT_INVALID;
    }
    release_fbo(u, nanovg_buf);
    nanovg_buf->fbo = fbo;
    nanovg_buf->pending_premultiplication = false;
    LV_PROFILER_DRAW_END;
    return LV_RESULT_OK;
}

/*
 * Flush the buffer with `buf_finish()`, unbind it if it is bound, give the FBO back to the cache and delete the
 * images made on its texture.
 */
static void release_fbo(lv_draw_nanovg_unit_t * u, lv_draw_nanovg_buf_t * nanovg_buf)
{
    LV_PROFILER_DRAW_BEGIN;
    if(nanovg_buf->fbo) {
        buf_finish(&u->buf_ifc, &nanovg_buf->base, LV_DRAW_BUF_ACCESS_READ);
        if(u->current_fbo == nanovg_buf->fbo) {
            u->fbo_bound = false;
        }
        lv_nanovg_fbo_cache_release(u, nanovg_buf->fbo);
        nanovg_buf->fbo = NULL;
    }
    /*The images were made on the FBO's texture*/
    for(uint32_t i = 0; i < LV_ARRAYLEN(nanovg_buf->image_handles); ++i) {
        if(nanovg_buf->image_handles[i] == 0) {
            continue;
        }
        nvgDeleteImage(u->vg, nanovg_buf->image_handles[i]);
        nanovg_buf->image_handles[i] = 0;
    }
    LV_PROFILER_DRAW_END;
}

/*
 * Map an area. With a mirror the mapping points inside the mirror and has the mirror's stride. Without one it is a
 * packed block: READ and RW fill it with `read_back_area()`, WRITE leaves it uninitialized, so a WRITE mapping must
 * write every pixel it maps.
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
    lv_draw_nanovg_buf_t * nanovg_buf = (lv_draw_nanovg_buf_t *)buf;
    uint8_t * block = NULL;
    const uint32_t px_size = lv_color_format_get_size(buf->header.cf);
    const uint32_t stride = nanovg_buf->mirror ? nanovg_buf->mirror_stride : lv_area_get_width(area) * px_size;
    if(nanovg_buf->mirror) {
        size_t index = area->y1 * stride + area->x1 * px_size;
        block = nanovg_buf->mirror + index;
    }
    else {
        block = lv_malloc(stride * lv_area_get_height(area));
        if(!block) {
            LV_PROFILER_DRAW_END;
            return LV_RESULT_INVALID;
        }
    }

    const bool is_mapped_for_reading = access != LV_DRAW_BUF_ACCESS_WRITE;
    const bool is_block_stale = !nanovg_buf->mirror || nanovg_buf->mirror_stale;
    if(is_mapped_for_reading && is_block_stale) {
        read_back_area(nanovg_buf, area, block, stride);
    }
    mapping->data = block;
    mapping->stride = stride;
    LV_PROFILER_DRAW_END;
    return LV_RESULT_OK;
}

/*
 * Unmap an area. After WRITE or RW the area is uploaded to the FBO texture (`upload_area()`) and the block is freed,
 * but never the mirror. An ARGB8888 buffer that isn't premultiplied is marked `pending_premultiplication`.
 */
static void buf_unmap(const lv_draw_buf_interface_t * ifc, lv_draw_buf_mapping_t * mapping)
{
    LV_UNUSED(ifc);
    LV_PROFILER_DRAW_BEGIN;
    if(mapping->buf->is_cpu_buf) {
        LV_PROFILER_DRAW_END;
        return;
    }
    lv_draw_nanovg_buf_t * nanovg_buf = (lv_draw_nanovg_buf_t *)mapping->buf;

    const bool is_read = mapping->access == LV_DRAW_BUF_ACCESS_READ;
    if(!is_read) {
        /* Push what the CPU wrote back to the FBO */
        upload_area(nanovg_buf, &mapping->area, mapping->data, mapping->stride);
        nanovg_buf->pending_premultiplication = mapping->cf == LV_COLOR_FORMAT_ARGB8888 &&
                                                !lv_draw_buf_has_flag(mapping->buf, LV_IMAGE_FLAGS_PREMULTIPLIED);
    }

    /* map sets mapping->data to nanovg_buf->mirror when it exists so don't free it*/
    if(!nanovg_buf->mirror) {
        lv_free(mapping->data);
    }
    LV_PROFILER_DRAW_END;
}

/*
 * Clear an area with a scissored glClear: transparent for a format with alpha, opaque black without. It ends the
 * frame first, resets `pending_premultiplication` and marks a mirror stale. CPU buffers return LV_RESULT_INVALID, so
 * the core clears them through a mapping.
 */
static lv_result_t buf_clear(const lv_draw_buf_interface_t * ifc, lv_draw_buf_t * buf, const lv_area_t * area)
{
    if(buf->is_cpu_buf) {
        return LV_RESULT_INVALID;
    }
    lv_draw_nanovg_unit_t * u = (lv_draw_nanovg_unit_t *)ifc->ctx;
    lv_draw_nanovg_buf_t * nanovg_buf = (lv_draw_nanovg_buf_t *)buf;
    LV_PROFILER_DRAW_BEGIN;
    lv_nanovg_end_frame(u);

    LV_PROFILER_BEGIN_TAG("nvgBindFramebuffer");
    nvgluBindFramebuffer(lv_nanovg_fbo_cache_entry_to_fb(nanovg_buf->fbo));
    LV_PROFILER_END_TAG("nvgBindFramebuffer");

    GLboolean prev_scissor_test = glIsEnabled(GL_SCISSOR_TEST);
    GLint prev_scissor_box[4] = {0};
    GLfloat prev_clear_color[4] = {0};
    glGetIntegerv(GL_SCISSOR_BOX, prev_scissor_box);
    glGetFloatv(GL_COLOR_CLEAR_VALUE, prev_clear_color);
    const int32_t buf_h = (int32_t)buf->header.h;
    const int32_t w = lv_area_get_width(area);
    const int32_t h = lv_area_get_height(area);

    LV_PROFILER_DRAW_BEGIN_TAG("glClear");
    glEnable(GL_SCISSOR_TEST);
    /* GL puts the origin at the bottom left */
    glScissor(area->x1, buf_h - area->y1 - h, w, h);
    /*Zeroed memory of a format without alpha is opaque black*/
    glClearColor(0, 0, 0, lv_color_format_has_alpha(buf->header.cf) ? 0 : 1);
    glClear(GL_COLOR_BUFFER_BIT | GL_STENCIL_BUFFER_BIT);
    LV_PROFILER_DRAW_END_TAG("glClear");

    rebind_current_fbo(u);
    if(!prev_scissor_test) glDisable(GL_SCISSOR_TEST);
    glScissor(prev_scissor_box[0], prev_scissor_box[1], prev_scissor_box[2], prev_scissor_box[3]);
    glClearColor(prev_clear_color[0], prev_clear_color[1], prev_clear_color[2], prev_clear_color[3]);
    nanovg_buf->pending_premultiplication = false;
    nanovg_buf->mirror_stale = nanovg_buf->mirror != NULL;
    LV_PROFILER_DRAW_END;
    return LV_RESULT_OK;
}

static lv_draw_nanovg_buf_t * buf_create_fbo(uint32_t w, uint32_t h, lv_color_format_t cf, uint32_t stride)
{
    LV_PROFILER_DRAW_BEGIN;
    lv_draw_nanovg_buf_t * buf = lv_malloc_zeroed(sizeof(*buf));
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

static void read_back_area(lv_draw_nanovg_buf_t * buf, const lv_area_t * area, uint8_t * dest_buffer, uint32_t stride)
{
    lv_draw_nanovg_unit_t * u = buf->base.ifc->ctx;
    const lv_color_format_t cf = buf->base.header.cf;
    const int32_t buf_h = (int32_t)buf->base.header.h;
    const int32_t w = lv_area_get_width(area);

    switch(cf) {
        case LV_COLOR_FORMAT_ARGB8888:
        case LV_COLOR_FORMAT_ARGB8888_PREMULTIPLIED:
        case LV_COLOR_FORMAT_XRGB8888:
        case LV_COLOR_FORMAT_RGB888:
        case LV_COLOR_FORMAT_RGB565:
        case LV_COLOR_FORMAT_A8:
            break;
        default:
            LV_LOG_WARN("Unsupported color format: %d", cf);
            return;
    }

    uint8_t * rgba = lv_malloc(w * 4);
    if(!rgba) {
        return;
    }

    LV_PROFILER_DRAW_BEGIN;
    nvgluBindFramebuffer(lv_nanovg_fbo_cache_entry_to_fb(buf->fbo));
    for(int32_t y = area->y1; y <= area->y2; y++) {
        uint8_t * row = dest_buffer + (y - area->y1) * stride;
        /* GL ES only guarantees RGBA8 reads: read that and convert, GL's origin is the bottom left */
        glReadPixels(area->x1, buf_h - 1 - y, w, 1, GL_RGBA, GL_UNSIGNED_BYTE, rgba);
        const uint8_t * src = rgba;
        switch(cf) {
            case LV_COLOR_FORMAT_ARGB8888:
            case LV_COLOR_FORMAT_ARGB8888_PREMULTIPLIED:
            case LV_COLOR_FORMAT_XRGB8888: {
                    lv_color32_t * px = (lv_color32_t *)row;
                    for(int32_t x = 0; x < w; x++, src += 4) {
                        px[x].red = src[0];
                        px[x].green = src[1];
                        px[x].blue = src[2];
                        px[x].alpha = src[3];
                    }
                    break;
                }
            case LV_COLOR_FORMAT_RGB888: {
                    lv_color_t * px = (lv_color_t *)row;
                    for(int32_t x = 0; x < w; x++, src += 4) {
                        px[x].red = src[0];
                        px[x].green = src[1];
                        px[x].blue = src[2];
                    }
                    break;
                }
            case LV_COLOR_FORMAT_RGB565: {
                    lv_color16_t * px = (lv_color16_t *)row;
                    for(int32_t x = 0; x < w; x++, src += 4) {
                        px[x].red = src[0] >> 3;
                        px[x].green = src[1] >> 2;
                        px[x].blue = src[2] >> 3;
                    }
                    break;
                }
            case LV_COLOR_FORMAT_A8:
                for(int32_t x = 0; x < w; x++, src += 4) {
                    row[x] = src[3];
                }
                break;
            default:
                break;
        }
    }
    lv_free(rgba);
    rebind_current_fbo(u);
    LV_PROFILER_DRAW_END;
}

static void upload_area(lv_draw_nanovg_buf_t * buf, const lv_area_t * area, uint8_t * data, uint32_t stride)
{
    const lv_color_format_t cf = buf->base.header.cf;
    const int32_t buf_h = (int32_t)buf->base.header.h;
    const int32_t w = lv_area_get_width(area);

    switch(cf) {
        case LV_COLOR_FORMAT_ARGB8888:
        case LV_COLOR_FORMAT_ARGB8888_PREMULTIPLIED:
        case LV_COLOR_FORMAT_XRGB8888:
        case LV_COLOR_FORMAT_RGB888:
        case LV_COLOR_FORMAT_RGB565:
        case LV_COLOR_FORMAT_A8:
            break;
        default:
            LV_LOG_WARN("Unsupported color format: %d", cf);
            return;
    }

    const int32_t h = lv_area_get_height(area);
    uint8_t * rgba_all = lv_malloc((size_t)w * h * 4);
    if(rgba_all == NULL) {
        LV_LOG_WARN("Couldn't allocate the upload buffer");
        return;
    }

    LV_PROFILER_DRAW_BEGIN;
    glBindTexture(GL_TEXTURE_2D, lv_nanovg_fb_get_texture(lv_nanovg_fbo_cache_entry_to_fb(buf->fbo)));

    for(int32_t y = area->y1; y <= area->y2; y++) {
        uint8_t * row = data + (y - area->y1) * stride;
        /* GL puts the origin at the bottom left, LVGL at the top left: the rows are stored bottom-up */
        uint8_t * dst = rgba_all + (size_t)(area->y2 - y) * w * 4;

        switch(cf) {
            case LV_COLOR_FORMAT_ARGB8888:
            case LV_COLOR_FORMAT_ARGB8888_PREMULTIPLIED:
            case LV_COLOR_FORMAT_XRGB8888: {
                    const lv_color32_t * src = (const lv_color32_t *)row;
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
                    const lv_color_t * src = (const lv_color_t *)row;
                    for(int32_t x = 0; x < w; x++) {
                        *dst++ = src[x].red;
                        *dst++ = src[x].green;
                        *dst++ = src[x].blue;
                        *dst++ = 0xFF;
                    }
                    break;
                }
            case LV_COLOR_FORMAT_RGB565: {
                    const lv_color16_t * src = (const lv_color16_t *)row;
                    for(int32_t x = 0; x < w; x++) {
                        *dst++ = (uint8_t)((src[x].red << 3) | (src[x].red >> 2));
                        *dst++ = (uint8_t)((src[x].green << 2) | (src[x].green >> 4));
                        *dst++ = (uint8_t)((src[x].blue << 3) | (src[x].blue >> 2));
                        *dst++ = 0xFF;
                    }
                    break;
                }
            case LV_COLOR_FORMAT_A8: {
                    for(int32_t x = 0; x < w; x++) {
                        *dst++ = 0;
                        *dst++ = 0;
                        *dst++ = 0;
                        *dst++ = row[x];
                    }
                    break;
                }
            default:
                break;
        }
    }

    LV_PROFILER_DRAW_BEGIN_TAG("glTexSubImage2D");
    glTexSubImage2D(GL_TEXTURE_2D, 0, area->x1, buf_h - 1 - area->y2, w, h, GL_RGBA, GL_UNSIGNED_BYTE, rgba_all);
    LV_PROFILER_DRAW_END_TAG("glTexSubImage2D");

    lv_free(rgba_all);
    LV_PROFILER_DRAW_END;
}

static void rebind_current_fbo(lv_draw_nanovg_unit_t * u)
{
    if(u->fbo_bound) {
        lv_draw_nanovg_bind_framebuffer(u->current_fbo);
    }
}

/**
 * Layers can also be A8 FBOs
 */
static bool cf_has_layer_fbo(lv_color_format_t cf)
{
    return cf_has_fbo(cf) || cf == LV_COLOR_FORMAT_A8;
}

static bool cf_has_fbo(lv_color_format_t cf)
{
    switch(cf) {
        case LV_COLOR_FORMAT_ARGB8888:
        case LV_COLOR_FORMAT_ARGB8888_PREMULTIPLIED:
        case LV_COLOR_FORMAT_XRGB8888:
        case LV_COLOR_FORMAT_RGB888:
        case LV_COLOR_FORMAT_RGB565:
            return true;
        default:
            return false;
    }
}

static void apply_pending_premultiplication(lv_draw_nanovg_buf_t * nanovg_buf)
{
    LV_PROFILER_DRAW_BEGIN;
    if(LV_LIKELY(!nanovg_buf->pending_premultiplication)) {
        LV_PROFILER_DRAW_END;
        return;
    }
    /* premultiply the full buffer*/
    lv_draw_buf_mapping_t mapping;
    if(LV_UNLIKELY(lv_draw_buf_map(&nanovg_buf->base, NULL, LV_DRAW_BUF_ACCESS_RW, &mapping) != LV_RESULT_OK)) {
        LV_PROFILER_DRAW_END;
        return;
    }
    const uint32_t h = lv_area_get_height(&mapping.area);
    const uint32_t w = lv_area_get_width(&mapping.area);
    for(uint32_t y = 0; y < h; y++) {
        lv_color32_t * row = (lv_color32_t *)(mapping.data + y * mapping.stride);
        for(uint32_t x = 0; x < w; x++) {
            lv_color_premultiply(&row[x]);
        }
    }
    nanovg_buf->pending_premultiplication = false;
    lv_draw_buf_set_flag(&nanovg_buf->base, LV_IMAGE_FLAGS_PREMULTIPLIED);
    lv_draw_buf_unmap(&mapping);
    LV_PROFILER_DRAW_END;
}

#endif /*LV_USE_DRAW_NANOVG*/
