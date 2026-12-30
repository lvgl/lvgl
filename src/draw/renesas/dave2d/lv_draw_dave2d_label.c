#include "lv_draw_dave2d.h"
#include "../../lv_draw_buf_private.h"
#if LV_USE_DRAW_DAVE2D

#include "../../lv_draw_label_private.h"
#include "../../../misc/lv_area_private.h"
#include "../../../font/lv_font_private.h"

static void lv_draw_dave2d_draw_letter_cb(lv_layer_t * layer, const lv_area_t * clip_area,
                                          lv_draw_glyph_dsc_t * glyph_draw_dsc, lv_draw_fill_dsc_t * fill_draw_dsc,
                                          const lv_area_t * fill_area, void * user_data);

void lv_draw_dave2d_label(lv_draw_unit_t * draw_unit, lv_layer_t * layer, const lv_area_t * clip_area,
                          const lv_draw_label_dsc_t * dsc, const lv_area_t * coords)
{
    if(dsc->opa <= LV_OPA_MIN) return;

    lv_draw_label_iterate_characters(layer, clip_area, dsc, coords, lv_draw_dave2d_draw_letter_cb, draw_unit);

}

static void lv_draw_dave2d_draw_letter_cb(lv_layer_t * layer, const lv_area_t * clip_area,
                                          lv_draw_glyph_dsc_t * glyph_draw_dsc, lv_draw_fill_dsc_t * fill_draw_dsc,
                                          const lv_area_t * fill_area, void * user_data)
{
    lv_draw_unit_t * draw_unit = user_data;

    if(glyph_draw_dsc) {
        d2_u8 current_fillmode;
        lv_area_t letter_clip_area;
        lv_area_t glyph_coords;

        int32_t x;
        int32_t y;

        glyph_coords = *glyph_draw_dsc->glyph_coords;
        lv_draw_dave2d_unit_t * unit = (lv_draw_dave2d_unit_t *)draw_unit;

        bool is_common;
        is_common = lv_area_intersect(&letter_clip_area, glyph_draw_dsc->glyph_coords, clip_area);
        if(!is_common) return;

        x = 0 - layer->buf_area.x1;
        y = 0 - layer->buf_area.y1;

        lv_area_move(&letter_clip_area, x, y);
        lv_area_move(&glyph_coords, x, y);

#if LV_USE_OS
        lv_result_t  status;
        status = lv_mutex_lock(unit->pd2Mutex);
        LV_ASSERT(LV_RESULT_OK == status);
#endif
        /* Labels use their own render buffer, select it first. */
        d2_selectrenderbuffer(unit->d2_handle, unit->label_renderbuffer);

        //
        // Generate render operations
        //

        d2_framebuffer_from_layer(unit->d2_handle, layer);

        current_fillmode = d2_getfillmode(unit->d2_handle);

        d2_cliprect(unit->d2_handle, (d2_border)letter_clip_area.x1, (d2_border)letter_clip_area.y1,
                    (d2_border)letter_clip_area.x2, (d2_border)letter_clip_area.y2);

        switch(glyph_draw_dsc->format) {
            case LV_FONT_GLYPH_FORMAT_NONE: {
#if LV_USE_FONT_PLACEHOLDER
                    /* Draw a placeholder rectangle*/
                    lv_draw_border_dsc_t border_draw_dsc;
                    lv_draw_border_dsc_init(&border_draw_dsc);
                    border_draw_dsc.opa = glyph_draw_dsc->opa;
                    border_draw_dsc.color = glyph_draw_dsc->color;
                    border_draw_dsc.width = 1;
                    //lv_draw_sw_border(u, &border_draw_dsc, glyph_draw_dsc->bg_coords);
                    lv_draw_dave2d_border(draw_unit, layer, clip_area, &border_draw_dsc,
                                          glyph_draw_dsc->bg_coords);
#endif
                }
                break;
            case LV_FONT_GLYPH_FORMAT_A1 ... LV_FONT_GLYPH_FORMAT_A8: {
                    glyph_draw_dsc->glyph_data = lv_font_get_glyph_bitmap_internal(glyph_draw_dsc->font,
                                                                                   glyph_draw_dsc->glyph_id,
                                                                                   glyph_draw_dsc->bitmap_dsc, &unit->buf_ifc);
                    const lv_draw_buf_t * glyph_buf = glyph_draw_dsc->glyph_data;
                    if(glyph_buf == NULL) break;
                    lv_area_t mask_area = glyph_coords;
                    mask_area.x2 = mask_area.x1 + (int32_t)glyph_buf->header.stride - 1;
                    //            lv_draw_sw_blend_dsc_t blend_dsc;
                    //            lv_memzero(&blend_dsc, sizeof(blend_dsc));
                    //            blend_dsc.color = glyph_draw_dsc->color;
                    //            blend_dsc.opa = glyph_draw_dsc->opa;
                    //            blend_dsc.mask_buf = glyph_draw_dsc->glyph_data;
                    //            blend_dsc.mask_area = &mask_area;
                    //            blend_dsc.blend_area = glyph_draw_dsc->glyph_coords;
                    //            blend_dsc.mask_res = LV_DRAW_SW_MASK_RES_CHANGED;
                    //lv_draw_sw_blend(u, &blend_dsc);

                    const lv_draw_buf_t * draw_buf = glyph_draw_dsc->glyph_data;

                    d2_settexture(unit->d2_handle, (void *)lv_draw_buf_cpu_get(draw_buf)->data,
                                  (d2_s32)draw_buf->header.stride,
                                  lv_area_get_width(&glyph_coords),  lv_area_get_height(&glyph_coords), d2_mode_alpha8);
                    d2_settexopparam(unit->d2_handle, d2_cc_red, glyph_draw_dsc->color.red, 0);
                    d2_settexopparam(unit->d2_handle, d2_cc_green, glyph_draw_dsc->color.green, 0);
                    d2_settexopparam(unit->d2_handle, d2_cc_blue, glyph_draw_dsc->color.blue, 0);
                    d2_settexopparam(unit->d2_handle, d2_cc_alpha, glyph_draw_dsc->opa, 0);

                    /*Only the alpha is multiplied by the coverage, else it is applied twice*/
                    d2_settextureoperation(unit->d2_handle, d2_to_multiply, d2_to_replace, d2_to_replace, d2_to_replace);

                    d2_settexturemapping(unit->d2_handle, D2_FIX4(glyph_coords.x1), D2_FIX4(glyph_coords.y1), D2_FIX16(0), D2_FIX16(0),
                                         D2_FIX16(1), D2_FIX16(0), D2_FIX16(0), D2_FIX16(1));

                    /*The glyph is drawn 1:1: bilinear filtering would only blur it*/
                    d2_settexturemode(unit->d2_handle, 0);

                    d2_setfillmode(unit->d2_handle, d2_fm_texture);

                    d2_renderbox(unit->d2_handle, (d2_point)D2_FIX4(glyph_coords.x1),
                                 (d2_point)D2_FIX4(glyph_coords.y1),
                                 (d2_point)D2_FIX4(lv_area_get_width(&glyph_coords)),
                                 (d2_point)D2_FIX4(lv_area_get_height(&glyph_coords)));

                    d2_setfillmode(unit->d2_handle, current_fillmode);
                }
                break;
            case LV_FONT_GLYPH_FORMAT_IMAGE: {
#if LV_USE_IMGFONT
                    glyph_draw_dsc->glyph_data = lv_font_get_glyph_bitmap_internal(glyph_draw_dsc->font,
                                                                                   glyph_draw_dsc->glyph_id,
                                                                                   glyph_draw_dsc->bitmap_dsc, &unit->buf_ifc);
                    lv_draw_image_dsc_t img_dsc;
                    lv_draw_image_dsc_init(&img_dsc);
                    img_dsc.rotation = 0;
                    img_dsc.scale_x = LV_SCALE_NONE;
                    img_dsc.scale_y = LV_SCALE_NONE;
                    img_dsc.opa = glyph_draw_dsc->opa;
                    img_dsc.src = glyph_draw_dsc->glyph_data;
                    //lv_draw_sw_image(layer, clip_area, &img_dsc, glyph_draw_dsc->glyph_coords);
#endif
                }
                break;
            default:
                break;
        }

        /* Drawing labels is a special case, because its draw buffer is shared
         * between all the glyphs, then using the global render bufeer to defer
         * its drawing later with other shapes, will corrupt the text drawn,
         * instead, pushes all the glyph commands and its dedicated draw buffer
         * to a specific render buffer, and draw it immediately while the contents
         * are valid.
         */
        d2_executerenderbuffer(unit->d2_handle, unit->label_renderbuffer, 0);
        d2_flushframe(unit->d2_handle);
        d2_selectrenderbuffer(unit->d2_handle, unit->renderbuffer);

#if LV_USE_OS
        status = lv_mutex_unlock(unit->pd2Mutex);
        LV_ASSERT(LV_RESULT_OK == status);
#endif
    }

    if(fill_draw_dsc && fill_area) {
        lv_area_t fill_clip_area;
        if(!lv_area_intersect(&fill_clip_area, fill_area, clip_area)) return;
        lv_draw_dave2d_unit_t * unit = (lv_draw_dave2d_unit_t *)draw_unit;
        d2_selectrenderbuffer(unit->d2_handle, unit->label_renderbuffer);
        lv_draw_dave2d_fill(draw_unit, layer, clip_area, fill_draw_dsc, fill_area);
        d2_executerenderbuffer(unit->d2_handle, unit->label_renderbuffer, 0);
        d2_flushframe(unit->d2_handle);
        d2_selectrenderbuffer(unit->d2_handle, unit->renderbuffer);
    }
}

#endif /*LV_USE_DRAW_DAVE2D*/
