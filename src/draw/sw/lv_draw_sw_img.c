/**
 * @file lv_draw_sw_img.c
 *
 */

/*********************
 *      INCLUDES
 *********************/
#include "../../misc/lv_area_private.h"
#include "blend/lv_draw_sw_blend_private.h"
#include "../../image/lv_image_decoder_private.h"
#include "../lv_draw_image_private.h"
#include "../lv_draw_private.h"
#include "lv_draw_sw.h"
#include "lv_draw_sw_private.h"
#if LV_USE_DRAW_SW

#include "../../display/lv_display_private.h"
#include "../../core/lv_refr_private.h"
#include "../../core/lv_global.h"

#if LV_USE_DRAW_SW_ASM == LV_DRAW_SW_ASM_HELIUM
    #include "arm2d/lv_draw_sw_helium.h"
#endif

/*********************
 *      DEFINES
 *********************/

#ifndef LV_DRAW_SW_IMAGE
    #define LV_DRAW_SW_IMAGE(...)   LV_RESULT_INVALID
#endif

#ifndef LV_DRAW_SW_RGB565_RECOLOR
    #define LV_DRAW_SW_RGB565_RECOLOR(...)  LV_RESULT_INVALID
#endif

#ifndef LV_DRAW_SW_RGB565_SWAPPED_RECOLOR
    #define LV_DRAW_SW_RGB565_SWAPPED_RECOLOR(...)  LV_RESULT_INVALID
#endif

#ifndef LV_DRAW_SW_RGB888_RECOLOR
    #define LV_DRAW_SW_RGB888_RECOLOR(...)  LV_RESULT_INVALID
#endif

#ifndef LV_DRAW_SW_ARGB8888_PREMULTIPLIED_RECOLOR
    #define LV_DRAW_SW_ARGB8888_PREMULTIPLIED_RECOLOR(...)  LV_RESULT_INVALID
#endif

/**********************
 *      TYPEDEFS
 **********************/

/**********************
 *  STATIC PROTOTYPES
 **********************/

static uint32_t max_buf_size(const lv_layer_t * layer);


#if LV_DRAW_SW_COMPLEX
static void radius_only(lv_layer_t * layer, const lv_draw_image_dsc_t * draw_dsc,
                        const lv_image_decoder_dsc_t * decoder_dsc, const uint8_t * src_buf,
                        const lv_area_t * img_coords, const lv_area_t * clipped_img_area);
#endif /*LV_DRAW_SW_COMPLEX*/

static void recolor_only(lv_layer_t * layer, const lv_draw_image_dsc_t * draw_dsc,
                         const lv_image_decoder_dsc_t * decoder_dsc, const uint8_t * src_buf,
                         const lv_area_t * img_coords, const lv_area_t * clipped_img_area);

static void transform_and_recolor(lv_layer_t * layer, const lv_draw_image_dsc_t * draw_dsc,
                                  const lv_image_decoder_dsc_t * decoder_dsc, const uint8_t * src_buf,
                                  lv_draw_image_sup_t * sup,
                                  const lv_area_t * img_coords, const lv_area_t * clipped_img_area);

static void recolor(lv_area_t relative_area, uint8_t * src_buf, uint8_t * dest_buf, int32_t src_stride,
                    lv_color_format_t cf, const lv_draw_image_dsc_t * draw_dsc);

static void colorkey_and_recolor(lv_area_t relative_area, uint8_t * src_buf, uint8_t * dest_buf, int32_t src_stride,
                                 lv_color_format_t cf, const lv_draw_image_dsc_t * draw_dsc, lv_draw_sw_blend_dsc_t * blend_dsc);

static bool apply_mask(const lv_draw_image_dsc_t * draw_dsc);

/**********************
 *  STATIC VARIABLES
 **********************/
#define _draw_info LV_GLOBAL_DEFAULT()->draw_info

/**********************
 *      MACROS
 **********************/

/**********************
 *   GLOBAL FUNCTIONS
 **********************/

void lv_draw_sw_layer(lv_layer_t * layer, const lv_area_t * clip_area, const lv_draw_image_dsc_t * draw_dsc,
                      const lv_area_t * coords)
{
    lv_layer_t * layer_to_draw = (lv_layer_t *)draw_dsc->src;

    /*It can happen that nothing was draw on a layer and therefore its buffer is not allocated.
     *In this case just return. */
    if(layer_to_draw->draw_buf == NULL) return;

    if(draw_dsc->bitmap_mask_src) {
        bool visible = apply_mask(draw_dsc);
        if(!visible) return;
    }

    /*The source should be a draw_buf, not a layer*/
    lv_draw_image_dsc_t new_draw_dsc = *draw_dsc;
    new_draw_dsc.src = layer_to_draw->draw_buf;

    lv_draw_sw_image(layer, clip_area, &new_draw_dsc, coords);

#if LV_USE_LAYER_DEBUG
    lv_area_t area_rot;
    lv_draw_image_get_transformed_area(&area_rot, draw_dsc, coords);
    if(!lv_area_is_on(&area_rot, clip_area)) return;

    {
        lv_draw_fill_dsc_t fill_dsc;
        lv_draw_fill_dsc_init(&fill_dsc);
        fill_dsc.color = lv_color_hex(layer_to_draw->color_format == LV_COLOR_FORMAT_ARGB8888 ? 0xff0000 : 0x00ff00);
        fill_dsc.opa = LV_OPA_20;
        lv_draw_sw_fill(layer, clip_area, &fill_dsc, &area_rot);

        lv_draw_border_dsc_t border_dsc;
        lv_draw_border_dsc_init(&border_dsc);
        border_dsc.color = fill_dsc.color;
        border_dsc.opa = LV_OPA_60;
        border_dsc.width = 2;
        lv_draw_sw_border(layer, clip_area, &border_dsc, &area_rot);
    }
#endif
}

void lv_draw_sw_image(lv_layer_t * layer, const lv_area_t * clip_area, const lv_draw_image_dsc_t * draw_dsc,
                      const lv_area_t * coords)
{
    if(!draw_dsc->tile) {
        lv_draw_image_normal_helper(layer, clip_area, draw_dsc, coords, lv_draw_sw_image_core, NULL, NULL);
    }
    else {
        lv_draw_image_tiled_helper(layer, clip_area, draw_dsc, coords, lv_draw_sw_image_core, NULL, NULL);
    }
}

/**********************
 *   STATIC FUNCTIONS
 **********************/

void lv_draw_sw_image_core(lv_layer_t * layer, const lv_draw_image_dsc_t * draw_dsc,
                           const lv_image_decoder_dsc_t * decoder_dsc, lv_draw_image_sup_t * sup,
                           const lv_area_t * img_coords, const lv_area_t * clipped_img_area, void * user_data)
{
    LV_UNUSED(user_data);
    bool transformed = draw_dsc->rotation != 0 || draw_dsc->scale_x != LV_SCALE_NONE ||
                       draw_dsc->scale_y != LV_SCALE_NONE ? true : false;

    bool radius = draw_dsc->clip_radius > 0;

    lv_draw_buf_t * decoded = (lv_draw_buf_t *)decoder_dsc->decoded;
    lv_draw_buf_mapping_t mapping;
    if(lv_draw_buf_map(decoded, NULL, LV_DRAW_BUF_ACCESS_READ, &mapping) != LV_RESULT_OK) {
        LV_LOG_WARN("Couldn't map the image");
        return;
    }
    const uint8_t * src_buf = mapping.data;
    const lv_draw_buf_header_t * header = &decoded->header;
    uint32_t img_stride = decoded->header.stride;
    lv_color_format_t cf = decoded->header.cf;

    lv_draw_sw_blend_dsc_t blend_dsc;
    lv_memzero(&blend_dsc, sizeof(lv_draw_sw_blend_dsc_t));
    blend_dsc.opa = draw_dsc->opa;
    blend_dsc.blend_mode = draw_dsc->blend_mode;
    blend_dsc.src_stride = img_stride;

    if(!transformed && !radius && cf == LV_COLOR_FORMAT_A8) {
        lv_area_t clipped_coords;
        if(lv_area_intersect(&clipped_coords, img_coords, clipped_img_area)) {
            blend_dsc.mask_buf = (lv_opa_t *)src_buf;
            blend_dsc.mask_area = img_coords;
            blend_dsc.mask_stride = img_stride;
            blend_dsc.src_buf = NULL;
            blend_dsc.color = draw_dsc->recolor;
            blend_dsc.mask_res = LV_DRAW_SW_MASK_RES_CHANGED;

            blend_dsc.blend_area = img_coords;
            lv_draw_sw_blend(layer, clipped_img_area, &blend_dsc);
        }
    }
    else if(!transformed && !radius && cf == LV_COLOR_FORMAT_RGB565A8 && draw_dsc->recolor_opa <= LV_OPA_MIN &&
            draw_dsc->colorkey == NULL) {
        int32_t src_h = lv_area_get_height(img_coords);
        int32_t src_w = lv_area_get_width(img_coords);
        blend_dsc.src_area = img_coords;
        blend_dsc.src_buf = src_buf;
        blend_dsc.mask_buf = (lv_opa_t *)src_buf;
        blend_dsc.mask_buf += img_stride * src_w / header->w * src_h;
        /**
         * Note, for RGB565A8, lacking of stride parameter, we always use
         * always half of RGB map stride as alpha map stride. The image should
         * be generated in this way too.
         */
        blend_dsc.mask_stride = img_stride / 2;
        blend_dsc.blend_area = img_coords;
        blend_dsc.mask_area = img_coords;
        blend_dsc.mask_res = LV_DRAW_SW_MASK_RES_CHANGED;
        blend_dsc.src_color_format = LV_COLOR_FORMAT_RGB565;
        lv_draw_sw_blend(layer, clipped_img_area, &blend_dsc);
    }
    else if(!transformed && !radius && (cf == LV_COLOR_FORMAT_L8 || cf == LV_COLOR_FORMAT_AL88) &&
            draw_dsc->colorkey == NULL) {
        blend_dsc.src_area = img_coords;
        blend_dsc.src_buf = src_buf;
        blend_dsc.blend_area = img_coords;
        blend_dsc.src_color_format = cf;
        lv_draw_sw_blend(layer, clipped_img_area, &blend_dsc);
    }
    /*The simplest case just copy the pixels into the draw_buf. Blending will convert the colors if needed*/
    else if(!transformed && !radius && draw_dsc->recolor_opa <= LV_OPA_MIN && draw_dsc->colorkey == NULL) {
        blend_dsc.src_area = img_coords;
        blend_dsc.src_buf = src_buf;
        blend_dsc.blend_area = img_coords;
        blend_dsc.src_color_format = cf;
        lv_draw_sw_blend(layer, clipped_img_area, &blend_dsc);
    }
    else if(!transformed && !radius && draw_dsc->recolor_opa > LV_OPA_MIN && draw_dsc->colorkey == NULL) {
        recolor_only(layer, draw_dsc, decoder_dsc, src_buf, img_coords,  clipped_img_area);
    }
#if LV_DRAW_SW_COMPLEX
    /*Handle masked RGB565, RGB888, XRGB888, or ARGB8888 images*/
    else if(!transformed && radius && draw_dsc->recolor_opa <= LV_OPA_MIN && draw_dsc->colorkey == NULL) {
        radius_only(layer, draw_dsc, decoder_dsc, src_buf, img_coords,  clipped_img_area);
    }
#endif /*LV_DRAW_SW_COMPLEX*/
    /* check whether it is possible to accelerate the operation in synchronous mode */
    else if(LV_RESULT_INVALID == LV_DRAW_SW_IMAGE(transformed,      /* whether require transform */
                                                  cf,               /* image format */
                                                  src_buf,          /* image buffer */
                                                  img_coords,       /* src_h, src_w, src_x1, src_y1 */
                                                  img_stride,       /* image stride */
                                                  clipped_img_area, /* blend area */
                                                  layer,            /* target buffer, buffer width, buffer height, buffer stride */
                                                  draw_dsc)) {      /* opa, recolour_opa and colour */
        /*In the other cases every pixel need to be checked one-by-one*/
        transform_and_recolor(layer, draw_dsc, decoder_dsc, src_buf, sup, img_coords, clipped_img_area);

    }
    lv_draw_buf_unmap(&mapping);
}
#if LV_DRAW_SW_COMPLEX
static void radius_only(lv_layer_t * layer, const lv_draw_image_dsc_t * draw_dsc,
                        const lv_image_decoder_dsc_t * decoder_dsc, const uint8_t * src_buf,
                        const lv_area_t * img_coords, const lv_area_t * clipped_img_area)
{

    const lv_draw_buf_t * decoded = decoder_dsc->decoded;
    uint32_t img_stride = decoded->header.stride;
    lv_color_format_t cf = decoded->header.cf;
    lv_color_format_t cf_ori = cf;

    if(cf == LV_COLOR_FORMAT_RGB565A8) {
        cf = LV_COLOR_FORMAT_RGB565;
    }

    lv_draw_sw_blend_dsc_t blend_dsc;
    lv_memzero(&blend_dsc, sizeof(lv_draw_sw_blend_dsc_t));
    blend_dsc.opa = draw_dsc->opa;
    blend_dsc.blend_mode = draw_dsc->blend_mode;
    blend_dsc.src_stride = img_stride;
    blend_dsc.src_area = img_coords;
    blend_dsc.src_buf = src_buf;
    blend_dsc.src_color_format = cf;

    lv_area_t blend_area = *clipped_img_area;
    blend_dsc.blend_area = &blend_area;
    int32_t y_last = blend_area.y2;
    blend_area.y2 = blend_area.y1;

    int32_t blend_w = lv_area_get_width(&blend_area);
    uint8_t * mask_buf = lv_malloc(blend_w);
    blend_dsc.mask_buf = mask_buf;
    blend_dsc.mask_area = &blend_area;
    blend_dsc.mask_stride = blend_w;

    if(cf == LV_COLOR_FORMAT_A8) {
        blend_dsc.src_buf = NULL;
        blend_dsc.color = draw_dsc->recolor;
    }

    lv_draw_sw_mask_radius_param_t mask_param;
    lv_draw_sw_mask_radius_init(&mask_param, &draw_dsc->image_area, draw_dsc->clip_radius, false);

    void * masks[2] = {0};
    masks[0] = &mask_param;

    int32_t image_h = lv_area_get_height(img_coords);
    while(blend_area.y1 <= y_last) {
        if(cf_ori == LV_COLOR_FORMAT_RGB565A8) {
            const uint8_t * mask_start = src_buf + img_stride * image_h;
            int32_t y_ofs = blend_area.y1 - img_coords->y1;
            int32_t x_ofs = blend_area.x1 - img_coords->x1;
            lv_memcpy(mask_buf, mask_start + y_ofs * img_stride / 2  + x_ofs, blend_w);
        }
        else if(cf_ori == LV_COLOR_FORMAT_A8) {
            int32_t y_ofs = blend_area.y1 - img_coords->y1;
            int32_t x_ofs = blend_area.x1 - img_coords->x1;
            lv_memcpy(mask_buf, src_buf + y_ofs * img_stride + x_ofs, blend_w);
        }
        else {
            lv_memset(mask_buf, 0xff, blend_w);

        }

        blend_dsc.mask_res = lv_draw_sw_mask_apply(masks, mask_buf, blend_area.x1, blend_area.y1, blend_w);

        if(cf_ori == LV_COLOR_FORMAT_RGB565A8 || cf_ori == LV_COLOR_FORMAT_A8) {
            blend_dsc.mask_res = LV_DRAW_SW_MASK_RES_CHANGED;
        }

        /*Blend*/
        lv_draw_sw_blend(layer, clipped_img_area, &blend_dsc);

        /*Go to the next area*/
        blend_area.y1 ++;
        blend_area.y2 ++;
    }
    lv_draw_sw_mask_free_param(&mask_param);
    lv_free(mask_buf);

}
#endif /*LV_DRAW_SW_COMPLEX*/

static void recolor_only(lv_layer_t * layer, const lv_draw_image_dsc_t * draw_dsc,
                         const lv_image_decoder_dsc_t * decoder_dsc, const uint8_t * src_buf,
                         const lv_area_t * img_coords, const lv_area_t * clipped_img_area)
{
    lv_area_t blend_area = *clipped_img_area;

    const lv_draw_buf_t * decoded = decoder_dsc->decoded;
    uint32_t img_stride = decoded->header.stride;
    lv_color_format_t cf = decoded->header.cf;
    uint32_t px_size = lv_color_format_get_size(cf);
    int32_t src_h = lv_area_get_height(img_coords);
    int32_t blend_w = lv_area_get_width(&blend_area);
    int32_t blend_h = lv_area_get_height(&blend_area);
    uint8_t * tmp_buf;
    int32_t buf_h;
    uint32_t buf_stride = blend_w * px_size;
    if(buf_stride == 0) {
        buf_stride = 1;
    }
    buf_h = max_buf_size(layer) / buf_stride;
    buf_h = LV_CLAMP(1, buf_h, blend_h);
    tmp_buf = lv_malloc(buf_stride * buf_h);
    LV_ASSERT_MALLOC(tmp_buf);
    if(!tmp_buf) {
        LV_LOG_WARN("Failed to perform image recolor operation. Out of memory");
        return;
    }

    lv_draw_sw_blend_dsc_t blend_dsc;
    lv_memzero(&blend_dsc, sizeof(lv_draw_sw_blend_dsc_t));
    blend_dsc.opa = draw_dsc->opa;
    blend_dsc.blend_mode = draw_dsc->blend_mode;
    blend_dsc.src_stride = blend_w * px_size;
    blend_dsc.src_area = &blend_area;
    blend_dsc.blend_area = &blend_area;
    blend_dsc.src_buf = tmp_buf;
    blend_dsc.src_color_format = cf;
    if(cf == LV_COLOR_FORMAT_RGB565A8) {
        blend_dsc.mask_area = img_coords;
        blend_dsc.mask_buf = src_buf + img_stride * src_h;
        blend_dsc.mask_res = LV_DRAW_SW_MASK_RES_CHANGED;
        blend_dsc.src_color_format = LV_COLOR_FORMAT_RGB565;
        blend_dsc.mask_stride = img_stride / 2;
    }

    int32_t y_last = blend_area.y2;
    blend_area.y2 = blend_area.y1 + buf_h - 1;
    while(blend_area.y1 <= y_last) {
        lv_area_t relative_area;
        relative_area = blend_area;
        lv_area_move(&relative_area, -img_coords->x1, -img_coords->y1);

        recolor(relative_area, (uint8_t *)src_buf, tmp_buf, img_stride, blend_dsc.src_color_format, draw_dsc);

        lv_draw_sw_blend(layer, clipped_img_area, &blend_dsc);

        /*Go to the next area*/
        blend_area.y1 = blend_area.y2 + 1;
        blend_area.y2 = blend_area.y1 + buf_h - 1;
        if(blend_area.y2 > y_last) {
            blend_area.y2 = y_last;
        }

    }

    lv_free(tmp_buf);
}

static void transform_and_recolor(lv_layer_t * layer, const lv_draw_image_dsc_t * draw_dsc,
                                  const lv_image_decoder_dsc_t * decoder_dsc, const uint8_t * src_buf,
                                  lv_draw_image_sup_t * sup,
                                  const lv_area_t * img_coords, const lv_area_t * clipped_img_area)

{
    const lv_draw_buf_t * decoded = decoder_dsc->decoded;
    uint32_t img_stride = decoded->header.stride;
    lv_color_format_t cf = decoded->header.cf;
    lv_draw_sw_blend_dsc_t blend_dsc;
    lv_memzero(&blend_dsc, sizeof(lv_draw_sw_blend_dsc_t));
    blend_dsc.opa = draw_dsc->opa;
    blend_dsc.blend_mode = draw_dsc->blend_mode;

    lv_area_t blend_area = *clipped_img_area;
    blend_dsc.blend_area = &blend_area;

    int32_t src_w = lv_area_get_width(img_coords);
    int32_t src_h = lv_area_get_height(img_coords);
    int32_t blend_w = lv_area_get_width(&blend_area);
    int32_t blend_h = lv_area_get_height(&blend_area);

    bool do_recolor = draw_dsc->recolor_opa > LV_OPA_MIN;
    if(cf == LV_COLOR_FORMAT_L8 || cf == LV_COLOR_FORMAT_A8) {
        blend_dsc.color = draw_dsc->recolor;
        do_recolor = false;
    }

    bool has_colorkey = draw_dsc->colorkey != NULL;

    lv_color_format_t cf_final = cf;
    /*RGB888/XRGB8888 gain an alpha channel: the transform fades the edge pixels. That alpha
     *is straight, so these must not be flagged premultiplied.*/
    if(cf_final == LV_COLOR_FORMAT_RGB888 || cf_final == LV_COLOR_FORMAT_XRGB8888) {
        cf_final = LV_COLOR_FORMAT_ARGB8888;
    }
    else if(cf_final == LV_COLOR_FORMAT_RGB565 ||
            cf_final == LV_COLOR_FORMAT_RGB565_SWAPPED) cf_final = LV_COLOR_FORMAT_RGB565A8;
    else if(cf_final == LV_COLOR_FORMAT_L8) cf_final = LV_COLOR_FORMAT_AL88;
#if LV_DRAW_SW_SUPPORT_ARGB8888_PREMULTIPLIED
    /*Antialiasing an image that has an alpha channel is only correct in premultiplied space,
     *so that is what the filter works in and what it writes out. Without the antialiasing the
     *pixels are copied as they are and stay straight.*/
    else if(cf_final == LV_COLOR_FORMAT_ARGB8888 && draw_dsc->antialias) {
        cf_final = LV_COLOR_FORMAT_ARGB8888_PREMULTIPLIED;
    }
#endif

    uint8_t * transformed_buf;
    int32_t buf_h;
    if(cf_final == LV_COLOR_FORMAT_RGB565A8) {
        uint32_t buf_stride = blend_w * 3;
        buf_h = max_buf_size(layer) / buf_stride;
        buf_h = LV_CLAMP(1, buf_h, blend_h);
        transformed_buf = lv_malloc(buf_stride * buf_h);
    }
    else if(cf_final == LV_COLOR_FORMAT_AL88) {
        uint32_t buf_stride = blend_w;
        buf_h = max_buf_size(layer) / (buf_stride * 2);
        buf_h = LV_CLAMP(1, buf_h, blend_h);
        transformed_buf = lv_malloc(buf_stride * buf_h * 2);
    }
    else {
        uint32_t buf_stride = blend_w * lv_color_format_get_size(cf_final);
        buf_h = max_buf_size(layer) / buf_stride;
        buf_h = LV_CLAMP(1, buf_h, blend_h);
        transformed_buf = lv_malloc(buf_stride * buf_h);
    }
    LV_ASSERT_MALLOC(transformed_buf);
    if(!transformed_buf) {
        LV_LOG_WARN("failed to allocate buffer for transformation");
        return;
    }

    blend_dsc.src_buf = transformed_buf;
    blend_dsc.src_color_format = cf_final;
    int32_t y_last = blend_area.y2;
    blend_area.y2 = blend_area.y1 + buf_h - 1;

    blend_dsc.src_area = &blend_area;
    if(cf_final == LV_COLOR_FORMAT_RGB565A8) {
        /*RGB565A8 images will blended as RGB565 + mask
         *Therefore the stride can be different. */
        blend_dsc.src_stride = blend_w * 2;
        blend_dsc.mask_area = &blend_area;
        blend_dsc.mask_res = LV_DRAW_SW_MASK_RES_CHANGED;
        blend_dsc.mask_buf = transformed_buf + blend_w * 2 * buf_h;
        blend_dsc.mask_stride = blend_w;
        blend_dsc.src_color_format = LV_COLOR_FORMAT_RGB565;
    }
    else if(cf_final == LV_COLOR_FORMAT_AL88) {
        /*AL88 images will be blended as L8 + mask*/
        blend_dsc.src_stride = blend_w;
        blend_dsc.mask_area = &blend_area;
        blend_dsc.mask_res = LV_DRAW_SW_MASK_RES_CHANGED;
        blend_dsc.mask_buf = transformed_buf + blend_w * buf_h;
        blend_dsc.mask_stride = blend_w;
        blend_dsc.src_color_format = LV_COLOR_FORMAT_L8;
    }
    else if(cf_final == LV_COLOR_FORMAT_A8) {
        blend_dsc.mask_buf = transformed_buf;
        blend_dsc.mask_stride = blend_w;
        blend_dsc.mask_area = &blend_area;
        blend_dsc.mask_res = LV_DRAW_SW_MASK_RES_CHANGED;
        blend_dsc.src_buf = NULL;
    }
    else {
        blend_dsc.src_stride = blend_w * lv_color_format_get_size(cf_final);
    }

#if LV_DRAW_SW_COMPLEX
    /*The generic path below is used when the image is transformed and/or recolored. Apply the radius
     *mask here too, otherwise the rounded clipping is lost as soon as the image is recolored.
     *Transformed images are left out for now as they have never been clipped by the radius.*/
    bool radius_needed = draw_dsc->clip_radius > 0 &&
                         draw_dsc->rotation == 0 &&
                         draw_dsc->scale_x == LV_SCALE_NONE &&
                         draw_dsc->scale_y == LV_SCALE_NONE &&
                         draw_dsc->skew_x == 0 &&
                         draw_dsc->skew_y == 0;

    uint8_t * radius_mask_buf = NULL;
    lv_draw_sw_mask_radius_param_t radius_mask_param;
    bool radius_mask_param_inited = false;
    void * radius_masks[2] = {NULL, NULL};
    if(radius_needed) {
        radius_mask_buf = lv_malloc((uint32_t)blend_w * buf_h);
        LV_ASSERT_MALLOC(radius_mask_buf);
        if(radius_mask_buf) {
            lv_draw_sw_mask_radius_init(&radius_mask_param, &draw_dsc->image_area, draw_dsc->clip_radius, false);
            radius_mask_param_inited = true;
            radius_masks[0] = &radius_mask_param;
        }
    }
#endif

    while(blend_area.y1 <= y_last) {
        /*Apply transformations if any or separate the channels*/
        lv_area_t relative_area;
        relative_area = blend_area;
        lv_area_move(&relative_area, -img_coords->x1, -img_coords->y1);
        lv_draw_sw_transform(&relative_area, src_buf, src_w, src_h, img_stride,
                             draw_dsc, sup, cf, transformed_buf);

        if(do_recolor || has_colorkey) {
            lv_area_t relative_area2;
            relative_area2 = blend_area;
            lv_area_move(&relative_area2, -blend_area.x1, -blend_area.y1);
            if(has_colorkey && cf_final != LV_COLOR_FORMAT_RGB565_SWAPPED) {
                colorkey_and_recolor(relative_area2, transformed_buf, transformed_buf, blend_dsc.src_stride, cf_final, draw_dsc,
                                     &blend_dsc);
            }
            else {
                recolor(relative_area2, transformed_buf, transformed_buf, blend_dsc.src_stride, cf_final, draw_dsc);
            }
        }

#if LV_DRAW_SW_COMPLEX
        if(radius_mask_buf) {
            int32_t band_h = lv_area_get_height(&blend_area);
            for(int32_t y = 0; y < band_h; y++) {
                uint8_t * row = radius_mask_buf + y * blend_w;
                lv_memset(row, 0xff, (size_t)blend_w);
                lv_draw_sw_mask_apply(radius_masks, row, blend_area.x1, blend_area.y1 + y, blend_w);
            }

            if(blend_dsc.mask_buf == NULL) {
                blend_dsc.mask_buf = radius_mask_buf;
                blend_dsc.mask_area = &blend_area;
                blend_dsc.mask_stride = blend_w;
                blend_dsc.mask_res = LV_DRAW_SW_MASK_RES_CHANGED;
            }
            else {
                /*Combine the image's own alpha mask with the radius mask*/
                for(int32_t y = 0; y < band_h; y++) {
                    uint8_t * r_row = radius_mask_buf + y * blend_w;
                    uint8_t * m_row = (uint8_t *)blend_dsc.mask_buf + y * blend_dsc.mask_stride;
                    for(int32_t x = 0; x < blend_w; x++) {
                        m_row[x] = LV_OPA_MIX2(m_row[x], r_row[x]);
                    }
                }
            }
        }
#endif

        /*Blend*/
        lv_draw_sw_blend(layer, clipped_img_area, &blend_dsc);

        /*Go to the next area*/
        blend_area.y1 = blend_area.y2 + 1;
        blend_area.y2 = blend_area.y1 + buf_h - 1;
        if(blend_area.y2 > y_last) {
            blend_area.y2 = y_last;
            if(cf_final == LV_COLOR_FORMAT_RGB565A8) {
                blend_dsc.mask_buf = transformed_buf + blend_w * 2 * lv_area_get_height(&blend_area);
            }
            else if(cf_final == LV_COLOR_FORMAT_AL88) {
                blend_dsc.mask_buf = transformed_buf + blend_w * lv_area_get_height(&blend_area);
            }
        }
    }

#if LV_DRAW_SW_COMPLEX
    if(radius_mask_param_inited) lv_draw_sw_mask_free_param(&radius_mask_param);
    lv_free(radius_mask_buf);
#endif
    lv_free(transformed_buf);
}

static void colorkey_and_recolor(lv_area_t relative_area, uint8_t * src_buf, uint8_t * dest_buf, int32_t src_stride,
                                 lv_color_format_t cf, const lv_draw_image_dsc_t * draw_dsc, lv_draw_sw_blend_dsc_t * blend_dsc)
{
    int32_t w = lv_area_get_width(&relative_area);
    int32_t h = lv_area_get_height(&relative_area);

    /* Recolor parameters */
    lv_color_t recolor = draw_dsc->recolor;
    lv_opa_t mix = draw_dsc->recolor_opa;
    lv_opa_t mix_inv = 255 - mix;

    /* Colorkey parameters */
    lv_color_t colorkey_low = draw_dsc->colorkey->low;
    lv_color_t colorkey_high = draw_dsc->colorkey->high;
    if(cf == LV_COLOR_FORMAT_RGB565A8 || cf == LV_COLOR_FORMAT_RGB565) {
        const uint8_t * src_buf_tmp = src_buf + src_stride * relative_area.y1 + relative_area.x1 * 2;
        int32_t img_stride_px = src_stride / 2;

        uint16_t * buf16_src = (uint16_t *)src_buf_tmp;
        uint16_t * buf16_dest = (uint16_t *)dest_buf;
        uint16_t recolor16 = lv_color_to_u16(recolor);

        uint16_t c_mult[3];
        c_mult[0] = (recolor.blue >> 3) * mix;
        c_mult[1] = (recolor.green >> 2) * mix;
        c_mult[2] = (recolor.red >> 3) * mix;
        uint8_t * mask_buf_tmp = (uint8_t *)blend_dsc->mask_buf;
        int32_t y;
        for(y = 0; y < h; y++) {
            int32_t x;
            for(x = 0; x < w; x++) {
                lv_color_t src_color = lv_color16_to_color(*(lv_color16_t *)&buf16_src[x]);

                /* Check colorkey */
                if(lv_color_is_in_range(src_color, colorkey_low, colorkey_high)) {
                    if(cf == LV_COLOR_FORMAT_RGB565A8 && mask_buf_tmp) {
                        mask_buf_tmp[x] = 0;
                    }
                    else {
                        *buf16_dest = 0x0000; // Transparent
                    }
                }
                /* Apply recolor */
                else if(mix >= LV_OPA_MAX) {
                    *buf16_dest = recolor16;
                }
                else if(mix > LV_OPA_MIN) {
                    uint16_t src16 = buf16_src[x];
                    *buf16_dest = (((c_mult[2] + ((src16 >> 11) & 0x1F) * mix_inv) << 3) & 0xF800) +
                                  (((c_mult[1] + ((src16 >> 5) & 0x3F) * mix_inv) >> 3) & 0x07E0) +
                                  ((c_mult[0] + (src16 & 0x1F) * mix_inv) >> 8);
                }
                else {
                    *buf16_dest = buf16_src[x]; // No change
                }
                buf16_dest++;
            }
            buf16_src += img_stride_px;
            mask_buf_tmp += blend_dsc->mask_stride;
        }
    }
    else if(cf == LV_COLOR_FORMAT_RGB888 || cf == LV_COLOR_FORMAT_XRGB8888 || cf == LV_COLOR_FORMAT_ARGB8888) {
        uint32_t px_size = lv_color_format_get_size(cf);
        const uint8_t * src_buf_tmp = src_buf + src_stride * relative_area.y1 + relative_area.x1 * px_size;
        uint8_t * dest_buf_tmp = dest_buf;

        uint16_t c_mult[3];
        c_mult[0] = recolor.blue * mix;
        c_mult[1] = recolor.green * mix;
        c_mult[2] = recolor.red * mix;

        int32_t y;
        for(y = 0; y < h; y++) {
            int32_t x;
            for(x = 0; x < w; x++) {
                lv_color_t src_color;
                src_color.blue = src_buf_tmp[0];
                src_color.green = src_buf_tmp[1];
                src_color.red = src_buf_tmp[2];

                if(lv_color_is_in_range(src_color, colorkey_low, colorkey_high)) {
                    dest_buf_tmp[0] = 0;
                    dest_buf_tmp[1] = 0;
                    dest_buf_tmp[2] = 0;
                    if(cf == LV_COLOR_FORMAT_ARGB8888) {
                        dest_buf_tmp[3] = 0;
                    }
                    else if(cf == LV_COLOR_FORMAT_XRGB8888) {
                        dest_buf_tmp[3] = 0xff;
                    }
                }
                else if(mix >= LV_OPA_MAX) {
                    dest_buf_tmp[0] = recolor.blue;
                    dest_buf_tmp[1] = recolor.green;
                    dest_buf_tmp[2] = recolor.red;
                    if(cf == LV_COLOR_FORMAT_ARGB8888) {
                        dest_buf_tmp[3] = src_buf_tmp[3];
                    }
                    else if(cf == LV_COLOR_FORMAT_XRGB8888) {
                        dest_buf_tmp[3] = 0xff;
                    }
                }
                else if(mix > LV_OPA_MIN) {
                    dest_buf_tmp[0] = (c_mult[0] + (src_buf_tmp[0] * mix_inv)) >> 8;
                    dest_buf_tmp[1] = (c_mult[1] + (src_buf_tmp[1] * mix_inv)) >> 8;
                    dest_buf_tmp[2] = (c_mult[2] + (src_buf_tmp[2] * mix_inv)) >> 8;
                    if(cf == LV_COLOR_FORMAT_ARGB8888) {
                        dest_buf_tmp[3] = src_buf_tmp[3];
                    }
                    else if(cf == LV_COLOR_FORMAT_XRGB8888) {
                        dest_buf_tmp[3] = 0xff;
                    }
                }
                else {
                    dest_buf_tmp[0] = src_buf_tmp[0];
                    dest_buf_tmp[1] = src_buf_tmp[1];
                    dest_buf_tmp[2] = src_buf_tmp[2];
                    if(cf == LV_COLOR_FORMAT_ARGB8888) {
                        dest_buf_tmp[3] = src_buf_tmp[3];
                    }
                    else if(cf == LV_COLOR_FORMAT_XRGB8888) {
                        dest_buf_tmp[3] = 0xff;
                    }
                }

                src_buf_tmp += px_size;
                dest_buf_tmp += px_size;
            }
            src_buf_tmp += (src_stride - w * px_size);
        }
    }
    else if(cf == LV_COLOR_FORMAT_ARGB8888_PREMULTIPLIED) {
        uint32_t px_size = 4;
        const uint8_t * src_buf_tmp = src_buf + src_stride * relative_area.y1 + relative_area.x1 * px_size;
        uint8_t * dest_buf_tmp = dest_buf;

        uint16_t c_mult[3];
        c_mult[0] = recolor.blue * mix;
        c_mult[1] = recolor.green * mix;
        c_mult[2] = recolor.red * mix;

        int32_t y;
        for(y = 0; y < h; y++) {
            int32_t x;
            for(x = 0; x < w; x++) {
                uint8_t alpha = src_buf_tmp[3];

                // Only process if pixel is visible
                if(alpha > 0) {
                    /* Unpremultiply for color comparison and recolor */
                    uint16_t reciprocal = (255 * 256) / alpha;
                    uint8_t r = (src_buf_tmp[2] * reciprocal) >> 8;
                    uint8_t g = (src_buf_tmp[1] * reciprocal) >> 8;
                    uint8_t b = (src_buf_tmp[0] * reciprocal) >> 8;

                    lv_color_t src_color = lv_color_make(r, g, b);

                    /* Check colorkey */
                    if(lv_color_is_in_range(src_color, colorkey_low, colorkey_high)) {
                        // Set entire pixel to transparent
                        dest_buf_tmp[0] = 0;
                        dest_buf_tmp[1] = 0;
                        dest_buf_tmp[2] = 0;
                        dest_buf_tmp[3] = 0;
                    }
                    /* Apply recolor */
                    else {
                        if(mix >= LV_OPA_MAX) {
                            r = recolor.red;
                            g = recolor.green;
                            b = recolor.blue;
                        }
                        else if(mix > LV_OPA_MIN) {
                            r = (c_mult[2] + (r * mix_inv)) >> 8;
                            g = (c_mult[1] + (g * mix_inv)) >> 8;
                            b = (c_mult[0] + (b * mix_inv)) >> 8;
                        }
                        // Else keep original colors

                        /* Premultiply again */
                        dest_buf_tmp[0] = (b * alpha) >> 8;
                        dest_buf_tmp[1] = (g * alpha) >> 8;
                        dest_buf_tmp[2] = (r * alpha) >> 8;
                        dest_buf_tmp[3] = alpha; // Keep original alpha
                    }
                }
                else {
                    // Already transparent, copy as-is
                    dest_buf_tmp[0] = src_buf_tmp[0];
                    dest_buf_tmp[1] = src_buf_tmp[1];
                    dest_buf_tmp[2] = src_buf_tmp[2];
                    dest_buf_tmp[3] = 0; // Ensure alpha is 0
                }

                src_buf_tmp += px_size;
                dest_buf_tmp += px_size;
            }
            src_buf_tmp += (src_stride - w * px_size);
        }
    }
}

static void recolor(lv_area_t relative_area, uint8_t * src_buf, uint8_t * dest_buf, int32_t src_stride,
                    lv_color_format_t cf, const lv_draw_image_dsc_t * draw_dsc)
{
    int32_t w = lv_area_get_width(&relative_area);
    int32_t h = lv_area_get_height(&relative_area);

    /*Apply recolor*/
    lv_color_t color = draw_dsc->recolor;
    lv_opa_t mix = draw_dsc->recolor_opa;
    lv_opa_t mix_inv = 255 - mix;

    if(cf == LV_COLOR_FORMAT_RGB565A8 || cf == LV_COLOR_FORMAT_RGB565) {
        if(LV_RESULT_INVALID == LV_DRAW_SW_RGB565_RECOLOR(dest_buf, relative_area, color, mix)) {
            const uint8_t * src_buf_tmp = src_buf + src_stride * relative_area.y1 + relative_area.x1 * 2;
            int32_t img_stride_px = src_stride / 2;

            uint16_t * buf16_src = (uint16_t *)src_buf_tmp;
            uint16_t * buf16_dest = (uint16_t *)dest_buf;
            uint16_t color16 = lv_color_to_u16(color);
            if(mix >= LV_OPA_MAX) {
                int32_t y;
                for(y = 0; y < h; y++) {
                    int32_t x;
                    for(x = 0; x < w; x++) {
                        *buf16_dest = color16;
                        buf16_dest++;
                    }
                    buf16_src += img_stride_px;
                }
            }
            else {
                uint16_t c_mult[3];
                c_mult[0] = (color.blue >> 3) * mix;
                c_mult[1] = (color.green >> 2) * mix;
                c_mult[2] = (color.red >> 3) * mix;

                int32_t y;
                for(y = 0; y < h; y++) {
                    int32_t x;
                    for(x = 0; x < w; x++) {
                        *buf16_dest = (((c_mult[2] + ((buf16_src[x] >> 11) & 0x1F) * mix_inv) << 3) & 0xF800) +
                                      (((c_mult[1] + ((buf16_src[x] >> 5) & 0x3F) * mix_inv) >> 3) & 0x07E0) +
                                      ((c_mult[0] + (buf16_src[x] & 0x1F) * mix_inv) >> 8);
                        buf16_dest++;
                    }
                    buf16_src += img_stride_px;
                }
            }
        }
    }
    else if(cf == LV_COLOR_FORMAT_RGB565_SWAPPED) {
        if(LV_RESULT_INVALID == LV_DRAW_SW_RGB565_SWAPPED_RECOLOR(dest_buf, relative_area, color, mix)) {
            const uint8_t * src_buf_tmp = src_buf + src_stride * relative_area.y1 + relative_area.x1 * 2;
            int32_t img_stride_px = src_stride / 2;

            uint16_t * buf16_src = (uint16_t *)src_buf_tmp;
            uint16_t * buf16_dest = (uint16_t *)dest_buf;
            uint16_t color16 = lv_color_to_u16(color);
            if(mix >= LV_OPA_MAX) {
                int32_t y;
                for(y = 0; y < h; y++) {
                    int32_t x;
                    for(x = 0; x < w; x++) {
                        *buf16_dest = color16;
                        buf16_dest++;
                    }
                    buf16_src += img_stride_px;
                }
            }
            else {
                uint16_t c_mult[3];
                c_mult[0] = (color.blue >> 3) * mix;
                c_mult[1] = (color.green >> 2) * mix;
                c_mult[2] = (color.red >> 3) * mix;

                int32_t y;
                for(y = 0; y < h; y++) {
                    int32_t x;
                    for(x = 0; x < w; x++) {
                        *buf16_dest = lv_color_swap_16((((c_mult[2] + ((lv_color_swap_16(buf16_src[x]) >> 11) & 0x1F) * mix_inv) << 3) & 0xF800)
                                                       +
                                                       (((c_mult[1] + ((lv_color_swap_16(buf16_src[x]) >> 5) & 0x3F) * mix_inv) >> 3) & 0x07E0) +
                                                       ((c_mult[0] + (lv_color_swap_16(buf16_src[x]) & 0x1F) * mix_inv) >> 8));
                        buf16_dest++;
                    }
                    buf16_src += img_stride_px;
                }
            }
        }
    }
    else if(cf == LV_COLOR_FORMAT_RGB888 || cf == LV_COLOR_FORMAT_XRGB8888 || cf == LV_COLOR_FORMAT_ARGB8888) {
        if(LV_RESULT_INVALID == LV_DRAW_SW_RGB888_RECOLOR(dest_buf, relative_area, color, mix, cf)) {
            uint32_t px_size = lv_color_format_get_size(cf);
            src_buf += src_stride * relative_area.y1 + relative_area.x1 * px_size;
            if(mix >= LV_OPA_MAX) {
                int32_t y;
                for(y = 0; y < h; y++) {
                    int32_t x;
                    for(x = 0; x < w; x++) {
                        dest_buf[0] = color.blue;
                        dest_buf[1] = color.green;
                        dest_buf[2] = color.red;
                        if(cf == LV_COLOR_FORMAT_ARGB8888) dest_buf[3] = src_buf[3];
                        else if(cf == LV_COLOR_FORMAT_XRGB8888) dest_buf[3] = 0xff;
                        src_buf += px_size;
                        dest_buf += px_size;
                    }
                    src_buf += src_stride - w * px_size;
                }
            }
            else {
                uint16_t c_mult[3];
                c_mult[0] = color.blue * mix;
                c_mult[1] = color.green * mix;
                c_mult[2] = color.red * mix;
                int32_t y;
                for(y = 0; y < h; y++) {
                    int32_t x;
                    for(x = 0; x < w; x++) {
                        dest_buf[0] = (c_mult[0] + (src_buf[0] * mix_inv)) >> 8;
                        dest_buf[1] = (c_mult[1] + (src_buf[1] * mix_inv)) >> 8;
                        dest_buf[2] = (c_mult[2] + (src_buf[2] * mix_inv)) >> 8;
                        if(cf == LV_COLOR_FORMAT_ARGB8888) dest_buf[3] = src_buf[3];
                        else if(cf == LV_COLOR_FORMAT_XRGB8888) dest_buf[3] = 0xff;
                        src_buf += px_size;
                        dest_buf += px_size;
                    }
                    src_buf += src_stride - w * px_size;
                }
            }
        }
    }
    else if(cf == LV_COLOR_FORMAT_ARGB8888_PREMULTIPLIED) {
        if(LV_RESULT_INVALID == LV_DRAW_SW_ARGB8888_PREMULTIPLIED_RECOLOR(dest_buf, relative_area, color, mix, cf)) {
            uint32_t px_size = lv_color_format_get_size(cf);
            src_buf += src_stride * relative_area.y1 + relative_area.x1 * px_size;

            uint16_t c_mult[3];
            c_mult[0] = color.blue * mix;
            c_mult[1] = color.green * mix;
            c_mult[2] = color.red * mix;

            int32_t y;
            for(y = 0; y < h; y++) {
                int32_t x;
                for(x = 0; x < w; x++) {
                    uint8_t alpha = src_buf[3];

                    if(alpha > 0) {
                        /* Step 1: Unpremultiply (convert to non-premultiplied RGB) */
                        uint16_t reciprocal = (255 * 256) / alpha;
                        uint8_t r = (src_buf[2] * reciprocal) >> 8;
                        uint8_t g = (src_buf[1] * reciprocal) >> 8;
                        uint8_t b = (src_buf[0] * reciprocal) >> 8;

                        /* Step 2: Apply recoloring */
                        r = (c_mult[2] + (r * mix_inv)) >> 8;
                        g = (c_mult[1] + (g * mix_inv)) >> 8;
                        b = (c_mult[0] + (b * mix_inv)) >> 8;

                        /* Step 3: Premultiply again */
                        dest_buf[0] = (b * alpha) >> 8;
                        dest_buf[1] = (g * alpha) >> 8;
                        dest_buf[2] = (r * alpha) >> 8;
                    }
                    else {
                        /* If alpha is 0, just copy the pixel as is */
                        dest_buf[0] = src_buf[0];
                        dest_buf[1] = src_buf[1];
                        dest_buf[2] = src_buf[2];
                    }

                    dest_buf[3] = alpha; /* Keep original alpha*/

                    src_buf += px_size;
                    dest_buf += px_size;
                }
                src_buf += src_stride - w * px_size;
            }
        }
    }
}

static bool apply_mask(const lv_draw_image_dsc_t * draw_dsc)
{
    lv_layer_t * layer_to_draw = (lv_layer_t *)draw_dsc->src;
    lv_image_decoder_dsc_t mask_decoder_dsc;
    lv_area_t mask_area;
    uint32_t mask_stride;

    lv_result_t decoder_res = lv_image_decoder_open(&mask_decoder_dsc, draw_dsc->bitmap_mask_src,
                                                    lv_draw_buf_get_cpu_interface(), NULL);
    if(decoder_res != LV_RESULT_OK || mask_decoder_dsc.decoded == NULL) {
        if(decoder_res == LV_RESULT_OK) lv_image_decoder_close(&mask_decoder_dsc);
        LV_LOG_WARN("Could open the mask. The mask is not applied.");
        return true;
    }

    if(mask_decoder_dsc.decoded->header.cf != LV_COLOR_FORMAT_A8 &&
       mask_decoder_dsc.decoded->header.cf != LV_COLOR_FORMAT_L8) {
        lv_image_decoder_close(&mask_decoder_dsc);
        LV_LOG_WARN("The mask image is not A8/L8 format. The mask is not applied.");
        return true;

    }

    const lv_draw_buf_t * mask_draw_buf = mask_decoder_dsc.decoded;
    mask_stride = mask_draw_buf->header.stride;

    /*Align the mask to the center*/
    lv_area_t image_area;
    image_area = draw_dsc->image_area;  /*Use the whole image area for the alignment*/
    lv_area_set(&mask_area, 0, 0, mask_draw_buf->header.w - 1, mask_draw_buf->header.h - 1);
    lv_area_align(&image_area, &mask_area, LV_ALIGN_CENTER, 0, 0);

    image_area =
        layer_to_draw->buf_area; /*The image can be smaller if only a part was rendered. Use this are during rendering*/

    /*Only the intersection of the mask and image needs to be rendered
     *If if there is no intersection there is nothing to render as the image is out of the mask.*/
    lv_area_t masked_area;
    if(!lv_area_intersect(&masked_area, &mask_area, &image_area)) {
        lv_image_decoder_close(&mask_decoder_dsc);
        return false;
    }

    /*Clear the sides if any*/
    lv_area_t side_area = {0};
    /*Top*/
    side_area.x2 = layer_to_draw->draw_buf->header.w - 1;
    side_area.y2 = masked_area.y1 - 1 - image_area.y1;
    lv_draw_buf_clear(layer_to_draw->draw_buf, &side_area);

    /*Bottom*/
    side_area.y1 = masked_area.y2 + 1 - image_area.y1;
    side_area.y2 = layer_to_draw->draw_buf->header.h - 1;
    lv_draw_buf_clear(layer_to_draw->draw_buf, &side_area);

    /*Left*/
    side_area.y1 = 0;
    side_area.x1 = 0;
    side_area.x2 = masked_area.x1 - 1 - image_area.x1;
    lv_draw_buf_clear(layer_to_draw->draw_buf, &side_area);

    /*Right*/
    side_area.x1 = masked_area.x2 + 1 - image_area.x1;
    side_area.x2 = layer_to_draw->draw_buf->header.w - 1;
    lv_draw_buf_clear(layer_to_draw->draw_buf, &side_area);

    lv_draw_buf_t * img_buf = layer_to_draw->draw_buf;
    lv_draw_buf_t * mask_buf = (lv_draw_buf_t *)mask_decoder_dsc.decoded;
    lv_draw_buf_mapping_t img_map;
    lv_draw_buf_mapping_t mask_map;
    if(lv_draw_buf_map(img_buf, NULL, LV_DRAW_BUF_ACCESS_RW, &img_map) != LV_RESULT_OK) {
        lv_image_decoder_close(&mask_decoder_dsc);
        LV_LOG_WARN("Couldn't map the layer. The mask is not applied.");
        return true;
    }

    if(lv_draw_buf_map(mask_buf, NULL, LV_DRAW_BUF_ACCESS_READ, &mask_map) != LV_RESULT_OK) {
        lv_draw_buf_unmap(&img_map);
        lv_image_decoder_close(&mask_decoder_dsc);
        LV_LOG_WARN("Couldn't map the mask. The mask is not applied.");
        return true;
    }

    /*Seek to the first of the image and mask on the masked area*/
    uint8_t * img_start = lv_draw_buf_mapping_goto_xy(&img_map,
                                                      masked_area.x1 - image_area.x1,
                                                      masked_area.y1 - image_area.y1);
    uint8_t * mask_start = lv_draw_buf_mapping_goto_xy(&mask_map,
                                                       masked_area.x1 - mask_area.x1,
                                                       masked_area.y1 - mask_area.y1);

    int32_t h = lv_area_get_height(&masked_area);
    int32_t w = lv_area_get_width(&masked_area);

    /* A premultiplied pixel's color channels have to be scaled with its alpha */
    const lv_draw_buf_t * buf = layer_to_draw->draw_buf;
    const bool premultiplied = buf->header.cf == LV_COLOR_FORMAT_ARGB8888_PREMULTIPLIED ||
                               lv_draw_buf_has_flag(buf, LV_IMAGE_FLAGS_PREMULTIPLIED);
    const int32_t channel_first = premultiplied ? 0 : 3;
    int32_t y;
    for(y = 0; y < h; y++) {
        int32_t x;
        for(x = 0; x < w; x++) {
            int32_t c;
            for(c = channel_first; c < 4; c++) {
                img_start[x * 4 + c] = LV_OPA_MIX2(mask_start[x], img_start[x * 4 + c]);
            }
        }
        img_start += img_map.stride;
        mask_start += mask_stride;
    }

    lv_draw_buf_unmap(&img_map);
    lv_draw_buf_unmap(&mask_map);
    lv_image_decoder_close(&mask_decoder_dsc);
    return true;
}

static uint32_t max_buf_size(const lv_layer_t * layer)
{
    return 4 * lv_area_get_width(&layer->buf_area) * lv_color_format_get_size(layer->color_format);
}

#endif /*LV_USE_DRAW_SW*/
