/**
 * @file lv_vg_lite_utils.h
 *
 */

#ifndef LV_VG_LITE_UTILS_H
#define LV_VG_LITE_UTILS_H

#ifdef __cplusplus
extern "C" {
#endif

/*********************
 *      INCLUDES
 *********************/

#include "../../lvgl_public.h"

#if LV_USE_DRAW_VG_LITE

#if LV_USE_VG_LITE_THORVG
#include "../../debugging/vg_lite_tvg/vg_lite.h"
#else
#if LV_USE_VG_LITE_DRIVER
#include "../../libs/vg_lite_driver/inc/vg_lite.h"
#else
#include <vg_lite.h>
#endif
#endif

/*********************
 *      DEFINES
 *********************/

#if LV_VG_LITE_USE_ASSERT
#define LV_VG_LITE_ASSERT(expr) LV_ASSERT(expr)
#else
#define LV_VG_LITE_ASSERT(expr)
#endif

#define LV_VG_LITE_CHECK_ERROR(expr, dump_param)              \
    do {                                                      \
        if(lv_vg_lite_is_dump_param_enabled()) {              \
            LV_LOG_USER("Call '" #expr "', Parameter:");      \
            dump_param;                                       \
        }                                                     \
        vg_lite_error_t error = expr;                         \
        if (error != VG_LITE_SUCCESS) {                       \
            LV_LOG_ERROR("Execute '" #expr "' error: %d", (int)error);  \
            lv_vg_lite_error_dump_info(error);                \
            dump_param;                                       \
            LV_VG_LITE_ASSERT(false);                         \
        }                                                     \
    } while (0)

#define LV_VG_LITE_ASSERT_PATH(path) LV_VG_LITE_ASSERT(lv_vg_lite_path_check(path))
#define LV_VG_LITE_ASSERT_SRC_BUFFER(buffer) LV_VG_LITE_ASSERT(lv_vg_lite_buffer_check(buffer, true))
#define LV_VG_LITE_ASSERT_DEST_BUFFER(buffer) LV_VG_LITE_ASSERT(lv_vg_lite_buffer_check(buffer, false))
#define LV_VG_LITE_ASSERT_MATRIX(matrix) LV_VG_LITE_ASSERT(lv_vg_lite_matrix_check(matrix))

#define LV_VG_LITE_ALIGN(number, align_bytes) \
    (((number) + ((align_bytes)-1)) & ~((align_bytes)-1))

#define LV_VG_LITE_IS_ALIGNED(num, align) (((uintptr_t)(num) & ((align)-1)) == 0)

#define LV_VG_LITE_IS_INDEX_FMT(fmt) \
    ((fmt) == VG_LITE_INDEX_1        \
     || (fmt) == VG_LITE_INDEX_2  \
     || (fmt) == VG_LITE_INDEX_4  \
     || (fmt) == VG_LITE_INDEX_8)

/**********************
 *      TYPEDEFS
 **********************/

struct _lv_draw_vg_lite_unit_t;

/**********************
 * GLOBAL PROTOTYPES
 **********************/

/* Print info */

void lv_vg_lite_dump_info(void);

void lv_vg_lite_error_dump_info(vg_lite_error_t error);

const char * lv_vg_lite_error_string(vg_lite_error_t error);

const char * lv_vg_lite_feature_string(vg_lite_feature_t feature);

const char * lv_vg_lite_buffer_format_string(vg_lite_buffer_format_t format);

const char * lv_vg_lite_vlc_op_string(uint8_t vlc_op);

void lv_vg_lite_path_dump_info(const vg_lite_path_t * path);

void lv_vg_lite_stroke_dump_info(const vg_lite_stroke_t * stroke);

void lv_vg_lite_buffer_dump_info(const vg_lite_buffer_t * buffer);

void lv_vg_lite_matrix_dump_info(const vg_lite_matrix_t * matrix);

void lv_vg_lite_color_dump_info(const vg_lite_color_t color);

bool lv_vg_lite_is_dest_cf_supported(lv_color_format_t cf);

bool lv_vg_lite_is_src_cf_supported(lv_color_format_t cf);

/* Converter */

vg_lite_buffer_format_t lv_vg_lite_vg_fmt(lv_color_format_t cf);

uint32_t lv_vg_lite_width_to_stride(uint32_t w, vg_lite_buffer_format_t color_format);

void lv_vg_lite_buffer_init(
    vg_lite_buffer_t * buffer,
    const void * ptr,
    int32_t width,
    int32_t height,
    uint32_t stride,
    vg_lite_buffer_format_t format,
    bool tiled);

void lv_vg_lite_buffer_from_draw_buf(vg_lite_buffer_t * buffer, const lv_draw_buf_t * draw_buf);

void lv_vg_lite_image_matrix(vg_lite_matrix_t * matrix, int32_t x, int32_t y, const lv_draw_image_dsc_t * dsc);

/**
 * Set up an image's opacity and recolor: switch the buffer to VG_LITE_MULTIPLY_IMAGE_MODE if needed.
 * The color has to be passed straight or premultiplied depending on whether the GPU premultiplies its product
 * with the image, which the driver decides by the blend mode (and the image format, the chip), see
 * lv_vg_lite_gpu_premultiplies_image_color(). So the color can only be made for a given blend mode and draw call.
 * @param buffer    the image
 * @param dsc       the image descriptor
 * @param blend     the blend mode the image will be drawn with
 * @param pattern   true if the image will be drawn with vg_lite_draw_pattern(), false for vg_lite_blit*()
 * @return          the color to multiply the image with
 */
vg_lite_color_t lv_vg_lite_image_recolor(vg_lite_buffer_t * buffer, const lv_draw_image_dsc_t * dsc,
                                         vg_lite_blend_t blend, bool pattern);

bool lv_vg_lite_buffer_open_image(vg_lite_buffer_t * buffer, lv_image_decoder_dsc_t * decoder_dsc, const void * src,
                                  bool no_cache, bool premultiply);

void lv_vg_lite_image_dsc_init(struct _lv_draw_vg_lite_unit_t * unit);

void lv_vg_lite_image_dsc_deinit(struct _lv_draw_vg_lite_unit_t * unit);

vg_lite_blend_t lv_vg_lite_blend_mode(lv_blend_mode_t blend_mode, bool has_pre_mul);

uint32_t lv_vg_lite_get_palette_size(vg_lite_buffer_format_t format);

vg_lite_color_t lv_vg_lite_color(lv_color_t color, lv_opa_t opa, bool pre_mul);

/**
 * Read the properties of the GPU that the helpers below depend on. Call it once, after the GPU is initialized.
 */
void lv_vg_lite_utils_init(void);

/**
 * Whether the driver makes the GPU premultiply the product of the color and an image drawn in
 * VG_LITE_MULTIPLY_IMAGE_MODE. If it does, the color must be passed straight, otherwise premultiplied.
 * Describes vg_lite_blit() and vg_lite_blit_rect() with source and target buffers not flagged as premultiplied
 * (`vg_lite_buffer_t::premultiplied`), as LVGL uses them without hardware premultiplication.
 * vg_lite_draw_pattern() behaves the same, except that on GC255 it lacks the driver's exception for alpha-only
 * images.
 * @param format    the image's format
 * @param blend     the blend mode the image is drawn with
 * @param pattern   true if the image is drawn with vg_lite_draw_pattern(), false for vg_lite_blit*()
 * @return          true for the *_LVGL and OPENVG_* blend modes, and for alpha-only (A4, A8) images with
 *                  VG_LITE_BLEND_SRC_OVER ... VG_LITE_BLEND_SUBTRACT, except when blitted on GC255
 */
bool lv_vg_lite_gpu_premultiplies_image_color(vg_lite_buffer_format_t format, vg_lite_blend_t blend, bool pattern);

/**
 * Whether the GPU premultiplies in hardware (GC355, GC555). If it does, every buffer is flagged as straight or
 * premultiplied, the blend modes are OpenVG's and colors are passed straight: the GPU premultiplies straight
 * sources and destinations, and divides the result when it writes a straight buffer, so it can draw into
 * straight-alpha buffers (ARGB8888, ARGB1555, ARGB4444, ARGB2222, ARGB8565) too. Without it (GC255) every buffer
 * holds premultiplied pixels and colors are passed premultiplied: straight-alpha targets are left to the
 * software renderer.
 * @return          true if the GPU premultiplies in hardware
 */
bool lv_vg_lite_hw_premultiply(void);

/**
 * Convert a blend mode to the one to pass to the GPU: its OpenVG equivalent with hardware premultiplication,
 * which honours the buffers' premultiplied flags. All draw functions below do it.
 * @param blend     a VG_LITE_BLEND_* mode
 * @return          the mode to pass to the driver
 */
vg_lite_blend_t lv_vg_lite_hw_blend(vg_lite_blend_t blend);

/**
 * Convert a color to a paint color for paths, strokes and gradients: straight with hardware
 * premultiplication, premultiplied otherwise.
 * @param color     the color
 * @param opa       its opacity
 * @return          the paint color
 */
vg_lite_color_t lv_vg_lite_paint_color(lv_color_t color, lv_opa_t opa);

/**
 * Premultiply a VG-Lite color
 * @param color     a straight color
 * @return          the premultiplied color
 */
vg_lite_color_t lv_vg_lite_color_premultiply(vg_lite_color_t color);

void lv_vg_lite_rect(vg_lite_rectangle_t * rect, const lv_area_t * area);

static inline void lv_vg_lite_matrix(vg_lite_matrix_t * dest, const lv_matrix_t * src)
{
    *(lv_matrix_t *)dest = *src;
}

/* Param checker */

bool lv_vg_lite_buffer_check(const vg_lite_buffer_t * buffer, bool is_src);

bool lv_vg_lite_path_check(const vg_lite_path_t * path);

bool lv_vg_lite_matrix_check(const vg_lite_matrix_t * matrix);

/* Wrapper */

bool lv_vg_lite_support_blend_normal(void);

void lv_vg_lite_matrix_multiply(vg_lite_matrix_t * matrix, const vg_lite_matrix_t * mult);

bool lv_vg_lite_matrix_inverse(vg_lite_matrix_t * result, const vg_lite_matrix_t * matrix);

lv_point_precise_t lv_vg_lite_matrix_transform_point(const vg_lite_matrix_t * matrix, const lv_point_precise_t * point);

/**
 * Transform an area with a matrix and return the bounding box of the result.
 * Perspective matrices are supported.
 * @param dest   pointer to the transformed (bounding) area
 * @param matrix pointer to the matrix
 * @param src    pointer to the area to transform
 * @return true: the transformed area is valid; false: the area can not be transformed
 *         (a corner is on or behind the vanishing line)
 */
bool lv_vg_lite_matrix_transform_area(lv_area_t * dest, const vg_lite_matrix_t * matrix, const lv_area_t * src);

/**
 * Check if the fractional part of a float is near 0.5 (pixel boundary).
 *
 * The threshold 0.1 means: frac in [0.4, 0.6] is considered "near half".
 * Values like 0.25 and 0.75 (frac distance to 0.5 = 0.25) are safe.
 */
static inline bool lv_vg_lite_float_frac_near_half(float v)
{
    float frac = v - (float)(int32_t)v;
    if(frac < 0.0f) frac += 1.0f;
    return (frac > 0.4f) && (frac < 0.6f);
}

static inline bool lv_vg_lite_matrix_has_transform(const vg_lite_matrix_t * matrix)
{
    /**
     * When the rotation angle is 0 or 180 degrees and
     * the translation does not land on a pixel boundary (x.5),
     * it is considered that there is no transformation.
     */
    if(!((matrix->m[0][0] == 1.0f || matrix->m[0][0] == -1.0f) &&
         matrix->m[0][1] == 0.0f &&
         matrix->m[1][0] == 0.0f &&
         (matrix->m[1][1] == 1.0f || matrix->m[1][1] == -1.0f) &&
         matrix->m[2][0] == 0.0f &&
         matrix->m[2][1] == 0.0f &&
         matrix->m[2][2] == 1.0f)) {
        return true;
    }

    /**
     * When using VG_LITE_FILTER_POINT, the GPU samples at pixel centers.
     * The initial sample coordinate c_step = 0.5 * step + translate.
     * If the fractional part of translate is exactly 0.5, the sample
     * lands on a pixel boundary where hardware rounding is ambiguous.
     * Use a threshold around 0.5 to catch this case and force bilinear
     * filtering for correct results.
     */
    if(lv_vg_lite_float_frac_near_half(matrix->m[0][2]) ||
       lv_vg_lite_float_frac_near_half(matrix->m[1][2])) {
        return true;
    }

    return false;
}

static inline vg_lite_filter_t lv_vg_lite_matrix_get_filter(const vg_lite_matrix_t * matrix)
{
    return lv_vg_lite_matrix_has_transform(matrix) ? VG_LITE_FILTER_BI_LINEAR : VG_LITE_FILTER_POINT;
}

/**
 * Check if the matrix has a perspective (non-affine) part.
 * @param matrix pointer to the matrix
 * @return true: the matrix is not affine, the transformed points need perspective division
 */
static inline bool lv_vg_lite_matrix_has_perspective(const vg_lite_matrix_t * matrix)
{
    return !(matrix->m[2][0] == 0.0f
             && matrix->m[2][1] == 0.0f
             && matrix->m[2][2] == 1.0f);
}

void lv_vg_lite_set_scissor_area(struct _lv_draw_vg_lite_unit_t * u, const lv_area_t * area);

void lv_vg_lite_disable_scissor(void);

void lv_vg_lite_flush(struct _lv_draw_vg_lite_unit_t * u);

/**
 * Wait until the GPU has finished everything submitted so far, then invalidate the CPU cache of what it wrote
 * (see lv_vg_lite_add_written_area())
 * @param u     pointer to the VG-Lite draw unit
 */
void lv_vg_lite_finish(struct _lv_draw_vg_lite_unit_t * u);

/**
 * Remember the part of a layer that a GPU draw clipped to `clip_area` can write, so lv_vg_lite_finish() invalidates
 * the CPU cache of it. Nothing to do if the draw buffer has no `invalidate_cache_cb`.
 * @param u          pointer to the VG-Lite draw unit
 * @param layer      the layer drawn on
 * @param clip_area  the clip area of the draw (absolute coordinates)
 */
void lv_vg_lite_add_written_area(struct _lv_draw_vg_lite_unit_t * u, const lv_layer_t * layer,
                                 const lv_area_t * clip_area);

void lv_vg_lite_set_dump_param_enable(bool enable);

bool lv_vg_lite_is_dump_param_enabled(void);

static inline void lv_vg_lite_draw(vg_lite_buffer_t * target,
                                   vg_lite_path_t * path,
                                   vg_lite_fill_t fill_rule,
                                   vg_lite_matrix_t * matrix,
                                   vg_lite_blend_t blend,
                                   vg_lite_color_t color)
{
    LV_VG_LITE_ASSERT_DEST_BUFFER(target);
    LV_VG_LITE_ASSERT_PATH(path);
    LV_VG_LITE_ASSERT_MATRIX(matrix);

    LV_PROFILER_DRAW_BEGIN_TAG("vg_lite_draw");
    LV_VG_LITE_CHECK_ERROR(vg_lite_draw(
                               target,
                               path,
                               fill_rule,
                               matrix,
                               lv_vg_lite_hw_blend(blend),
                               color),
                           /* Dump parameters */
    {
        lv_vg_lite_buffer_dump_info(target);
        lv_vg_lite_path_dump_info(path);
        LV_LOG_USER("fill_rule: 0x%X,", (int)fill_rule);
        lv_vg_lite_matrix_dump_info(matrix);
        LV_LOG_USER("blend: 0x%X,", (int)lv_vg_lite_hw_blend(blend));
        lv_vg_lite_color_dump_info(color);
    });
    LV_PROFILER_DRAW_END_TAG("vg_lite_draw");
}

static inline void lv_vg_lite_draw_pattern(vg_lite_buffer_t * target,
                                           vg_lite_path_t * path,
                                           vg_lite_fill_t fill_rule,
                                           vg_lite_matrix_t * path_matrix,
                                           vg_lite_buffer_t * pattern_image,
                                           vg_lite_matrix_t * pattern_matrix,
                                           vg_lite_blend_t blend,
                                           vg_lite_pattern_mode_t pattern_mode,
                                           vg_lite_color_t pattern_color,
                                           vg_lite_color_t color,
                                           vg_lite_filter_t filter)
{
    LV_VG_LITE_ASSERT_DEST_BUFFER(target);
    LV_VG_LITE_ASSERT_PATH(path);
    LV_VG_LITE_ASSERT_MATRIX(path_matrix);
    LV_VG_LITE_ASSERT_SRC_BUFFER(pattern_image);
    LV_VG_LITE_ASSERT_MATRIX(pattern_matrix);

    LV_PROFILER_DRAW_BEGIN_TAG("vg_lite_draw_pattern");
    LV_VG_LITE_CHECK_ERROR(vg_lite_draw_pattern(
                               target,
                               path,
                               fill_rule,
                               path_matrix,
                               pattern_image,
                               pattern_matrix,
                               lv_vg_lite_hw_blend(blend),
                               pattern_mode,
                               pattern_color,
                               color,
                               filter),
                           /* Dump parameters */
    {
        lv_vg_lite_buffer_dump_info(target);
        lv_vg_lite_path_dump_info(path);
        LV_LOG_USER("fill_rule: 0x%X,", (int)fill_rule);
        lv_vg_lite_matrix_dump_info(path_matrix);
        lv_vg_lite_buffer_dump_info(pattern_image);
        lv_vg_lite_matrix_dump_info(pattern_matrix);
        LV_LOG_USER("blend: 0x%X,", (int)lv_vg_lite_hw_blend(blend));
        LV_LOG_USER("pattern_mode: 0x%X,", (int)pattern_mode);
        lv_vg_lite_color_dump_info(pattern_color);
        lv_vg_lite_color_dump_info(color);
        LV_LOG_USER("filter: 0x%X,", (int)filter);
    });
    LV_PROFILER_DRAW_END_TAG("vg_lite_draw_pattern");
}

static inline void lv_vg_lite_blit_rect(vg_lite_buffer_t * target,
                                        vg_lite_buffer_t * source,
                                        vg_lite_rectangle_t * rect,
                                        vg_lite_matrix_t * matrix,
                                        vg_lite_blend_t blend,
                                        vg_lite_color_t color,
                                        vg_lite_filter_t filter)
{
    LV_VG_LITE_ASSERT_DEST_BUFFER(target);
    LV_VG_LITE_ASSERT_SRC_BUFFER(source);
    LV_VG_LITE_ASSERT_MATRIX(matrix);

    LV_PROFILER_DRAW_BEGIN_TAG("vg_lite_blit_rect");
    LV_VG_LITE_CHECK_ERROR(vg_lite_blit_rect(
                               target,
                               source,
                               rect,
                               matrix,
                               lv_vg_lite_hw_blend(blend),
                               color,
                               filter),
                           /* Dump parameters */
    {
        lv_vg_lite_buffer_dump_info(target);
        lv_vg_lite_buffer_dump_info(source);
        LV_LOG_USER("rect: X%d Y%d W%d H%d",
                    (int)rect->x, (int)rect->y, (int)rect->width, (int)rect->height);
        lv_vg_lite_matrix_dump_info(matrix);
        LV_LOG_USER("blend: 0x%X", (int)lv_vg_lite_hw_blend(blend));
        lv_vg_lite_color_dump_info(color);
        LV_LOG_USER("filter: 0x%X", (int)filter);
    });
    LV_PROFILER_DRAW_END_TAG("vg_lite_blit_rect");
}

static inline void lv_vg_lite_blit(vg_lite_buffer_t * target,
                                   vg_lite_buffer_t * source,
                                   vg_lite_matrix_t * matrix,
                                   vg_lite_blend_t blend,
                                   vg_lite_color_t color,
                                   vg_lite_filter_t filter)
{
    LV_VG_LITE_ASSERT_DEST_BUFFER(target);
    LV_VG_LITE_ASSERT_SRC_BUFFER(source);
    LV_VG_LITE_ASSERT_MATRIX(matrix);

    LV_PROFILER_DRAW_BEGIN_TAG("vg_lite_blit");
    LV_VG_LITE_CHECK_ERROR(vg_lite_blit(
                               target,
                               source,
                               matrix,
                               lv_vg_lite_hw_blend(blend),
                               color,
                               filter),
                           /* Dump parameters */
    {
        lv_vg_lite_buffer_dump_info(target);
        lv_vg_lite_buffer_dump_info(source);
        lv_vg_lite_matrix_dump_info(matrix);
        LV_LOG_USER("blend: 0x%X", (int)lv_vg_lite_hw_blend(blend));
        lv_vg_lite_color_dump_info(color);
        LV_LOG_USER("filter: 0x%X", (int)filter);
    });
    LV_PROFILER_DRAW_END_TAG("vg_lite_blit");
}


void lv_vg_lite_set_color_key(const lv_image_colorkey_t * colorkey);

/**
 * Fill an area of the target with a color, without blending
 * @param target    the target buffer
 * @param area      the area to fill
 * @param color     a paint color, see lv_vg_lite_paint_color()
 */
static inline void lv_vg_lite_clear(vg_lite_buffer_t * target, const lv_area_t * area, vg_lite_color_t color)
{
    /* The color is written as it is: a straight paint color must be premultiplied for a premultiplied target */
    if(target->premultiplied) {
        color = lv_vg_lite_color_premultiply(color);
    }

    vg_lite_rectangle_t rect;
    lv_vg_lite_rect(&rect, area);
    LV_PROFILER_DRAW_BEGIN_TAG("vg_lite_clear");
    LV_VG_LITE_CHECK_ERROR(vg_lite_clear(target, &rect, color), {
        lv_vg_lite_buffer_dump_info(target);
        LV_LOG_USER("rect: X%d Y%d W%d H%d", rect.x, rect.y, rect.width, rect.height);
        lv_vg_lite_color_dump_info(color);
    });
    LV_PROFILER_DRAW_END_TAG("vg_lite_clear");
}

/**********************
 *      MACROS
 **********************/

#endif /*LV_USE_DRAW_VG_LITE*/

#ifdef __cplusplus
} /*extern "C"*/
#endif

#endif /*LV_VG_LITE_UTILS_H*/
