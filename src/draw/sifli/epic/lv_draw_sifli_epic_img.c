/**
 * @file lv_draw_sifli_epic_img.c
 *
 */

/**
 * Copyright 2024 SiFli Technologies
 *
 * SPDX-License-Identifier: MIT
 */

/*********************
 *      INCLUDES
 *********************/

#include "lv_draw_sifli_epic.h"

#if LV_USE_SIFLI_EPIC
#include "lv_sifli_epic_utils.h"
#include "../../../draw/lv_draw_image_private.h"
#include "../../lv_draw_buf_private.h"
#include "../../../image/lv_image_decoder_private.h"
#include "../../../misc/lv_area_private.h"

/*********************
 *      DEFINES
 *********************/

/**********************
 *      TYPEDEFS
 **********************/

/**********************
 *  STATIC PROTOTYPES
 **********************/

static void epic_img_draw_core(lv_layer_t * layer, const lv_draw_image_dsc_t * draw_dsc,
                               const lv_image_decoder_dsc_t * decoder_dsc, lv_draw_image_sup_t * sup,
                               const lv_area_t * img_coords, const lv_area_t * clipped_img_area, void * user_data);

/**********************
 *   GLOBAL FUNCTIONS
 **********************/

void lv_draw_sifli_epic_img(lv_draw_unit_t * draw_unit, lv_layer_t * layer, const lv_area_t * clip_area,
                            const lv_draw_image_dsc_t * dsc, const lv_area_t * coords)
{
    LV_UNUSED(draw_unit);

    if(dsc->opa <= LV_OPA_MIN) {
        return;
    }

    if(dsc->tile) {
        lv_draw_image_tiled_helper(layer, clip_area, dsc, coords, epic_img_draw_core, NULL, NULL);
    }
    else {
        lv_draw_image_normal_helper(layer, clip_area, dsc, coords, epic_img_draw_core, NULL, NULL);
    }
}

/**********************
 *   STATIC FUNCTIONS
 **********************/

static void epic_img_draw_core(lv_layer_t * layer, const lv_draw_image_dsc_t * draw_dsc,
                               const lv_image_decoder_dsc_t * decoder_dsc, lv_draw_image_sup_t * sup,
                               const lv_area_t * img_coords, const lv_area_t * clipped_img_area, void * user_data)
{
    LV_UNUSED(user_data);
    const lv_draw_buf_t * decoded = decoder_dsc->decoded;
    const uint8_t * src_buf;
    lv_color_format_t cf;
    uint32_t img_total_width;
    const bool is_ezip = (decoded != NULL) && ((decoded->header.flags & LV_IMAGE_FLAGS_EZIP) != 0U);
#if defined(EPIC_INPUT_JPEG)
    const bool is_jpeg = (decoded != NULL) && ((decoded->header.flags & LV_IMAGE_FLAGS_JPEG) != 0U);
#else
    const bool is_jpeg = false;
#endif

    const lv_draw_buf_cpu_t * decoded_cpu = decoded ? lv_draw_buf_cpu_get(decoded) : NULL;
    if(decoded_cpu == NULL || decoded_cpu->data == NULL) {
        return;
    }

    if(draw_dsc->clip_radius != 0 || draw_dsc->blend_mode != LV_BLEND_MODE_NORMAL) {
        return;
    }

    src_buf = decoded_cpu->data;
    cf = decoded->header.cf;

    if(is_ezip || is_jpeg) {
        img_total_width = decoded->header.w;
    }
    else {
        img_total_width = lv_epic_stride_to_width(decoded->header.stride, cf);
    }

    EPIC_LayerConfigTypeDef input_layers[4];
    EPIC_LayerConfigTypeDef output_layer;
    uint8_t input_layer_cnt = 2;

    lv_area_t effective_clip = *clipped_img_area;
#ifdef EPIC_SUPPORT_MASK
    lv_image_decoder_dsc_t mask_decoder_dsc;
    bool mask_decoder_opened = false;
    bool has_bitmap_mask = false;
    lv_area_t mask_area = {0};
    const uint8_t * mask_buf = NULL;
    uint32_t mask_stride = 0;

    if(draw_dsc->bitmap_mask_src != NULL && cf != LV_COLOR_FORMAT_RGB565A8) {
        const lv_image_dsc_t * mask_dsc = draw_dsc->bitmap_mask_src;
        const lv_area_t * image_area = lv_area_get_width(&draw_dsc->image_area) < 0 ? img_coords : &draw_dsc->image_area;

        if(lv_image_src_get_type(mask_dsc) == LV_IMAGE_SRC_VARIABLE &&
           (mask_dsc->header.cf == LV_COLOR_FORMAT_A8 || mask_dsc->header.cf == LV_COLOR_FORMAT_L8) &&
           mask_dsc->data != NULL) {
            const lv_image_header_t * header = &mask_dsc->header;
            lv_area_set(&mask_area, 0, 0, header->w - 1, header->h - 1);
            lv_area_align(image_area, &mask_area, LV_ALIGN_CENTER, 0, 0);
            mask_buf = mask_dsc->data;
            mask_stride = header->stride ? header->stride : header->w;
            has_bitmap_mask = true;
        }
        else if(lv_image_decoder_open(&mask_decoder_dsc, draw_dsc->bitmap_mask_src,
                                      lv_display_get_draw_buf_interface(layer->display), NULL) == LV_RESULT_OK) {
            mask_decoder_opened = true;
            const lv_draw_buf_t * mask_img = mask_decoder_dsc.decoded;
            const lv_draw_buf_cpu_t * mask_cpu = mask_img ? lv_draw_buf_cpu_get(mask_img) : NULL;
            if(mask_cpu != NULL && mask_cpu->data != NULL &&
               (mask_img->header.cf == LV_COLOR_FORMAT_A8 || mask_img->header.cf == LV_COLOR_FORMAT_L8)) {
                lv_area_set(&mask_area, 0, 0, mask_img->header.w - 1, mask_img->header.h - 1);
                lv_area_align(image_area, &mask_area, LV_ALIGN_CENTER, 0, 0);
                mask_buf = mask_cpu->data;
                mask_stride = mask_img->header.stride ? mask_img->header.stride : mask_img->header.w;
                has_bitmap_mask = true;
            }
        }

        /* Pixels outside a centered bitmap mask are transparent in LVGL, while
         * EPIC only masks inside MASK_TL..MASK_BR. Clip the output to mask_area.
         * If the mask could not be decoded, continue unmasked to match SW. */
        if(has_bitmap_mask && !lv_area_intersect(&effective_clip, &effective_clip, &mask_area)) {
            if(mask_decoder_opened) {
                lv_image_decoder_close(&mask_decoder_dsc);
            }
            return;
        }
    }
#endif

    if(lv_epic_setup_layers(&input_layers[0], &output_layer, layer, &effective_clip, &effective_clip)) {
#ifdef EPIC_SUPPORT_MASK
        if(mask_decoder_opened) {
            lv_image_decoder_close(&mask_decoder_dsc);
        }
#endif
        return;
    }

    int32_t angle = draw_dsc->rotation % 3600;
    if(angle < 0) {
        angle += 3600;
    }

    HAL_EPIC_LayerConfigInit(&input_layers[1]);
    input_layers[1].transform_cfg.angle = (uint16_t)angle;
    input_layers[1].transform_cfg.pivot_x = draw_dsc->pivot.x;
    input_layers[1].transform_cfg.pivot_y = draw_dsc->pivot.y;
    input_layers[1].transform_cfg.scale_x = LV_SCALE_NONE * EPIC_INPUT_SCALE_NONE / (uint32_t)draw_dsc->scale_x;
    input_layers[1].transform_cfg.scale_y = LV_SCALE_NONE * EPIC_INPUT_SCALE_NONE / (uint32_t)draw_dsc->scale_y;
    input_layers[1].alpha = draw_dsc->opa;
    input_layers[1].x_offset = img_coords->x1;
    input_layers[1].y_offset = img_coords->y1;

    if(is_ezip) {
        input_layers[1].color_mode = EPIC_INPUT_EZIP;
    }
#if defined(EPIC_INPUT_JPEG)
    else if(is_jpeg) {
        input_layers[1].color_mode = EPIC_INPUT_JPEG;
    }
#endif
    else {
        input_layers[1].color_mode = lv_img_cf_to_epic_cf(cf);
    }

    input_layers[1].data = (uint8_t *)src_buf;
    input_layers[1].data_size = decoded_cpu->data_size;
    input_layers[1].width = lv_area_get_width(img_coords);
    input_layers[1].height = lv_area_get_height(img_coords);
    input_layers[1].total_width = img_total_width;

#ifdef EPIC_SUPPORT_A8
    if(input_layers[1].color_mode == EPIC_INPUT_A8) {
        input_layers[1].color_en = true;
        input_layers[1].color_r = sup->alpha_color.red;
        input_layers[1].color_g = sup->alpha_color.green;
        input_layers[1].color_b = sup->alpha_color.blue;
        input_layers[1].ax_mode = ALPHA_BLEND_RGBCOLOR;
    }
    else
#endif
#ifdef EPIC_SUPPORT_L8
        if(input_layers[1].color_mode == EPIC_INPUT_L8) {
            input_layers[1].lookup_table = (uint8_t *)decoder_dsc->palette;
            input_layers[1].color_en = false;
        }
        else
#endif
        {
            input_layers[1].color_en = false;
        }

#ifdef EPIC_SUPPORT_MASK
    if(cf == LV_COLOR_FORMAT_RGB565A8) {
        /* Multiply the A8 plane with the RGB565 layer opacity via ALPHA_BLEND_MASK
         * so draw_dsc->opa is preserved. */
        HAL_EPIC_LayerConfigInit(&input_layers[input_layer_cnt]);
        input_layers[input_layer_cnt].alpha = LV_OPA_COVER;
        input_layers[input_layer_cnt].x_offset = img_coords->x1;
        input_layers[input_layer_cnt].y_offset = img_coords->y1;
        input_layers[input_layer_cnt].color_mode = EPIC_INPUT_A8;
        input_layers[input_layer_cnt].data = ((uint8_t *)src_buf) + decoded->header.h * decoded->header.stride;
        input_layers[input_layer_cnt].ax_mode = ALPHA_BLEND_MASK;
        input_layers[input_layer_cnt].width = lv_area_get_width(img_coords);
        input_layers[input_layer_cnt].height = lv_area_get_height(img_coords);
        input_layers[input_layer_cnt].total_width = decoded->header.stride / 2;
        input_layer_cnt++;
    }
    else if(has_bitmap_mask) {
        HAL_EPIC_LayerConfigInit(&input_layers[input_layer_cnt]);
        input_layers[input_layer_cnt].alpha = LV_OPA_COVER;
        input_layers[input_layer_cnt].x_offset = mask_area.x1;
        input_layers[input_layer_cnt].y_offset = mask_area.y1;
        input_layers[input_layer_cnt].color_mode = EPIC_INPUT_A8;
        input_layers[input_layer_cnt].data = (uint8_t *)mask_buf;
        input_layers[input_layer_cnt].ax_mode = ALPHA_BLEND_MASK;
        input_layers[input_layer_cnt].width = lv_area_get_width(&mask_area);
        input_layers[input_layer_cnt].height = lv_area_get_height(&mask_area);
        input_layers[input_layer_cnt].total_width = (uint16_t)mask_stride;
        input_layer_cnt++;
    }
#endif

    (void)lv_epic_blend(input_layers, input_layer_cnt, &output_layer);

#ifdef EPIC_SUPPORT_MASK
    if(mask_decoder_opened) {
        lv_image_decoder_close(&mask_decoder_dsc);
    }
#endif
}

#endif /*LV_USE_SIFLI_EPIC*/
