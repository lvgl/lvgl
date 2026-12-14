/**
 * @file lv_draw_sw_glass_render.c
 */

/*********************
 *      INCLUDES
 *********************/
#include "lv_draw_sw_glass_private.h"

#if LV_USE_DRAW_SW_GLASS

/*********************
 *      DEFINES
 *********************/

#define ONE 256
#define HALF 128
#define RB_MASK 0x00ff00ffU

/**********************
 *      TYPEDEFS
 **********************/

typedef struct {
    const lv_draw_sw_glass_t * ctx;
    int32_t unit;          /**< Sample coordinate step in Q8 */
    int32_t origin;        /**< Align the first sample with the center of its tile */
    int32_t light_x;
    int32_t light_y;
    int32_t edge;
} renderer_t;

typedef struct {
    int32_t dx;            /**< Displacement in sample coordinates, Q8 */
    int32_t dy;
    int32_t split_x;       /**< Offset of the red and blue rays from green */
    int32_t split_y;
    uint32_t clarity;
    int32_t light;         /**< Signed mix with white or black, Q8 */
    uint32_t coverage;     /**< Coverage of the rounded panel, Q8 */
} edge_t;

/**********************
 *  STATIC PROTOTYPES
 **********************/

static void draw_row(const renderer_t * renderer, int32_t y, uint8_t * line);

/**********************
 *   GLOBAL FUNCTIONS
 **********************/

void lv_draw_sw_glass_render(const lv_draw_sw_glass_t * ctx)
{
    renderer_t renderer;
    renderer.ctx = ctx;
    renderer.unit = ONE / ctx->step;
    renderer.origin = renderer.unit / 2 - HALF;
    renderer.edge = ctx->glass->edge_width;
    if(!ctx->glass->refraction && !ctx->glass->highlight_opa && !ctx->detail && !ctx->glass->dispersion) {
        renderer.edge = 0;
    }
    int16_t angle = ctx->glass->light_angle % 360;
    renderer.light_x = lv_trigo_cos(angle) / (LV_TRIGO_SIN_MAX / ONE);
    renderer.light_y = lv_trigo_sin(angle) / (LV_TRIGO_SIN_MAX / ONE);

    for(int32_t y = ctx->area.y1; y <= ctx->area.y2; y++) {
        uint8_t * line = ctx->pixels + (y - ctx->area.y1) * ctx->stride;
        draw_row(&renderer, y, line);
    }
}

/**********************
 *   STATIC FUNCTIONS
 **********************/

/*Red and blue occupy separate 16-bit lanes. The weights sum to 256, so
 *the rounding bias cannot cause a carry into the other channel. */
static inline uint32_t mix_rgb(uint32_t a, uint32_t b, uint32_t weight)
{
    uint32_t inv = ONE - weight;
    uint32_t rb = (a & RB_MASK) * inv + (b & RB_MASK) * weight + 0x00800080U;
    uint32_t g = (a & 0xff00U) * inv + (b & 0xff00U) * weight + 0x8000U;
    return ((rb >> 8) & RB_MASK) | ((g >> 8) & 0xff00U);
}

static inline uint32_t light_color(uint32_t color, int32_t light)
{
    if(light == 0) return color;
    if(light > 0) return mix_rgb(color, 0xffffff, light);
    return mix_rgb(color, 0, -light);
}

static inline uint32_t interpolate(const lv_draw_sw_glass_t * ctx, int32_t u, int32_t v)
{
    u = LV_CLAMP(0, u, (ctx->cols - 1) * ONE);
    v = LV_CLAMP(0, v, (ctx->rows - 1) * ONE);
    int32_t x = u >> 8;
    int32_t y = v >> 8;
    const uint32_t * top = ctx->glass->buf + y * ctx->cols;
    const uint32_t * bottom = top;
    if(y + 1 < ctx->rows) bottom += ctx->cols;
    int32_t next = LV_MIN(x + 1, ctx->cols - 1);
    uint32_t a = mix_rgb(top[x], bottom[x], v & 255);
    uint32_t b = mix_rgb(top[next], bottom[next], v & 255);
    return mix_rgb(a, b, u & 255);
}

static inline uint32_t read_detail(const uint32_t * detail, int32_t i)
{
    return lv_draw_sw_glass_unpack(detail[i / 2] >> ((i & 1) * 16));
}

static uint32_t sample_rim(const lv_draw_sw_glass_t * ctx, int32_t u, int32_t v, uint32_t clarity)
{
    uint32_t color = interpolate(ctx, u, v);
    if(!clarity) return color;

    u = LV_CLAMP(0, u, (ctx->cols - 1) * ONE);
    v = LV_CLAMP(0, v, (ctx->rows - 1) * ONE);
    int32_t x = u >> 8;
    int32_t y = v >> 8;
    int32_t a = y * ctx->cols + x;
    int32_t b = a + (x + 1 < ctx->cols);
    int32_t step = y + 1 < ctx->rows ? ctx->cols : 0;
    const uint32_t * data = ctx->detail;
    uint32_t left = mix_rgb(read_detail(data, a), read_detail(data, a + step), v & 255);
    uint32_t right = mix_rgb(read_detail(data, b), read_detail(data, b + step), v & 255);
    return mix_rgb(color, mix_rgb(left, right, u & 255), clarity);
}

/*Only split rays inside the narrow bevel. The flat interior always
 *needs one color and can use the scanline path below. */
static uint32_t shade_rim(const lv_draw_sw_glass_t * ctx, int32_t u, int32_t v, const edge_t * edge)
{
    u += edge->dx;
    v += edge->dy;
    uint32_t color = sample_rim(ctx, u, v, edge->clarity);
    if(edge->split_x || edge->split_y) {
        uint32_t r = sample_rim(ctx, u + edge->split_x, v + edge->split_y, edge->clarity);
        uint32_t b = sample_rim(ctx, u - edge->split_x, v - edge->split_y, edge->clarity);
        color = (r & 0xff0000U) | (color & 0xff00U) | (b & 0xffU);
    }
    return light_color(color, edge->light);
}

static inline void write_rgb(uint8_t * p, uint32_t color)
{
    p[0] = color & 255;
    p[1] = (color >> 8) & 255;
    p[2] = (color >> 16) & 255;
}

/*A four-pixel tile has four fixed phases. Keep the two endpoints in
 *registers and leave the unused fourth byte of each pixel alone. */
static inline void write_xrgb_tile(uint8_t * dst, uint32_t a, uint32_t b)
{
    write_rgb(dst, mix_rgb(a, b, 32));
    write_rgb(dst + 4, mix_rgb(a, b, 96));
    write_rgb(dst + 8, mix_rgb(a, b, 160));
    write_rgb(dst + 12, mix_rgb(a, b, 224));
}

static inline void write_565(uint8_t * p, uint32_t color, bool swapped)
{
    uint32_t v = lv_draw_sw_glass_pack(color);
    p[swapped] = v & 255;
    p[!swapped] = v >> 8;
}

static inline void store(const lv_draw_sw_glass_t * ctx, uint8_t * p, uint32_t color, uint32_t coverage)
{
    if(ctx->pixel_size == 2) {
        if(coverage < ONE) {
            color = mix_rgb(lv_draw_sw_glass_read_565(p, ctx->swapped), color, coverage);
        }
        write_565(p, color, ctx->swapped);
        return;
    }

    /*Filter the backdrop's color, leaving its original coverage in place.
     *Do not write the unused byte of XRGB8888 either. */
    if(ctx->cf == LV_COLOR_FORMAT_ARGB8888_PREMULTIPLIED) {
        uint32_t a = p[3];
        uint32_t r = ((color >> 16) * a + 127) / 255;
        uint32_t g = (((color >> 8) & 255) * a + 127) / 255;
        uint32_t b = ((color & 255) * a + 127) / 255;
        color = (r << 16) | (g << 8) | b;
    }
    else if(ctx->cf == LV_COLOR_FORMAT_ARGB8888 && p[3] == 0) {
        return;
    }
    if(coverage < ONE) {
        uint32_t orig = (p[2] << 16) | (p[1] << 8) | p[0];
        color = mix_rgb(orig, color, coverage);
    }
    write_rgb(p, color);
}

/*Distance is measured from the pixel center, with four fractional bits.
 *An outward normal gives both the bend direction and the light response. */
static edge_t edge_effect(const renderer_t * renderer, int32_t distance, int32_t nx, int32_t ny)
{
    edge_t e = {0};
    e.coverage = ONE;
    if(distance < 8) e.coverage = (distance + 8) * 16;
    int32_t width = renderer->edge;
    if(!width || distance >= width * 16) return e;

    const lv_glass_dsc_t * glass = renderer->ctx->glass;
    int32_t t = ONE - LV_MAX(0, distance) * 16 / width;
    int32_t slope = (t * t + HALF) >> 8;
    int32_t bend = (glass->refraction * slope) / renderer->ctx->step;
    e.dx = -nx * (bend / ONE) - (nx * (bend % ONE)) / ONE;
    e.dy = -ny * (bend / ONE) - (ny * (bend % ONE)) / ONE;
    if(renderer->ctx->detail) e.clarity = (t * glass->edge_clarity + HALF) >> 8;
    if(glass->dispersion) {
        int32_t spread = glass->dispersion * slope / renderer->ctx->step;
        e.split_x = nx * spread / ONE;
        e.split_y = ny * spread / ONE;
    }

    /*A tight reflection sits on the lip. The broader part of the bevel
     *catches light on the facing edge and shades the opposite edge. */
    int32_t dot = (nx * renderer->light_x + ny * renderer->light_y) / ONE;
    dot = LV_CLAMP(-ONE, dot, ONE);
    int32_t lip = LV_CLAMP(0, ONE - (distance - 8) * 9, ONE);
    int32_t reflection = (lip * (HALF + dot / 2) + slope * dot / 4) / ONE;
    e.light = LV_CLAMP(-ONE, reflection, ONE) * glass->highlight_opa / 255;
    return e;
}

/*Return the length in sixteenths of a pixel from half-pixel offsets.
 *Scale large circles down before the 32-bit square root. */
static int64_t corner_length(uint32_t x, uint32_t y)
{
    uint32_t scale = 1;
    while(x > 5792 || y > 5792) {
        x >>= 1;
        y >>= 1;
        scale *= 2;
    }
    return (int64_t)lv_sqrt32((x * x + y * y) << 6) * scale;
}

static edge_t edge_at(const renderer_t * renderer, int32_t x, int32_t y)
{
    const lv_draw_sw_glass_t * ctx = renderer->ctx;
    const lv_area_t * panel = &ctx->panel;
    int32_t left = x - panel->x1;
    int32_t top = y - panel->y1;
    int32_t right = panel->x2 - x;
    int32_t bottom = panel->y2 - y;
    int32_t dx = LV_MIN(left, right);
    int32_t dy = LV_MIN(top, bottom);
    int32_t sx = left < right ? -1 : 1;
    int32_t sy = top < bottom ? -1 : 1;
    int32_t radius = ctx->radius;

    if(dx < radius && dy < radius) {
        int32_t ax = 2 * (radius - dx) - 1;
        int32_t ay = 2 * (radius - dy) - 1;
        int64_t length = corner_length(ax, ay);
        int64_t distance = (int64_t)radius * 16 - length;
        if(distance <= -8) {
            edge_t outside = {0};
            return outside;
        }
        if(distance >= renderer->edge * 16 && distance >= 8) return edge_effect(renderer, 4096, 0, 0);
        int32_t nx = (int32_t)(((int64_t)ax * 8 * ONE) / length);
        int32_t ny = (int32_t)(((int64_t)ay * 8 * ONE) / length);
        return edge_effect(renderer, (int32_t)distance, sx * nx, sy * ny);
    }

    if(dx < dy) return edge_effect(renderer, LV_MIN(dx, 255) * 16 + 8, sx * ONE, 0);
    return edge_effect(renderer, LV_MIN(dy, 255) * 16 + 8, 0, sy * ONE);
}

static void draw_edges(const renderer_t * renderer, int32_t y, uint8_t * line, int32_t first, int32_t last)
{
    const lv_draw_sw_glass_t * ctx = renderer->ctx;
    int32_t v = (y - ctx->area.y1) * renderer->unit + renderer->origin;
    for(int32_t x = first; x <= last; x++) {
        edge_t edge = edge_at(renderer, x, y);
        if(!edge.coverage) continue;
        int32_t u = (x - ctx->area.x1) * renderer->unit + renderer->origin;
        uint32_t c = shade_rim(ctx, u, v, &edge);
        uint8_t * p = line + (x - ctx->area.x1) * ctx->pixel_size;
        store(ctx, p, c, edge.coverage);
    }
}

/*Along a straight edge the normal stays constant. Interpolate vertically
 *once per sample column, then expand the span between adjacent samples. */
static void draw_span(const renderer_t * renderer, int32_t y, uint8_t * line, int32_t first, int32_t last,
                      const edge_t * edge)
{
    const lv_draw_sw_glass_t * ctx = renderer->ctx;
    int32_t v = (y - ctx->area.y1) * renderer->unit + renderer->origin;
    int32_t u = (first - ctx->area.x1) * renderer->unit + renderer->origin;
    uint8_t * dst = line + (first - ctx->area.x1) * ctx->pixel_size;
    v += edge->dy;
    v = LV_CLAMP(0, v, (ctx->rows - 1) * ONE);
    int32_t row = v >> 8;
    const uint32_t * top = ctx->glass->buf + row * ctx->cols;
    const uint32_t * bottom = top;
    if(row + 1 < ctx->rows) bottom += ctx->cols;
    uint32_t fy = v & 255;

    /*On the top and bottom edges all rays bend vertically. Reuse the
     *filter line for the shaded samples, then expand them like any row. */
    int32_t light = edge->light;
    if(edge->clarity || edge->split_y) {
        uint32_t * tmp = ctx->glass->buf + ctx->cols * ctx->rows;
        for(int32_t i = 0; i < ctx->cols; i++) {
            tmp[i] = shade_rim(ctx, i * ONE, (y - ctx->area.y1) * renderer->unit + renderer->origin, edge);
        }
        top = tmp;
        bottom = tmp;
        light = 0;
    }

    int32_t remaining = last - first + 1;
    int32_t col = u < 0 ? -1 : u >> 8;
    int32_t phase = u - col * ONE;
    int32_t index = LV_MAX(0, col);
    uint32_t a = light_color(mix_rgb(top[index], bottom[index], fy), light);

    while(remaining > 0) {
        col++;
        index = LV_MIN(col, ctx->cols - 1);
        uint32_t b = light_color(mix_rgb(top[index], bottom[index], fy), light);
        int32_t count = LV_MIN(remaining, ctx->step - ((phase * ctx->step) >> 8));
        if(ctx->cf == LV_COLOR_FORMAT_XRGB8888 && ctx->step == 4 && count == 4) {
            write_xrgb_tile(dst, a, b);
            dst += 16;
        }
        else {
            for(int32_t i = 0; i < count; i++) {
                uint32_t c = mix_rgb(a, b, phase);
                store(ctx, dst, c, ONE);
                dst += ctx->pixel_size;
                phase += renderer->unit;
            }
            phase -= ONE;
        }
        remaining -= count;
        a = b;
    }
}

static void draw_row(const renderer_t * renderer, int32_t y, uint8_t * line)
{
    const lv_draw_sw_glass_t * ctx = renderer->ctx;
    int32_t top = y - ctx->panel.y1;
    int32_t bottom = ctx->panel.y2 - y;
    int32_t dy = LV_MIN(top, bottom);
    int32_t inset = renderer->edge;
    if(dy < ctx->radius) inset = LV_MAX(inset, ctx->radius);

    /*The original panel defines the rim, even when the layer only contains
     *part of it. Clipping must not introduce a highlight at the cut. */
    int32_t first = LV_MAX(ctx->area.x1, ctx->panel.x1 + inset);
    int32_t last = LV_MIN(ctx->area.x2, ctx->panel.x2 - inset);
    if(first > last) {
        draw_edges(renderer, y, line, ctx->area.x1, ctx->area.x2);
        return;
    }
    draw_edges(renderer, y, line, ctx->area.x1, first - 1);
    edge_t edge = edge_effect(renderer, LV_MIN(dy, 255) * 16 + 8, 0, top < bottom ? -ONE : ONE);
    draw_span(renderer, y, line, first, last, &edge);
    draw_edges(renderer, y, line, last + 1, ctx->area.x2);
}

#endif /*LV_USE_DRAW_SW_GLASS*/
