/**
 * @file lv_draw_sw_mesh.c
 *
 */

/*********************
 *      INCLUDES
 *********************/

#include "lv_draw_sw.h"

#if LV_USE_DRAW_SW_MESH

#include "../lv_draw_mesh_private.h"
#include "blend/lv_draw_sw_blend_private.h"
#include "../../misc/lv_area_private.h"

/*********************
 *      DEFINES
 *********************/

/*Limit temporary storage independently of screen, mesh and texture size. */
#define SPAN_SIZE 64

/**********************
 *      TYPEDEFS
 **********************/

typedef struct {
    const uint8_t * data;
    int32_t width;
    int32_t height;
    uint32_t stride;
    uint32_t pixel_size;
    lv_color_format_t cf;
    lv_mesh_wrap_t wrap_u;
    lv_mesh_wrap_t wrap_v;
    bool bilinear;
    bool has_alpha;
    bool premultiplied;
    bool swapped;
} sampler_t;

typedef struct {
    lv_layer_t * layer;
    const lv_draw_mesh_dsc_t * dsc;
    lv_area_t clip;
    sampler_t sampler;
    lv_draw_sw_blend_dsc_t blend;
    lv_color32_t tint;
    bool flat_color;
    bool white_multiplier;
    lv_color32_t span[SPAN_SIZE];
} rasterizer_t;

/**********************
 *  STATIC PROTOTYPES
 **********************/

static bool init_sampler(sampler_t * sampler, const lv_draw_mesh_dsc_t * dsc);
static void draw_face(rasterizer_t * r, const lv_mesh_face_t * face);
static void draw_span(rasterizer_t * r, const lv_mesh_face_t * face, const lv_area_t * span, const int64_t * start);

/**********************
 *   GLOBAL FUNCTIONS
 **********************/

lv_result_t lv_draw_mesh_to_buf(lv_draw_buf_t * dest, const lv_draw_mesh_dsc_t * dsc, const lv_area_t * clip)
{
    LV_CHECK_ARG(dest != NULL, return LV_RESULT_INVALID);
    LV_CHECK_ARG(dsc != NULL, return LV_RESULT_INVALID);
    const lv_image_header_t * header = &dest->header;
    if(!dest->data || !dest->handlers || !header->w || !header->h) return LV_RESULT_INVALID;
    if(header->flags & (LV_IMAGE_FLAGS_COMPRESSED | LV_IMAGE_FLAGS_PREMULTIPLIED)) return LV_RESULT_INVALID;
    switch(header->cf) {
#if LV_DRAW_SW_SUPPORT_RGB565
        case LV_COLOR_FORMAT_RGB565:
#endif
#if LV_DRAW_SW_SUPPORT_RGB888
        case LV_COLOR_FORMAT_RGB888:
#endif
#if LV_DRAW_SW_SUPPORT_XRGB8888
        case LV_COLOR_FORMAT_XRGB8888:
#endif
        case LV_COLOR_FORMAT_ARGB8888:
            break;
        default:
            return LV_RESULT_INVALID;
    }
    uint32_t row_bytes = header->w * lv_color_format_get_size(header->cf);
    if(header->stride < row_bytes || (uint64_t)header->stride * header->h > dest->data_size) return LV_RESULT_INVALID;

    /*Keep display-backed layers and their GPU resources out of this CPU-only path. */
    lv_layer_t layer;
    lv_layer_init(&layer);
    layer.draw_buf = dest;
    layer.color_format = header->cf;
    lv_area_set(&layer.buf_area, 0, 0, header->w - 1, header->h - 1);
    layer._clip_area = layer.buf_area;
    if(clip && !lv_area_intersect(&layer._clip_area, &layer.buf_area, clip)) return LV_RESULT_OK;
    layer.phy_clip_area = layer._clip_area;
    lv_result_t res = lv_draw_sw_mesh(&layer, &layer._clip_area, dsc);
    if(res == LV_RESULT_OK) lv_draw_buf_flush_cache(dest, &layer._clip_area);
    return res;
}

lv_result_t lv_draw_sw_mesh(lv_layer_t * layer, const lv_area_t * clip_area, const lv_draw_mesh_dsc_t * dsc)
{
    rasterizer_t r;
    r.layer = layer;
    r.dsc = dsc;
    if(dsc->opa <= LV_OPA_MIN) return LV_RESULT_OK;
    if(!lv_area_intersect(&r.clip, clip_area, &layer->buf_area)) return LV_RESULT_OK;

    /*A draw event can replace the buffers after submission. Check the
     *effective descriptor before converting coordinates to fixed point. */
    lv_area_t bounds;
    if(!lv_draw_mesh_get_bounds(dsc, &bounds)) return LV_RESULT_INVALID;
    if(!lv_area_intersect(&r.clip, &bounds, &r.clip)) return LV_RESULT_OK;
    if(dsc->depth) {
        if(!lv_draw_mesh_depth_valid(dsc->depth)) return LV_RESULT_INVALID;
        if(!lv_area_intersect(&r.clip, &r.clip, &dsc->depth->area)) return LV_RESULT_OK;
    }
    if(dsc->texture) {
        if(dsc->texture->data == layer->draw_buf->data) return LV_RESULT_INVALID;
        if(!init_sampler(&r.sampler, dsc)) return LV_RESULT_INVALID;
    }

    LV_PROFILER_DRAW_BEGIN;
    lv_memzero(&r.blend, sizeof(r.blend));
    r.blend.src_buf = r.span;
    r.blend.src_color_format = LV_COLOR_FORMAT_ARGB8888;
    r.blend.src_stride = sizeof(r.span);
    r.blend.opa = dsc->opa;
    r.blend.blend_mode = dsc->blend_mode;

    for(uint32_t i = 0; i < dsc->index_count; i += 3) {
        lv_mesh_face_t face;
        if(!lv_draw_mesh_prepare_face(dsc, i, &face)) continue;
        draw_face(&r, &face);
    }
    LV_PROFILER_DRAW_END;
    return LV_RESULT_OK;
}

/**********************
 *   STATIC FUNCTIONS
 **********************/

static bool init_sampler(sampler_t * s, const lv_draw_mesh_dsc_t * dsc)
{
    const lv_draw_buf_t * texture = dsc->texture;
    if(!texture->data || !texture->header.w || !texture->header.h) return false;
    if(texture->header.flags & LV_IMAGE_FLAGS_COMPRESSED) return false;
    s->cf = texture->header.cf;
    switch(s->cf) {
        case LV_COLOR_FORMAT_A8:
        case LV_COLOR_FORMAT_L8:
        case LV_COLOR_FORMAT_RGB565:
        case LV_COLOR_FORMAT_RGB565_SWAPPED:
        case LV_COLOR_FORMAT_RGB888:
        case LV_COLOR_FORMAT_XRGB8888:
        case LV_COLOR_FORMAT_ARGB8888:
        case LV_COLOR_FORMAT_ARGB8888_PREMULTIPLIED:
            break;
        default:
            return false;
    }
    s->data = texture->data;
    s->width = texture->header.w;
    s->height = texture->header.h;
    s->stride = texture->header.stride;
    s->pixel_size = lv_color_format_get_size(s->cf);
    s->wrap_u = dsc->wrap_u;
    s->wrap_v = dsc->wrap_v;
    s->bilinear = dsc->bilinear;
    s->swapped = (s->cf == LV_COLOR_FORMAT_RGB565_SWAPPED) != LV_BIG_ENDIAN_SYSTEM;
    s->premultiplied = s->cf == LV_COLOR_FORMAT_ARGB8888_PREMULTIPLIED ||
                       (s->cf == LV_COLOR_FORMAT_ARGB8888 && (texture->header.flags & LV_IMAGE_FLAGS_PREMULTIPLIED));
    s->has_alpha = s->premultiplied || s->cf == LV_COLOR_FORMAT_A8 || s->cf == LV_COLOR_FORMAT_ARGB8888;
    uint32_t used = s->pixel_size * s->width;
    return s->stride >= used && (uint64_t)(s->height - 1) * s->stride + used <= texture->data_size;
}

static inline int32_t address(int32_t i, int32_t n, lv_mesh_wrap_t wrap)
{
    if((uint32_t)i < (uint32_t)n) return i;
    if(wrap == LV_MESH_WRAP_CLAMP) return i < 0 ? 0 : n - 1;
    int32_t period = wrap == LV_MESH_WRAP_MIRROR ? n * 2 : n;
    i %= period;
    if(i < 0) i += period;
    return i < n ? i : period - i - 1;
}

static inline int32_t floor_int(lv_value_precise_t v)
{
    int32_t i = (int32_t)v;
    return i - (v < i);
}

static inline uint8_t multiply(uint32_t a, uint32_t b)
{
    return (uint8_t)((a * b + 127) / 255);
}

static inline lv_color32_t texel(const sampler_t * s, int32_t x, int32_t y)
{
    /*Read bytes rather than words so imported textures may have odd row strides. */
    const uint8_t * p = s->data + y * s->stride + x * s->pixel_size;
    lv_color32_t c;
    if(s->pixel_size >= 3) {
        c.blue = p[0];
        c.green = p[1];
        c.red = p[2];
        c.alpha = s->has_alpha ? p[3] : 255;
    }
    else if(s->pixel_size == 2) {
        uint32_t v = p[s->swapped] | ((uint32_t)p[!s->swapped] << 8);
        uint32_t r = v >> 11;
        uint32_t g = (v >> 5) & 63;
        uint32_t b = v & 31;
        c.red = (r << 3) | (r >> 2);
        c.green = (g << 2) | (g >> 4);
        c.blue = (b << 3) | (b >> 2);
        c.alpha = 255;
    }
    else {
        c.red = c.green = c.blue = s->has_alpha ? 255 : p[0];
        c.alpha = s->has_alpha ? p[0] : 255;
    }
    return c;
}

static inline uint8_t unpremultiply(uint32_t channel, uint32_t alpha)
{
    return channel >= alpha ? 255 : (uint8_t)((channel * 255 + alpha / 2) / alpha);
}

static inline lv_color32_t nearest(const sampler_t * s, lv_value_precise_t u, lv_value_precise_t v)
{
    int32_t x = address(floor_int(u * s->width), s->width, s->wrap_u);
    int32_t y = address(floor_int(v * s->height), s->height, s->wrap_v);
    lv_color32_t c = texel(s, x, y);
    if(s->premultiplied && c.alpha && c.alpha != 255) {
        c.red = unpremultiply(c.red, c.alpha);
        c.green = unpremultiply(c.green, c.alpha);
        c.blue = unpremultiply(c.blue, c.alpha);
    }
    return c;
}

static inline uint32_t weighted(uint32_t a, uint32_t b, uint32_t c, uint32_t d, const uint32_t * w)
{
    return a * w[0] + b * w[1] + c * w[2] + d * w[3];
}

static inline lv_color32_t bilinear(const sampler_t * s, lv_value_precise_t u, lv_value_precise_t v)
{
    /*Normalized coordinates describe texel boundaries. At a repeat seam the
     *neighbors must wrap independently, including for negative UVs. */
    u = u * s->width - 0.5f;
    v = v * s->height - 0.5f;
    int32_t x = floor_int(u);
    int32_t y = floor_int(v);
    uint32_t fx = (uint32_t)((u - x) * 256.0f + 0.5f);
    uint32_t fy = (uint32_t)((v - y) * 256.0f + 0.5f);
    int32_t x0 = address(x, s->width, s->wrap_u);
    int32_t x1 = address(x + 1, s->width, s->wrap_u);
    int32_t y0 = address(y, s->height, s->wrap_v);
    int32_t y1 = address(y + 1, s->height, s->wrap_v);
    lv_color32_t a = texel(s, x0, y0);
    lv_color32_t b = texel(s, x1, y0);
    lv_color32_t c = texel(s, x0, y1);
    lv_color32_t d = texel(s, x1, y1);
    uint32_t w[4] = {(256 - fx) * (256 - fy), fx * (256 - fy), (256 - fx) * fy, fx * fy};

    lv_color32_t result;
    if(!s->has_alpha || (a.alpha & b.alpha & c.alpha & d.alpha) == 255) {
        result.red = (weighted(a.red, b.red, c.red, d.red, w) + 32768) >> 16;
        result.green = (weighted(a.green, b.green, c.green, d.green, w) + 32768) >> 16;
        result.blue = (weighted(a.blue, b.blue, c.blue, d.blue, w) + 32768) >> 16;
        result.alpha = 255;
        return result;
    }

    /*Weight straight colors by coverage before interpolation. Retain all
     *fractional alpha bits until the final division to avoid dark fringes.
     *The largest numerator is 65536 * 255 * 255 plus half the denominator. */
    uint32_t alpha = weighted(a.alpha, b.alpha, c.alpha, d.alpha, w);
    if(alpha < 32768) return lv_color32_make(0, 0, 0, 0);
    w[0] *= s->premultiplied ? 255 : a.alpha;
    w[1] *= s->premultiplied ? 255 : b.alpha;
    w[2] *= s->premultiplied ? 255 : c.alpha;
    w[3] *= s->premultiplied ? 255 : d.alpha;
    uint32_t red = (weighted(a.red, b.red, c.red, d.red, w) + alpha / 2) / alpha;
    uint32_t green = (weighted(a.green, b.green, c.green, d.green, w) + alpha / 2) / alpha;
    uint32_t blue = (weighted(a.blue, b.blue, c.blue, d.blue, w) + alpha / 2) / alpha;
    result.red = LV_MIN(255, red);
    result.green = LV_MIN(255, green);
    result.blue = LV_MIN(255, blue);
    result.alpha = (alpha + 32768) >> 16;
    return result;
}

static inline uint8_t interpolate(uint8_t a, uint8_t b, uint8_t c, const lv_value_precise_t * w)
{
    return (uint8_t)(a * w[0] + b * w[1] + c * w[2] + 0.5f);
}

static inline lv_color32_t shade(const rasterizer_t * r, const lv_mesh_face_t * face, const lv_value_precise_t * w)
{
    lv_color32_t result;
    if(r->flat_color) result = r->tint;
    else {
        lv_color32_t a = face->v[0]->color;
        lv_color32_t b = face->v[1]->color;
        lv_color32_t c = face->v[2]->color;
        result.red = interpolate(a.red, b.red, c.red, w);
        result.green = interpolate(a.green, b.green, c.green, w);
        result.blue = interpolate(a.blue, b.blue, c.blue, w);
        result.alpha = interpolate(a.alpha, b.alpha, c.alpha, w);
    }
    if(r->dsc->texture) {
        lv_value_precise_t u;
        lv_value_precise_t v;
        lv_mesh_texcoords(face, w, &u, &v);
        const sampler_t * s = &r->sampler;
        lv_color32_t t = s->bilinear ? bilinear(s, u, v) : nearest(s, u, v);
        if(r->white_multiplier) result = t;
        else {
            result.red = multiply(result.red, t.red);
            result.green = multiply(result.green, t.green);
            result.blue = multiply(result.blue, t.blue);
            result.alpha = multiply(result.alpha, t.alpha);
        }
    }
    if(r->dsc->recolor_opa) {
        uint32_t mix = r->dsc->recolor_opa;
        const lv_color_t tint = r->dsc->recolor;
        result.red = (result.red * (255 - mix) + tint.red * mix + 127) / 255;
        result.green = (result.green * (255 - mix) + tint.green * mix + 127) / 255;
        result.blue = (result.blue * (255 - mix) + tint.blue * mix + 127) / 255;
    }
    return result;
}

static inline void blend_span(rasterizer_t * r, const lv_area_t * block)
{
    r->blend.src_area = block;
    r->blend.blend_area = block;
    lv_draw_sw_blend(r->layer, &r->clip, &r->blend);
}

static void draw_span(rasterizer_t * r, const lv_mesh_face_t * face, const lv_area_t * span, const int64_t * start)
{
    int64_t a = start[0];
    int64_t b = start[1];
    int64_t c = start[2];
    lv_mesh_depth_t * depth = r->dsc->depth;
    uint16_t * row = NULL;
    if(depth) row = depth->data + (span->y1 - depth->area.y1) * depth->stride + (span->x1 - depth->area.x1);

    lv_area_t block = *span;
    for(int32_t x = span->x1; x <= span->x2; x += SPAN_SIZE) {
        int32_t n = LV_MIN(span->x2 - x + 1, SPAN_SIZE);
        bool visible = false;
        for(int32_t i = 0; i < n; i++) {
            lv_value_precise_t weights[3];
            lv_value_precise_t z;
            lv_mesh_interpolate(face, a, b, c, weights, row ? &z : NULL);
            a += face->edges[0].x;
            b += face->edges[1].x;
            c += face->edges[2].x;

            uint16_t sample = 0;
            if(row) {
                sample = lv_mesh_depth_sample(z);
                if(sample >= row[i]) {
                    r->span[i] = lv_color32_make(0, 0, 0, 0);
                    continue;
                }
            }

            lv_color32_t color = shade(r, face, weights);
            r->span[i] = color;
            if(multiply(color.alpha, r->dsc->opa) <= LV_OPA_MIN) {
                r->span[i].alpha = 0;
                continue;
            }
            visible = true;
            if(row && !r->dsc->depth_read_only) row[i] = sample;
        }
        if(row) row += n;
        if(!visible) continue;
        block.x1 = x;
        block.x2 = x + n - 1;
        blend_span(r, &block);
    }
}

static void draw_face(rasterizer_t * r, const lv_mesh_face_t * face)
{
    lv_area_t rect;
    if(!lv_area_intersect(&rect, &r->clip, &face->bounds)) return;
    int32_t len = lv_area_get_width(&rect);

    /*A grid usually has one multiplier for the entire face. An opaque
     *white multiplier leaves all four sampled channels unchanged. */
    lv_color32_t tint = face->v[0]->color;
    r->flat_color = lv_color32_eq(tint, face->v[1]->color) && lv_color32_eq(tint, face->v[2]->color);
    r->tint = tint;
    r->white_multiplier = r->flat_color && (tint.red & tint.green & tint.blue & tint.alpha) == 255;

    /*Without per-pixel inputs, shade a span once and reuse it on each
     *covered row. Keep the same ARGB blend and opacity rounding. */
    bool solid = !r->dsc->texture && !r->dsc->depth && !r->dsc->recolor_opa && r->flat_color;
    if(solid) {
        if(multiply(tint.alpha, r->dsc->opa) <= LV_OPA_MIN) return;
        int32_t count = LV_MIN(len, SPAN_SIZE);
        for(int32_t i = 0; i < count; i++) r->span[i] = tint;
    }

    int64_t values[3];
    for(int32_t j = 0; j < 3; j++) {
        values[j] = lv_mesh_edge_value(&face->edges[j], rect.x1, rect.y1);
    }

    /*On a scanline each edge is a linear inequality. Intersect the three
     *intervals before shading, so thin or oblique triangles do not walk
     *every pixel in their bounding box. */
    for(int32_t y = rect.y1; y <= rect.y2; y++) {
        int32_t first = 0;
        int32_t last = len - 1;
        for(int32_t j = 0; j < 3; j++) {
            const lv_mesh_edge_t * edge = &face->edges[j];
            int64_t at_left = values[j] - edge->bias;
            int64_t at_right = at_left + (int64_t)edge->x * (len - 1);
            if(at_left < 0 && at_right < 0) {
                last = -1;
                break;
            }
            if(at_left < 0) {
                int32_t x = (int32_t)((-at_left + edge->x - 1) / edge->x);
                first = LV_MAX(first, x);
            }
            else if(at_right < 0) {
                int32_t x = (int32_t)(at_left / -edge->x);
                last = LV_MIN(last, x);
            }
        }
        if(solid) {
            for(int32_t x = first; x <= last; x += SPAN_SIZE) {
                lv_area_t block = {rect.x1 + x, y, rect.x1 + LV_MIN(x + SPAN_SIZE - 1, last), y};
                blend_span(r, &block);
            }
        }
        else if(first <= last) {
            int64_t start[3];
            for(int32_t j = 0; j < 3; j++) {
                start[j] = values[j] + (int64_t)first * face->edges[j].x;
            }
            lv_area_t span = {rect.x1 + first, y, rect.x1 + last, y};
            draw_span(r, face, &span, start);
        }
        for(int32_t j = 0; j < 3; j++) values[j] += face->edges[j].y;
    }
}

#endif /*LV_USE_DRAW_SW_MESH*/
