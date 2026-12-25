/**
 * @file lv_draw_sifli_epic.c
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
#include "../../sw/lv_draw_sw_private.h"
#include "../../lv_draw_image_private.h"

#if LV_USE_SIFLI_EPIC
#include "lv_sifli_epic_utils.h"
#include "lv_sifli_epic_cfg.h"
#include "../../../display/lv_display_private.h"

/*********************
 *      DEFINES
 *********************/


/**********************
 *      TYPEDEFS
 **********************/

/**********************
 *  STATIC PROTOTYPES
 **********************/

/**
 * Tell whether EPIC can draw on a layer.
 * @param layer Target layer
 * @return true if the layer's color format is supported
 */
static bool _epic_layer_supported(const lv_layer_t * layer);

/**
 * Tell whether EPIC can draw a descriptor on a layer.
 * @param draw_unit Draw unit
 * @param layer Target layer
 * @param dsc Draw descriptor
 * @return true if EPIC can draw it
 */
static bool _epic_can_draw_fill(lv_draw_unit_t * draw_unit, lv_layer_t * layer, const lv_draw_fill_dsc_t * dsc);
static bool _epic_can_draw_border(lv_draw_unit_t * draw_unit, lv_layer_t * layer, const lv_draw_border_dsc_t * dsc);
static bool _epic_can_draw_label(lv_draw_unit_t * draw_unit, lv_layer_t * layer, const lv_draw_label_dsc_t * dsc);
static bool _epic_can_draw_img(lv_draw_unit_t * draw_unit, lv_layer_t * layer, const lv_draw_image_dsc_t * dsc);
static bool _epic_can_draw_layer(lv_draw_unit_t * draw_unit, lv_layer_t * layer, const lv_draw_image_dsc_t * dsc);

/**
 * Wait for EPIC to finish the current operation.
 * @param draw_unit Draw unit
 * @return 1 on success
 */
static int32_t _epic_wait_for_finish(lv_draw_unit_t * draw_unit);

static bool _epic_draw_begin(const lv_area_t * clip_area, const lv_area_t * area);
static void _epic_draw_end(void);

static void _epic_draw_fill(lv_draw_unit_t * draw_unit, lv_layer_t * layer, const lv_area_t * clip_area,
                            const lv_draw_fill_dsc_t * dsc, const lv_area_t * coords);
static void _epic_draw_border(lv_draw_unit_t * draw_unit, lv_layer_t * layer, const lv_area_t * clip_area,
                              const lv_draw_border_dsc_t * dsc, const lv_area_t * coords);
static void _epic_draw_label(lv_draw_unit_t * draw_unit, lv_layer_t * layer, const lv_area_t * clip_area,
                             const lv_draw_label_dsc_t * dsc, const lv_area_t * coords);
static void _epic_draw_image(lv_draw_unit_t * draw_unit, lv_layer_t * layer, const lv_area_t * clip_area,
                             const lv_draw_image_dsc_t * dsc, const lv_area_t * coords);
static void _epic_draw_layer(lv_draw_unit_t * draw_unit, lv_layer_t * layer, const lv_area_t * clip_area,
                             const lv_draw_image_dsc_t * dsc, const lv_area_t * coords);

/**********************
 *  STATIC VARIABLES
 **********************/

static const lv_draw_unit_draw_cbs_t draw_cbs = {
    .draw_fill_cb = _epic_draw_fill,
    .can_draw_fill_cb = _epic_can_draw_fill,
    .draw_border_cb = _epic_draw_border,
    .can_draw_border_cb = _epic_can_draw_border,
    .draw_label_cb = _epic_draw_label,
    .can_draw_label_cb = _epic_can_draw_label,
    .draw_image_cb = _epic_draw_image,
    .can_draw_image_cb = _epic_can_draw_img,
    .draw_layer_cb = _epic_draw_layer,
    .can_draw_layer_cb = _epic_can_draw_layer,
};

static bool epic_draw_unit_initialized = false;
/**********************
 *      MACROS
 **********************/


/* Vector glyphs are not handled by the EPIC label path below. */
static bool _epic_label_has_vector_glyph(const lv_draw_label_dsc_t * draw_dsc)
{
#if LV_USE_FREETYPE && LV_USE_VECTOR_GRAPHIC && LV_USE_THORVG
    if(draw_dsc == NULL || draw_dsc->font == NULL || draw_dsc->text == NULL || draw_dsc->text[0] == '\0') {
        return false;
    }

    lv_font_glyph_dsc_t glyph_dsc;
    uint32_t txt_ofs = 0;
    uint32_t max_len = draw_dsc->text_length;

    while(max_len == 0U || txt_ofs < max_len) {
        uint32_t letter = lv_text_encoded_next(draw_dsc->text, &txt_ofs);
        if(letter == '\0') {
            break;
        }
        if(lv_font_get_glyph_dsc(draw_dsc->font, &glyph_dsc, letter, '\0') &&
           glyph_dsc.format == LV_FONT_GLYPH_FORMAT_VECTOR) {
            return true;
        }
    }
#else
    LV_UNUSED(draw_dsc);
#endif

    return false;
}

/**********************
 *   GLOBAL FUNCTIONS
 **********************/

void lv_draw_sifli_epic_init(void)
{
    if(epic_draw_unit_initialized) {
        return;
    }

    /* Initialize EPIC hardware */
    lv_epic_init();
    if(!lv_epic_is_initialized()) {
        return;
    }

    /* Create EPIC draw unit */
    lv_draw_sifli_epic_unit_t * draw_epic_unit = lv_draw_create_unit(sizeof(lv_draw_sifli_epic_unit_t));
    lv_draw_buf_epic_init_interface(draw_epic_unit);
    draw_epic_unit->base_unit.buf_ifc = &draw_epic_unit->buf_ifc;
    draw_epic_unit->base_unit.name = "SiFli_EPIC";
    draw_epic_unit->base_unit.draw_cbs = &draw_cbs;
    draw_epic_unit->base_unit.fallback = lv_draw_sw_get_draw_unit();
    draw_epic_unit->base_unit.wait_for_finish_cb = _epic_wait_for_finish;

    epic_draw_unit_initialized = true;
}

void lv_draw_sifli_epic_deinit(void)
{
    if(!epic_draw_unit_initialized) {
        return;
    }

    lv_epic_deinit();
    epic_draw_unit_initialized = false;
}

/**********************
 *   STATIC FUNCTIONS
 **********************/

static bool _epic_layer_supported(const lv_layer_t * layer)
{
    if(layer == NULL) {
        return false;
    }

    /* The layer is EPIC's output (and its background input), so only formats
     * EPIC can write are allowed here. lv_epic_cf_supported() lists formats
     * EPIC can read: A8 (e.g. drop shadow layers), L8, I8, and RGB565A8 layers
     * must stay with the SW renderer. XRGB8888 is excluded because EPIC reads
     * XRGB8888 as ARGB8888 while SW leaves the X byte 0x00 on cleared buffers. */
    switch(layer->color_format) {
        case LV_COLOR_FORMAT_RGB565:
        case LV_COLOR_FORMAT_RGB888:
        case LV_COLOR_FORMAT_ARGB8888:
        case LV_COLOR_FORMAT_ARGB8565:
            return true;
        default:
            return false;
    }
}

static bool _epic_scale_supported(int32_t scale)
{
    if(scale <= 0) {
        return false;
    }

    uint32_t epic_scale = ((uint32_t)LV_SCALE_NONE * EPIC_INPUT_SCALE_NONE) / (uint32_t)scale;
    if(epic_scale == 0U) {
        return false;
    }

#if defined(EPIC_VL_SCALE_RATIO_XPITCH_MAX)
#if defined(SF32LB55X)
    if(epic_scale > EPIC_VL_SCALE_RATIO_XPITCH_MAX) {
        return false;
    }
#else
    if(((uint64_t)epic_scale << 6) > EPIC_VL_SCALE_RATIO_XPITCH_MAX) {
        return false;
    }
#endif
#endif

    return true;
}

/* LVGL scales an image in its own axes and then rotates it; EPIC only matches
 * that with uniform scale, no skew, and pitch within hardware limits. */
static bool _epic_transform_supported(const lv_draw_image_dsc_t * dsc)
{
    if(dsc->skew_x != 0 || dsc->skew_y != 0) {
        return false;
    }

    if(!_epic_scale_supported(dsc->scale_x) || !_epic_scale_supported(dsc->scale_y)) {
        return false;
    }

    return dsc->rotation == 0 || dsc->scale_x == dsc->scale_y;
}

static bool _epic_bitmap_mask_supported(const lv_draw_image_dsc_t * dsc, lv_color_format_t src_cf, bool has_transform)
{
    if(dsc->bitmap_mask_src == NULL) {
        return true;
    }

#ifdef EPIC_SUPPORT_MASK
    /* LVGL masks layers before rotating/scaling; EPIC's single mask unit is
     * screen-aligned and cannot be shared with RGB565A8's alpha plane. */
    if(has_transform || src_cf == LV_COLOR_FORMAT_RGB565A8) {
        return false;
    }

    lv_image_header_t mask_header;
    if(lv_image_decoder_get_info(dsc->bitmap_mask_src, &mask_header) != LV_RESULT_OK) {
        return false;
    }

    return mask_header.cf == LV_COLOR_FORMAT_A8 || mask_header.cf == LV_COLOR_FORMAT_L8;
#else
    LV_UNUSED(src_cf);
    LV_UNUSED(has_transform);
    return false;
#endif
}

static bool _epic_can_draw_fill(lv_draw_unit_t * draw_unit, lv_layer_t * layer, const lv_draw_fill_dsc_t * dsc)
{
    LV_UNUSED(draw_unit);

    if(!_epic_layer_supported(layer)) {
        return false;
    }

    /* EPIC doesn't support rounded corners. HAL_EPIC_FillGrad_IT cannot preserve
     * stop positions across clipped/PARTIAL strips and blends over uninitialized
     * destination pixels on opaque fills, so defer gradients to SW. */
    if(dsc->radius != 0 || dsc->grad.dir != LV_GRAD_DIR_NONE) {
        return false;
    }

#ifndef EPIC_SUPPORT_MONOCHROME_LAYER
    if(dsc->opa < LV_OPA_MAX && lv_color_format_has_alpha(layer->color_format)) {
        return false;
    }
#endif

    return true;
}

static bool _epic_can_draw_border(lv_draw_unit_t * draw_unit, lv_layer_t * layer, const lv_draw_border_dsc_t * dsc)
{
    LV_UNUSED(draw_unit);

    if(!_epic_layer_supported(layer) || dsc->radius != 0) {
        return false;
    }

#ifndef EPIC_SUPPORT_MONOCHROME_LAYER
    if(dsc->opa < LV_OPA_MAX && lv_color_format_has_alpha(layer->color_format)) {
        return false;
    }
#endif

    return true;
}

static bool _epic_can_draw_label(lv_draw_unit_t * draw_unit, lv_layer_t * layer, const lv_draw_label_dsc_t * dsc)
{
    LV_UNUSED(draw_unit);

#ifdef EPIC_SUPPORT_A8
    if(!_epic_layer_supported(layer)) {
        return false;
    }

#ifndef EPIC_SUPPORT_MONOCHROME_LAYER
    /* Label decorations, selection backgrounds, and placeholder borders use
     * EPIC fill/border helpers directly. */
    if(dsc->opa < LV_OPA_MAX && lv_color_format_has_alpha(layer->color_format)) {
        return false;
    }
#endif

    if(dsc->font == NULL || dsc->text == NULL || dsc->text[0] == '\0') {
        return false;
    }

    if(dsc->outline_stroke_width > 0 && dsc->outline_stroke_opa > LV_OPA_MIN) {
        return false;
    }

    return !_epic_label_has_vector_glyph(dsc);
#else
    LV_UNUSED(layer);
    LV_UNUSED(dsc);
    return false;
#endif
}

static bool _epic_can_draw_img(lv_draw_unit_t * draw_unit, lv_layer_t * layer, const lv_draw_image_dsc_t * dsc)
{
    LV_UNUSED(draw_unit);

    if(!_epic_layer_supported(layer)) {
        return false;
    }

    if(dsc->src == NULL) {
        return false;
    }

    if(dsc->clip_radius != 0 || dsc->blend_mode != LV_BLEND_MODE_NORMAL || dsc->colorkey != NULL) {
        return false;
    }

    /* Check if recolor is used */
    if(dsc->recolor_opa != LV_OPA_TRANSP) {
        return false;
    }

    /* Check if transform is used */
    bool has_transform = (dsc->rotation != 0 ||
                          dsc->scale_x != LV_SCALE_NONE ||
                          dsc->scale_y != LV_SCALE_NONE);

    /* Check color format support */
    if(!lv_epic_cf_supported(dsc->header.cf, dsc->header.flags)) {
        return false;
    }

    /* Premultiplied sources would be blended as straight alpha */
    if(dsc->header.flags & LV_IMAGE_FLAGS_PREMULTIPLIED) {
        return false;
    }

    /* Dynamic/canvas XRGB8888 draw buffers may have 0x00 in the unused X byte */
    if(dsc->header.cf == LV_COLOR_FORMAT_XRGB8888 && lv_image_src_get_type(dsc->src) == LV_IMAGE_SRC_DRAW_BUF) {
        return false;
    }

    if(!_epic_transform_supported(dsc)) {
        return false;
    }

    if(!_epic_bitmap_mask_supported(dsc, dsc->header.cf, has_transform)) {
        return false;
    }

    if(dsc->rotation != 0) {
        if((dsc->header.flags & (LV_IMAGE_FLAGS_EZIP | LV_IMAGE_FLAGS_JPEG)) != 0U) {
            return false;
        }
        if(dsc->header.cf == LV_COLOR_FORMAT_I420 ||
           dsc->header.cf == LV_COLOR_FORMAT_YUY2 ||
           dsc->header.cf == LV_COLOR_FORMAT_UYVY) {
            return false;
        }
    }

    /* RGB565A8 with transform is not supported */
    return !((LV_COLOR_FORMAT_RGB565A8 == dsc->header.cf) && has_transform);
}

static bool _epic_can_draw_layer(lv_draw_unit_t * draw_unit, lv_layer_t * layer, const lv_draw_image_dsc_t * dsc)
{
    LV_UNUSED(draw_unit);

    if(!_epic_layer_supported(layer)) {
        return false;
    }

    const lv_layer_t * layer_to_draw = dsc->src;

    if(layer_to_draw == NULL || layer_to_draw->draw_buf == NULL) {
        return false;
    }

    /* Same limits as for images: the layer is drawn through the image path */
    if(dsc->blend_mode != LV_BLEND_MODE_NORMAL || dsc->clip_radius != 0 ||
       dsc->recolor_opa != LV_OPA_TRANSP || dsc->colorkey != NULL) {
        return false;
    }

    if(layer_to_draw->color_format == LV_COLOR_FORMAT_XRGB8888 ||
       lv_draw_buf_has_flag(layer_to_draw->draw_buf, LV_IMAGE_FLAGS_PREMULTIPLIED)) {
        return false;
    }

    if(!_epic_transform_supported(dsc)) {
        return false;
    }

    /* Check if transform is used */
    bool has_transform = (dsc->rotation != 0 ||
                          dsc->scale_x != LV_SCALE_NONE ||
                          dsc->scale_y != LV_SCALE_NONE);

    /* Check color format support */
    if(!lv_epic_cf_supported(layer_to_draw->color_format, 0)) {
        return false;
    }

    if(!_epic_bitmap_mask_supported(dsc, layer_to_draw->color_format, has_transform)) {
        return false;
    }

    /* RGB565A8 with transform is not supported */
    return !((LV_COLOR_FORMAT_RGB565A8 == layer_to_draw->color_format) && has_transform);
}

static int32_t _epic_wait_for_finish(lv_draw_unit_t * draw_unit)
{
    LV_UNUSED(draw_unit);
    lv_epic_wait();
    return 1;
}

/**
 * Skip draws the clip area hides. The CPU's writes are already in memory: unmapping cleaned them.
 * @return false if `area` is fully clipped
 */
static bool _epic_draw_begin(const lv_area_t * clip_area, const lv_area_t * area)
{
    lv_area_t draw_area;
    return lv_area_intersect(&draw_area, area, clip_area);
}

/**
 * Wait for EPIC, so the draw is complete when it returns
 */
static void _epic_draw_end(void)
{
    lv_epic_wait();
}

static void _epic_draw_fill(lv_draw_unit_t * draw_unit, lv_layer_t * layer, const lv_area_t * clip_area,
                            const lv_draw_fill_dsc_t * dsc, const lv_area_t * coords)
{
    if(!_epic_draw_begin(clip_area, coords)) return;
    lv_draw_sifli_epic_fill(draw_unit, layer, clip_area, dsc, coords);
    _epic_draw_end();
}

static void _epic_draw_border(lv_draw_unit_t * draw_unit, lv_layer_t * layer, const lv_area_t * clip_area,
                              const lv_draw_border_dsc_t * dsc, const lv_area_t * coords)
{
    if(!_epic_draw_begin(clip_area, coords)) return;
    lv_draw_sifli_epic_border(draw_unit, layer, clip_area, dsc, coords);
    _epic_draw_end();
}

static void _epic_draw_label(lv_draw_unit_t * draw_unit, lv_layer_t * layer, const lv_area_t * clip_area,
                             const lv_draw_label_dsc_t * dsc, const lv_area_t * coords)
{
    if(!_epic_draw_begin(clip_area, coords)) return;
    lv_draw_sifli_epic_label(draw_unit, layer, clip_area, dsc, coords);
    _epic_draw_end();
}

static void _epic_draw_image(lv_draw_unit_t * draw_unit, lv_layer_t * layer, const lv_area_t * clip_area,
                             const lv_draw_image_dsc_t * dsc, const lv_area_t * coords)
{
    lv_area_t area;
    lv_draw_image_get_transformed_area(&area, dsc, coords);
    if(!_epic_draw_begin(clip_area, &area)) return;
    lv_draw_sifli_epic_img(draw_unit, layer, clip_area, dsc, coords);
    _epic_draw_end();
}

static void _epic_draw_layer(lv_draw_unit_t * draw_unit, lv_layer_t * layer, const lv_area_t * clip_area,
                             const lv_draw_image_dsc_t * dsc, const lv_area_t * coords)
{
    lv_area_t area;
    lv_draw_image_get_transformed_area(&area, dsc, coords);
    if(!_epic_draw_begin(clip_area, &area)) return;
    lv_draw_sifli_epic_layer(draw_unit, layer, clip_area, dsc, coords);
    _epic_draw_end();
}

#endif /*LV_USE_SIFLI_EPIC*/
