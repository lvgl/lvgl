/**
 * @file lv_draw_sw_glass.c
 */

/*********************
 *      INCLUDES
 *********************/
#include "lv_draw_sw_glass_private.h"

#if LV_USE_DRAW_SW_GLASS

#include "../../misc/lv_area_private.h"

/*********************
 *      DEFINES
 *********************/
#define RECIPROCAL_ONE (1U << 24)

/**********************
 *      TYPEDEFS
 **********************/

typedef struct {
    uint32_t r;
    uint32_t g;
    uint32_t b;
    uint32_t a;
} channel_sum_t;

typedef struct {
    int32_t saturation;
    int32_t contrast;
    int32_t offset;
    int32_t tint;
    lv_color_t color;
} adjustment_t;

/**********************
 *  STATIC PROTOTYPES
 **********************/

static int32_t tile_size(int32_t radius, lv_blur_quality_t quality);
static bool is_supported(lv_color_format_t cf);
static void capture(const lv_draw_sw_glass_t * ctx);
static void capture_detail(const lv_draw_sw_glass_t * ctx, const adjustment_t * adj);
static void filter_image(const lv_draw_sw_glass_t * ctx, int32_t radius);
static void init_adjustment(adjustment_t * adj, const lv_glass_dsc_t * glass);
static void adjust_color(const lv_draw_sw_glass_t * ctx, const adjustment_t * adj);

/**********************
 *   GLOBAL FUNCTIONS
 **********************/

uint32_t lv_glass_buf_size(int32_t width, int32_t height, int32_t blur_radius, lv_blur_quality_t quality)
{
    LV_CHECK_ARG(width > 0, return 0);
    LV_CHECK_ARG(height > 0, return 0);
    LV_CHECK_ARG(blur_radius > 0, return 0);

    int32_t step = tile_size(blur_radius, quality);
    uint32_t cols = (width - 1) / step + 1;
    uint32_t rows = (height - 1) / step + 1;
    /*A filtered grid, a half-size detail grid and one shared line. */
    uint64_t samples = (uint64_t)cols * rows;
    uint64_t words = samples + (samples + 1) / 2 + LV_MAX(cols, rows);
    if(words > UINT32_MAX / sizeof(uint32_t)) return 0;
    return (uint32_t)words * sizeof(uint32_t);
}

void lv_draw_sw_glass(lv_layer_t * layer, const lv_area_t * clip_area, const lv_draw_blur_dsc_t * dsc,
                      const lv_area_t * coords)
{
    lv_draw_sw_glass_t ctx;
    ctx.glass = dsc->glass;
    ctx.cf = layer->draw_buf->header.cf;
    if(!is_supported(ctx.cf)) return;

    if(!lv_area_intersect(&ctx.area, coords, clip_area)) return;
    if(!lv_area_intersect(&ctx.area, &ctx.area, &layer->buf_area)) return;

    int32_t width = lv_area_get_width(&ctx.area);
    int32_t height = lv_area_get_height(&ctx.area);
    uint32_t bytes = lv_glass_buf_size(width, height, dsc->blur_radius, dsc->quality);
    if(!ctx.glass->buf || !bytes || bytes > ctx.glass->buf_size) {
        LV_LOG_WARN("Glass needs a scratch buffer of %" LV_PRIu32 " bytes", bytes);
        return;
    }

    ctx.step = tile_size(dsc->blur_radius, dsc->quality);
    ctx.cols = (width - 1) / ctx.step + 1;
    ctx.rows = (height - 1) / ctx.step + 1;
    ctx.detail = NULL;
    if(ctx.glass->edge_width && ctx.glass->edge_clarity && ctx.glass->tint_opa != LV_OPA_COVER) {
        ctx.detail = ctx.glass->buf + ctx.cols * ctx.rows + LV_MAX(ctx.cols, ctx.rows);
    }
    ctx.panel = *coords;
    int32_t short_side = LV_MIN(lv_area_get_width(coords), lv_area_get_height(coords));
    ctx.radius = LV_CLAMP(0, dsc->corner_radius, short_side / 2);
    ctx.stride = layer->draw_buf->header.stride;
    ctx.pixel_size = lv_color_format_get_size(ctx.cf);
    ctx.swapped = (ctx.cf == LV_COLOR_FORMAT_RGB565_SWAPPED) != LV_BIG_ENDIAN_SYSTEM;
    ctx.pixels = lv_draw_buf_goto_xy(layer->draw_buf, ctx.area.x1 - layer->buf_area.x1,
                                     ctx.area.y1 - layer->buf_area.y1);

    /*Finish reading before touching the target. Refraction can then sample in
     *either direction, including across a previously written scanline. */
    adjustment_t adj;
    init_adjustment(&adj, ctx.glass);
    capture(&ctx);
    if(ctx.detail) capture_detail(&ctx, &adj);
    filter_image(&ctx, dsc->blur_radius);
    adjust_color(&ctx, &adj);
    lv_draw_sw_glass_render(&ctx);
}

/**********************
 *   STATIC FUNCTIONS
 **********************/

static int32_t tile_size(int32_t radius, lv_blur_quality_t quality)
{
    if(quality == LV_BLUR_QUALITY_PRECISION) return 1;
    if(quality == LV_BLUR_QUALITY_SPEED) {
        if(radius >= 24) return 8;
        if(radius >= 12) return 4;
        if(radius >= 6) return 2;
    }
    if(radius >= 12) return 4;
    if(radius >= 8) return 2;
    return 1;
}

static bool is_supported(lv_color_format_t cf)
{
    switch(cf) {
        case LV_COLOR_FORMAT_RGB565:
            return LV_DRAW_SW_SUPPORT_RGB565;
        case LV_COLOR_FORMAT_RGB565_SWAPPED:
            return LV_DRAW_SW_SUPPORT_RGB565_SWAPPED;
        case LV_COLOR_FORMAT_RGB888:
            return LV_DRAW_SW_SUPPORT_RGB888;
        case LV_COLOR_FORMAT_XRGB8888:
            return LV_DRAW_SW_SUPPORT_XRGB8888;
        case LV_COLOR_FORMAT_ARGB8888:
            return LV_DRAW_SW_SUPPORT_ARGB8888;
        case LV_COLOR_FORMAT_ARGB8888_PREMULTIPLIED:
            return LV_DRAW_SW_SUPPORT_ARGB8888_PREMULTIPLIED;
        default:
            return false;
    }
}

static inline void add_sample(channel_sum_t * sum, uint32_t color)
{
    sum->r += (color >> 16) & 255;
    sum->g += (color >> 8) & 255;
    sum->b += color & 255;
    sum->a += color >> 24;
}

static inline void remove_sample(channel_sum_t * sum, uint32_t color)
{
    sum->r -= (color >> 16) & 255;
    sum->g -= (color >> 8) & 255;
    sum->b -= color & 255;
    sum->a -= color >> 24;
}

/*The sums are bounded by 255 * count. The largest product plus rounding
 *fits in 32 bits for the windows below. */
static inline uint32_t average(const channel_sum_t * sum, uint32_t reciprocal)
{
    uint32_t r = (sum->r * reciprocal + RECIPROCAL_ONE / 2) >> 24;
    uint32_t g = (sum->g * reciprocal + RECIPROCAL_ONE / 2) >> 24;
    uint32_t b = (sum->b * reciprocal + RECIPROCAL_ONE / 2) >> 24;
    uint32_t a = (sum->a * reciprocal + RECIPROCAL_ONE / 2) >> 24;
    return (a << 24) | (r << 16) | (g << 8) | b;
}

static inline uint32_t sample_tile(const lv_draw_sw_glass_t * ctx, const uint8_t * src, int32_t w, int32_t h)
{
    channel_sum_t sum = {0};
    uint32_t count = w * h;
    if(ctx->cf == LV_COLOR_FORMAT_XRGB8888 || ctx->cf == LV_COLOR_FORMAT_RGB888) {
        for(int32_t y = 0; y < h; y++) {
            const uint8_t * p = src + y * ctx->stride;
            for(int32_t x = 0; x < w; x++, p += ctx->pixel_size) {
                sum.b += p[0];
                sum.g += p[1];
                sum.r += p[2];
            }
        }
        sum.a = 255 * count;
    }
    else if(ctx->pixel_size == 2) {
        for(int32_t y = 0; y < h; y++) {
            const uint8_t * p = src + y * ctx->stride;
            for(int32_t x = 0; x < w; x++, p += 2) {
                add_sample(&sum, lv_draw_sw_glass_read_565(p, ctx->swapped));
            }
        }
        sum.a = 255 * count;
    }
    else {
        /*Weight straight colors by coverage before averaging. Hidden colors
         *in transparent pixels must not tint their opaque neighbors. */
        for(int32_t y = 0; y < h; y++) {
            const uint8_t * p = src + y * ctx->stride;
            for(int32_t x = 0; x < w; x++, p += 4) {
                uint32_t a = p[3];
                sum.a += a;
                if(a != 255 && ctx->cf == LV_COLOR_FORMAT_ARGB8888) {
                    sum.b += (p[0] * a + 127) / 255;
                    sum.g += (p[1] * a + 127) / 255;
                    sum.r += (p[2] * a + 127) / 255;
                }
                else {
                    sum.b += p[0];
                    sum.g += p[1];
                    sum.r += p[2];
                }
            }
        }
    }
    return average(&sum, (RECIPROCAL_ONE + count / 2) / count);
}

static void capture(const lv_draw_sw_glass_t * ctx)
{
    int32_t width = lv_area_get_width(&ctx->area);
    int32_t height = lv_area_get_height(&ctx->area);
    uint32_t * out = ctx->glass->buf;

    /*Use every source pixel, including incomplete tiles. Point decimation
     *makes a one-pixel line disappear as it scrolls between sample points. */
    for(int32_t y = 0; y < height; y += ctx->step) {
        int32_t h = LV_MIN(ctx->step, height - y);
        const uint8_t * line = ctx->pixels + y * ctx->stride;
        for(int32_t x = 0; x < width; x += ctx->step) {
            int32_t w = LV_MIN(ctx->step, width - x);
            *out++ = sample_tile(ctx, line + x * ctx->pixel_size, w, h);
        }
    }
}

/*Two sliding boxes approximate a tent filter. Each line is read in both
 *passes before its scratch storage is reused. Repeat the edge at the bounds. */
static void filter_line(const uint32_t * src, uint32_t * dst, int32_t n, int32_t src_step, int32_t dst_step,
                        int32_t radius)
{
    uint32_t window = 2 * radius + 1;
    uint32_t scale = (RECIPROCAL_ONE + window / 2) / window;
    channel_sum_t sum = {0};

    add_sample(&sum, src[0]);
    sum.r *= radius + 1;
    sum.g *= radius + 1;
    sum.b *= radius + 1;
    sum.a *= radius + 1;

    for(int32_t i = 1; i <= radius; i++) {
        add_sample(&sum, src[i * src_step]);
    }

    dst[0] = average(&sum, scale);
    for(int32_t i = 1; i < n; i++) {
        int32_t leaving = LV_MAX(0, i - radius - 1);
        int32_t entering = LV_MIN(n - 1, i + radius);
        remove_sample(&sum, src[leaving * src_step]);
        add_sample(&sum, src[entering * src_step]);
        dst[i * dst_step] = average(&sum, scale);
    }
}

static void filter_axis(uint32_t * pixels, uint32_t * tmp, int32_t lines, int32_t n, int32_t line_step,
                        int32_t pixel_step, int32_t radius)
{
    if(n == 1) return;
    radius = LV_MIN(n - 1, radius);
    for(int32_t i = 0; i < lines; i++) {
        uint32_t * p = pixels + i * line_step;
        filter_line(p, tmp, n, pixel_step, 1, radius);
        filter_line(tmp, p, n, 1, pixel_step, radius);
    }
}

static void filter_image(const lv_draw_sw_glass_t * ctx, int32_t radius)
{
    uint32_t * pixels = ctx->glass->buf;
    uint32_t * tmp = pixels + ctx->cols * ctx->rows;
    /*Match the spread of the ordinary blur at large radii. Bound the
     *window so a reciprocal rounded to 24 bits preserves constant colors. */
    int32_t r = LV_MIN(radius, 32767) * 7;
    r = LV_MAX(1, (r + 8 * ctx->step) / (16 * ctx->step));
    filter_axis(pixels, tmp, ctx->rows, ctx->cols, ctx->cols, 1, r);
    filter_axis(pixels, tmp, ctx->cols, ctx->rows, 1, ctx->cols, r);
}

static inline uint32_t adjust_channel(const adjustment_t * adj, int32_t v, int32_t luma, int32_t tint)
{
    v = (luma * 256 + (v - luma) * adj->saturation + 128) / 256;
    v = (v * adj->contrast + adj->offset + 128) / 256;
    v = LV_CLAMP(0, v, 255);
    return (v * (256 - adj->tint) + tint * adj->tint + 128) >> 8;
}

static void init_adjustment(adjustment_t * adj, const lv_glass_dsc_t * glass)
{
    adj->saturation = (100 + LV_CLAMP(-100, glass->saturation, 100)) * 256 / 100;
    adj->contrast = (100 + LV_CLAMP(-100, glass->contrast, 100)) * 256 / 100;
    adj->offset = (256 - adj->contrast) * 128 + LV_CLAMP(-100, glass->brightness, 100) * 255 * 256 / 100;
    adj->tint = glass->tint_opa + (glass->tint_opa >> 7);
    adj->color = glass->tint_color;
}

static inline uint32_t adjust_sample(const adjustment_t * adj, uint32_t v)
{
    int32_t r = (v >> 16) & 255;
    int32_t g = (v >> 8) & 255;
    int32_t b = v & 255;
    int32_t a = v >> 24;
    if(a > 0 && a < 255) {
        r = (r * 255 + a / 2) / a;
        g = (g * 255 + a / 2) / a;
        b = (b * 255 + a / 2) / a;
    }

    int32_t luma = (54 * r + 183 * g + 19 * b + 128) >> 8;
    r = adjust_channel(adj, r, luma, adj->color.red);
    g = adjust_channel(adj, g, luma, adj->color.green);
    b = adjust_channel(adj, b, luma, adj->color.blue);
    return (r << 16) | (g << 8) | b;
}

/*Apply color adjustments once per sample, before full-resolution interpolation. */
static void adjust_color(const lv_draw_sw_glass_t * ctx, const adjustment_t * adj)
{
    const lv_glass_dsc_t * glass = ctx->glass;
    bool has_alpha = ctx->cf == LV_COLOR_FORMAT_ARGB8888 || ctx->cf == LV_COLOR_FORMAT_ARGB8888_PREMULTIPLIED;
    if(!has_alpha && !glass->saturation && !glass->contrast && !glass->brightness && !glass->tint_opa) return;

    for(int32_t i = 0; i < ctx->cols * ctx->rows; i++) {
        glass->buf[i] = adjust_sample(adj, glass->buf[i]);
    }
}

/*Keep the unblurred color at half the storage cost. Use explicit shifts
 *instead of aliasing the caller's array of words. */
static void capture_detail(const lv_draw_sw_glass_t * ctx, const adjustment_t * adj)
{
    const uint32_t * src = ctx->glass->buf;
    int32_t count = ctx->cols * ctx->rows;
    for(int32_t i = 0; i < count; i += 2) {
        uint32_t pair = lv_draw_sw_glass_pack(adjust_sample(adj, src[i]));
        if(i + 1 < count) pair |= lv_draw_sw_glass_pack(adjust_sample(adj, src[i + 1])) << 16;
        ctx->detail[i / 2] = pair;
    }
}

#endif /*LV_USE_DRAW_SW_GLASS*/
