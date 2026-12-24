/**
 * @file lv_draw_image.c
 *
 */

/*********************
 *      INCLUDES
 *********************/

#include "lv_draw_image_private.h"
#include "../misc/lv_area_private.h"
#include "../image/lv_image_decoder_private.h"
#include "lv_draw_private.h"
#include "../core/lv_obj_private.h"

/*********************
 *      DEFINES
 *********************/

/**********************
 *      TYPEDEFS
 **********************/

/**********************
 *  STATIC PROTOTYPES
 **********************/

static void img_decode_and_draw(lv_layer_t * layer, const lv_draw_image_dsc_t * draw_dsc,
                                lv_image_decoder_dsc_t * decoder_dsc, lv_area_t * relative_decoded_area,
                                const lv_area_t * img_area, const lv_area_t * clipped_img_area,
                                lv_draw_image_core_cb draw_core_cb, void * user_data);

/**********************
 *  STATIC VARIABLES
 **********************/

/**********************
 *      MACROS
 **********************/

/**********************
 *   GLOBAL FUNCTIONS
 **********************/

void lv_draw_image_dsc_init(lv_draw_image_dsc_t * dsc)
{
    LV_CHECK_ARG(dsc != NULL, return);

    lv_memzero(dsc, sizeof(lv_draw_image_dsc_t));
    dsc->recolor = lv_color_black();
    dsc->opa = LV_OPA_COVER;
    dsc->scale_x = LV_SCALE_NONE;
    dsc->scale_y = LV_SCALE_NONE;
    dsc->antialias = LV_COLOR_DEPTH > 8 ? 1 : 0;
    dsc->image_area.x2 = LV_COORD_MIN;   /*Indicate invalid area by default by setting a negative size*/
    dsc->base.dsc_size = sizeof(lv_draw_image_dsc_t);
}

lv_draw_image_dsc_t * lv_draw_dsc_get_image_dsc(lv_draw_dsc_t * dsc)
{
    LV_CHECK_ARG(dsc != NULL, return NULL);
    LV_CHECK_ARG(dsc->type == LV_DRAW_DSC_TYPE_IMAGE, return NULL);

    return (lv_draw_image_dsc_t *)dsc;
}

void lv_draw_layer(lv_layer_t * layer, const lv_draw_image_dsc_t * dsc, const lv_area_t * coords)
{
    LV_CHECK_ARG(layer != NULL, return);
    LV_CHECK_ARG(dsc != NULL, return);
    LV_CHECK_ARG(coords != NULL, return);

    /*The child layer is consumed here: delete it even if it's not drawn*/
    lv_layer_t * layer_to_draw = (lv_layer_t *)dsc->src;

    if(dsc->scale_x <= 0 || dsc->scale_y <= 0) {
        /* NOT draw if scale is negative or zero */
        lv_draw_layer_delete(layer_to_draw);
        return;
    }

    LV_PROFILER_DRAW_BEGIN;

    lv_draw_image_dsc_t local = *dsc;

    /*If the image_area is not set assume that it's the same as the rendering area */
    if(local.image_area.x2 == LV_COORD_MIN) {
        local.image_area = *coords;
    }

    lv_draw_dsc_submit(&local.base, LV_DRAW_DSC_TYPE_LAYER, layer, coords);

    /*The layer has been blended (or dropped), so it's not needed anymore*/
    lv_draw_layer_delete(layer_to_draw);

    LV_PROFILER_DRAW_END;
}

void lv_draw_image(lv_layer_t * layer, const lv_draw_image_dsc_t * dsc, const lv_area_t * coords)
{
    LV_CHECK_ARG(layer != NULL, return);
    LV_CHECK_ARG(dsc != NULL, return);
    LV_CHECK_ARG(coords != NULL, return);

    if(dsc->src == NULL) {
        LV_LOG_WARN("Image draw: src is NULL");
        return;
    }
    if(dsc->opa <= LV_OPA_MIN) return;

    if(dsc->scale_x <= 0 || dsc->scale_y <= 0) {
        /* NOT draw if scale is negative or zero */
        return;
    }

    LV_PROFILER_DRAW_BEGIN;

    if(dsc->base.drop_shadow_opa) {
        lv_layer_t * ds_layer = lv_draw_layer_create_drop_shadow(layer, &dsc->base, coords);
        if(ds_layer) {
            lv_draw_image_dsc_t ds_dsc = *dsc;
            ds_dsc.base.drop_shadow_opa = 0; /*Disable drop shadow so rendering below will render plain image*/
            lv_draw_image(ds_layer, &ds_dsc, coords);
            lv_draw_layer_finish_drop_shadow(ds_layer, &dsc->base);
        }
    }

    lv_draw_image_dsc_t new_image_dsc;
    lv_memcpy(&new_image_dsc, dsc, sizeof(*dsc));
    lv_result_t res = lv_image_decoder_get_info(new_image_dsc.src, &new_image_dsc.header);
    if(res != LV_RESULT_OK) {
        LV_LOG_WARN("Couldn't get info about the image");
        LV_PROFILER_DRAW_END;
        return;
    }

    /*If the image_area is not set assume that it's the same as the rendering area */
    if(new_image_dsc.image_area.x2 == LV_COORD_MIN) {
        new_image_dsc.image_area = *coords;
    }

    /*Typical case, draw the image as bitmap*/
    if(!(new_image_dsc.header.flags & LV_IMAGE_FLAGS_CUSTOM_DRAW)) {
        lv_draw_dsc_submit(&new_image_dsc.base, LV_DRAW_DSC_TYPE_IMAGE, layer, coords);
    }
    /*Use a custom draw callback*/
    else {

        lv_image_decoder_dsc_t decoder_dsc;
        const lv_draw_buf_interface_t * ifc = lv_display_get_draw_buf_interface(layer->display);
        res = lv_image_decoder_open(&decoder_dsc, new_image_dsc.src, ifc, NULL);
        if(res != LV_RESULT_OK) {
            LV_LOG_ERROR("Failed to open image");
            LV_PROFILER_DRAW_END;
            return;
        }

        if(decoder_dsc.decoder && decoder_dsc.decoder->custom_draw_cb) {
            lv_area_t transformed_coords;
            lv_image_buf_get_transformed_area(&transformed_coords,
                                              new_image_dsc.header.w, new_image_dsc.header.h,
                                              dsc->rotation, dsc->scale_x, dsc->scale_y, &dsc->pivot);
            lv_area_move(&transformed_coords, coords->x1, coords->y1);

            /*Clip like bitmap images: the layer's clip area includes the extra draw size of the transform*/
            lv_area_t clip_area = layer->buf_area;
            if(lv_area_intersect(&clip_area, &clip_area, &transformed_coords)) {
                if(lv_area_intersect(&clip_area, &clip_area, &layer->_clip_area)) {
                    decoder_dsc.decoder->custom_draw_cb(layer, &decoder_dsc, &transformed_coords,
                                                        &new_image_dsc, &clip_area);
                }
            }
        }

        lv_image_decoder_close(&decoder_dsc);
    }

    LV_PROFILER_DRAW_END;
}

lv_image_src_t lv_image_src_get_type(const void * src)
{
    if(src == NULL) {
        return LV_IMAGE_SRC_UNKNOWN;
    }

    const uint8_t first_byte = *(const uint8_t *)src;

    /*The first byte shows the type of the image source*/
    if(first_byte >= 0x20 && first_byte <= 0x7F) {
        return LV_IMAGE_SRC_FILE; /*If it's an ASCII character then it's file name*/
    }

    if(first_byte >= 0x80) {
        return LV_IMAGE_SRC_SYMBOL; /*Symbols begins after 0x7F*/
    }

    /**
     * Only LV_IMAGE_HEADER_MAGIC, LV_DRAW_BUF_HEADER_MAGIC and LV_IMAGE_HEADER_LEGACY are valid.
     * Any other value indicates a freed or corrupted buffer.
     */
    if(first_byte == LV_DRAW_BUF_HEADER_MAGIC) {
        return LV_IMAGE_SRC_DRAW_BUF;
    }

    if(first_byte == LV_IMAGE_HEADER_MAGIC || first_byte == LV_IMAGE_HEADER_LEGACY) {
        return LV_IMAGE_SRC_VARIABLE;
    }

    LV_LOG_ERROR("image src %p invalid magic: 0x%02X", src, first_byte);
    return LV_IMAGE_SRC_UNKNOWN;
}

void lv_draw_image_normal_helper(lv_layer_t * layer, const lv_area_t * clip_area, const lv_draw_image_dsc_t * draw_dsc,
                                 const lv_area_t * coords, lv_draw_image_core_cb draw_core_cb,
                                 const lv_image_decoder_args_t * decoder_args, void * user_data)
{
    if(draw_core_cb == NULL) {
        LV_LOG_WARN("draw_core_cb is NULL");
        return;
    }

    lv_area_t draw_area;
    draw_area = *coords;
    if(draw_dsc->rotation || draw_dsc->scale_x != LV_SCALE_NONE || draw_dsc->scale_y != LV_SCALE_NONE) {
        int32_t w = lv_area_get_width(coords);
        int32_t h = lv_area_get_height(coords);

        lv_image_buf_get_transformed_area(&draw_area, w, h, draw_dsc->rotation, draw_dsc->scale_x, draw_dsc->scale_y,
                                          &draw_dsc->pivot);

        draw_area.x1 += coords->x1;
        draw_area.y1 += coords->y1;
        draw_area.x2 += coords->x1;
        draw_area.y2 += coords->y1;
    }

    lv_area_t clipped_img_area;
    if(!lv_area_intersect(&clipped_img_area, &draw_area, clip_area)) {
        return;
    }

    /*Scaling and rotation need the whole image. Ask streaming decoders to decode it in `open`.*/
    lv_image_decoder_args_t args_buf;
    if(draw_dsc->rotation != 0 || draw_dsc->scale_x != LV_SCALE_NONE || draw_dsc->scale_y != LV_SCALE_NONE) {
        if(decoder_args) {
            args_buf = *decoder_args;
        }
        else {
            /*Keep the defaults that `lv_image_decoder_open` uses when no arguments are passed*/
            lv_memzero(&args_buf, sizeof(args_buf));
            args_buf.stride_align = LV_DRAW_BUF_STRIDE_ALIGN != 1;
        }
        args_buf.full_decode = true;
        decoder_args = &args_buf;
    }

    lv_image_decoder_dsc_t decoder_dsc;
    const lv_draw_buf_interface_t * ifc = lv_display_get_draw_buf_interface(layer->display);
    lv_result_t res = lv_image_decoder_open(&decoder_dsc, draw_dsc->src, ifc, decoder_args);
    if(res != LV_RESULT_OK) {
        LV_LOG_ERROR("Failed to open image");
        return;
    }

    img_decode_and_draw(layer, draw_dsc, &decoder_dsc, NULL, coords, &clipped_img_area, draw_core_cb, user_data);

    lv_image_decoder_close(&decoder_dsc);
}

void lv_draw_image_tiled_helper(lv_layer_t * layer, const lv_area_t * clip_area, const lv_draw_image_dsc_t * draw_dsc,
                                const lv_area_t * coords, lv_draw_image_core_cb draw_core_cb,
                                const lv_image_decoder_args_t * decoder_args, void * user_data)
{
    if(draw_core_cb == NULL) {
        LV_LOG_WARN("draw_core_cb is NULL");
        return;
    }

    /*Scaling and rotation need the whole image. Ask streaming decoders to decode it in `open`.*/
    lv_image_decoder_args_t args_buf;
    if(draw_dsc->rotation != 0 || draw_dsc->scale_x != LV_SCALE_NONE || draw_dsc->scale_y != LV_SCALE_NONE) {
        if(decoder_args) {
            args_buf = *decoder_args;
        }
        else {
            /*Keep the defaults that `lv_image_decoder_open` uses when no arguments are passed*/
            lv_memzero(&args_buf, sizeof(args_buf));
            args_buf.stride_align = LV_DRAW_BUF_STRIDE_ALIGN != 1;
        }
        args_buf.full_decode = true;
        decoder_args = &args_buf;
    }

    lv_image_decoder_dsc_t decoder_dsc;
    const lv_draw_buf_interface_t * ifc = lv_display_get_draw_buf_interface(layer->display);
    lv_result_t res = lv_image_decoder_open(&decoder_dsc, draw_dsc->src, ifc, decoder_args);
    if(res != LV_RESULT_OK) {
        LV_LOG_ERROR("Failed to open image");
        return;
    }

    int32_t img_w = draw_dsc->header.w;
    int32_t img_h = draw_dsc->header.h;

    lv_area_t tile_area;
    if(lv_area_get_width(&draw_dsc->image_area) >= 0) {
        tile_area = draw_dsc->image_area;
    }
    else {
        tile_area = *coords;
    }
    lv_area_set_width(&tile_area, img_w);
    lv_area_set_height(&tile_area, img_h);

    int32_t tile_x_start = tile_area.x1;

    lv_area_t relative_decoded_area = {
        .x1 = LV_COORD_MIN,
        .y1 = LV_COORD_MIN,
        .x2 = LV_COORD_MIN,
        .y2 = LV_COORD_MIN,
    };

    while(tile_area.y1 <= coords->y2) {
        while(tile_area.x1 <= coords->x2) {

            lv_area_t clipped_img_area;
            if(lv_area_intersect(&clipped_img_area, &tile_area, coords) &&
               lv_area_intersect(&clipped_img_area, &clipped_img_area, clip_area)) {
                img_decode_and_draw(layer, draw_dsc, &decoder_dsc, &relative_decoded_area, &tile_area,
                                    &clipped_img_area, draw_core_cb, user_data);
            }

            tile_area.x1 += img_w;
            tile_area.x2 += img_w;
        }

        tile_area.y1 += img_h;
        tile_area.y2 += img_h;
        tile_area.x1 = tile_x_start;
        tile_area.x2 = tile_x_start + img_w - 1;
    }

    lv_image_decoder_close(&decoder_dsc);
}

void lv_draw_image_get_transformed_area(lv_area_t * res, const lv_draw_image_dsc_t * dsc, const lv_area_t * coords)
{
    lv_image_buf_get_transformed_area(res, lv_area_get_width(coords), lv_area_get_height(coords),
                                      dsc->rotation, dsc->scale_x, dsc->scale_y, &dsc->pivot);
    lv_area_move(res, coords->x1, coords->y1);
}

void lv_image_buf_get_transformed_area(lv_area_t * res, int32_t w, int32_t h, int32_t angle,
                                       uint16_t scale_x, uint16_t scale_y, const lv_point_t * pivot)
{
    if(angle == 0 && scale_x == LV_SCALE_NONE && scale_y == LV_SCALE_NONE) {
        res->x1 = 0;
        res->y1 = 0;
        res->x2 = w - 1;
        res->y2 = h - 1;
        return;
    }

    lv_point_t p[4] = {
        {0, 0},
        {w - 1, 0},
        {0, h - 1},
        {w - 1, h - 1},
    };
    lv_point_transform(&p[0], angle, scale_x, scale_y, pivot, true);
    lv_point_transform(&p[1], angle, scale_x, scale_y, pivot, true);
    lv_point_transform(&p[2], angle, scale_x, scale_y, pivot, true);
    lv_point_transform(&p[3], angle, scale_x, scale_y, pivot, true);
    res->x1 = LV_MIN4(p[0].x, p[1].x, p[2].x, p[3].x);
    res->x2 = LV_MAX4(p[0].x, p[1].x, p[2].x, p[3].x);
    res->y1 = LV_MIN4(p[0].y, p[1].y, p[2].y, p[3].y);
    res->y2 = LV_MAX4(p[0].y, p[1].y, p[2].y, p[3].y);
}

/**********************
 *   STATIC FUNCTIONS
 **********************/

static void img_decode_and_draw(lv_layer_t * layer, const lv_draw_image_dsc_t * draw_dsc,
                                lv_image_decoder_dsc_t * decoder_dsc, lv_area_t * relative_decoded_area,
                                const lv_area_t * img_area, const lv_area_t * clipped_img_area,
                                lv_draw_image_core_cb draw_core_cb, void * user_data)
{
    lv_draw_image_sup_t sup;
    sup.alpha_color = draw_dsc->recolor;
    sup.palette = decoder_dsc->palette;
    sup.palette_size = decoder_dsc->palette_size;

    /*The whole image is available, just draw it*/
    if(decoder_dsc->decoded && (relative_decoded_area == NULL || relative_decoded_area->x1 == LV_COORD_MIN)) {
        draw_core_cb(layer, draw_dsc, decoder_dsc, &sup, img_area, clipped_img_area, user_data);
    }
    /*Draw in smaller pieces*/
    else {
        if(draw_dsc->rotation != 0 || draw_dsc->scale_x != LV_SCALE_NONE || draw_dsc->scale_y != LV_SCALE_NONE) {
            LV_LOG_WARN("Partially decoded images cannot be transformed");
            return;
        }

        lv_area_t relative_full_area_to_decode = *clipped_img_area;
        lv_area_move(&relative_full_area_to_decode, -img_area->x1, -img_area->y1);
        lv_area_t tmp;
        if(relative_decoded_area == NULL) relative_decoded_area = &tmp;
        relative_decoded_area->x1 = LV_COORD_MIN;
        relative_decoded_area->y1 = LV_COORD_MIN;
        relative_decoded_area->x2 = LV_COORD_MIN;
        relative_decoded_area->y2 = LV_COORD_MIN;
        lv_result_t res = LV_RESULT_OK;

        while(res == LV_RESULT_OK) {
            res = lv_image_decoder_get_area(decoder_dsc, &relative_full_area_to_decode, relative_decoded_area);

            lv_area_t absolute_decoded_area = *relative_decoded_area;
            lv_area_move(&absolute_decoded_area, img_area->x1, img_area->y1);
            if(res == LV_RESULT_OK) {
                /*Limit draw area to the current decoded area and draw the image*/
                lv_area_t clipped_img_area_sub;
                if(lv_area_intersect(&clipped_img_area_sub, clipped_img_area, &absolute_decoded_area)) {
                    draw_core_cb(layer, draw_dsc, decoder_dsc, &sup, &absolute_decoded_area, &clipped_img_area_sub,
                                 user_data);
                }
            }
        }
    }
}
