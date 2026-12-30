/**
 * @file lv_draw_label.c
 *
 */

/*********************
 *      INCLUDES
 *********************/

#include "lv_draw_label_private.h"
#include "lv_draw_private.h"
#include "../misc/lv_area_private.h"
#include "lv_draw_vector_private.h"
#include "../misc/lv_bidi_private.h"
#include "../misc/lv_text_private.h"
#include "../core/lv_global.h"
#include "../font/lv_font_private.h"
#include "../typesetting/lv_typesetting_private.h"
#include "../typesetting/lv_typesetting_line_cache.h"

/*********************
 *      DEFINES
 *********************/
#define LABEL_RECOLOR_PAR_LENGTH 6

/**********************
 *      TYPEDEFS
 **********************/

/**********************
 *  STATIC PROTOTYPES
 **********************/
static void draw_decor(lv_layer_t * layer, const lv_area_t * clip_area, const lv_draw_label_dsc_t * dsc, int32_t x,
                       int32_t y, int32_t width, lv_draw_fill_dsc_t * fill_dsc, lv_draw_glyph_cb_t cb, void * user_data);

/**********************
 *  STATIC VARIABLES
 **********************/

/**********************
 *  GLOBAL VARIABLES
 **********************/

/**********************
 *      MACROS
 **********************/

/**********************
 *   GLOBAL FUNCTIONS
 **********************/

void lv_draw_letter_dsc_init(lv_draw_letter_dsc_t * dsc)
{
    LV_CHECK_ARG(dsc != NULL, return);

    lv_memzero(dsc, sizeof(lv_draw_letter_dsc_t));
    dsc->opa = LV_OPA_COVER;
    dsc->color = lv_color_black();
    dsc->font = LV_FONT_DEFAULT;
    dsc->glyph_id = LV_FONT_GLYPH_ID_NONE;
    dsc->rotation = 0;
    dsc->scale_x = LV_SCALE_NONE;
    dsc->scale_y = LV_SCALE_NONE;
    dsc->base.dsc_size = sizeof(lv_draw_letter_dsc_t);
}

void lv_draw_label_dsc_init(lv_draw_label_dsc_t * dsc)
{
    LV_CHECK_ARG(dsc != NULL, return);

    lv_memzero(dsc, sizeof(lv_draw_label_dsc_t));
    dsc->opa = LV_OPA_COVER;
    dsc->color = lv_color_black();
    dsc->text_length = LV_TEXT_LEN_MAX;
    dsc->font = LV_FONT_DEFAULT;
    dsc->sel_start = LV_DRAW_LABEL_NO_TXT_SEL;
    dsc->sel_end = LV_DRAW_LABEL_NO_TXT_SEL;
    dsc->sel_color = lv_color_black();
    dsc->sel_bg_color = lv_palette_main(LV_PALETTE_BLUE);
    dsc->bidi_dir = LV_BASE_DIR_LTR;
    dsc->base.dsc_size = sizeof(lv_draw_label_dsc_t);
}

lv_draw_label_dsc_t * lv_draw_dsc_get_label_dsc(lv_draw_dsc_t * dsc)
{
    LV_CHECK_ARG(dsc != NULL, return NULL);
    LV_CHECK_ARG(dsc->type == LV_DRAW_DSC_TYPE_LABEL, return NULL);

    return (lv_draw_label_dsc_t *)dsc;
}

lv_draw_letter_dsc_t * lv_draw_dsc_get_letter_dsc(lv_draw_dsc_t * dsc)
{
    LV_CHECK_ARG(dsc != NULL, return NULL);
    LV_CHECK_ARG(dsc->type == LV_DRAW_DSC_TYPE_LETTER, return NULL);

    return (lv_draw_letter_dsc_t *)dsc;
}

void lv_draw_glyph_dsc_init(lv_draw_glyph_dsc_t * dsc)
{
    LV_CHECK_ARG(dsc != NULL, return);

    lv_memzero(dsc, sizeof(lv_draw_glyph_dsc_t));
}

void LV_ATTRIBUTE_FAST_MEM lv_draw_label(lv_layer_t * layer, const lv_draw_label_dsc_t * dsc,
                                         const lv_area_t * coords)
{
    LV_CHECK_ARG(layer != NULL, return);
    LV_CHECK_ARG(dsc != NULL, return);
    LV_CHECK_ARG(coords != NULL, return);

    if(dsc->opa <= LV_OPA_MIN) return;
    if(dsc->text == NULL || dsc->text[0] == '\0') return;
    if(dsc->font == NULL) {
        LV_LOG_WARN("dsc->font == NULL");
        return;
    }
    if(coords->x1 > coords->x2) {
        /* Attempting to draw a label too small (negative width), cancel to avoid error */
        return;
    }
    LV_PROFILER_DRAW_BEGIN;

    if(dsc->base.drop_shadow_opa) {
        lv_layer_t * ds_layer = lv_draw_layer_create_drop_shadow(layer, &dsc->base, coords);
        if(ds_layer) {
            lv_draw_label_dsc_t ds_dsc = *dsc;
            ds_dsc.base.drop_shadow_opa = 0; /*Disable drop shadow so rendering below will render plain label*/
            lv_draw_label(ds_layer, &ds_dsc, coords);
            lv_draw_layer_finish_drop_shadow(ds_layer, &dsc->base);
        }
    }

    lv_draw_label_dsc_t local = *dsc;
    lv_draw_dsc_submit(&local.base, LV_DRAW_DSC_TYPE_LABEL, layer, coords);
    LV_PROFILER_DRAW_END;
}

void LV_ATTRIBUTE_FAST_MEM lv_draw_letter(lv_layer_t * layer, const lv_draw_letter_dsc_t * dsc,
                                          const lv_point_t * point)
{
    LV_CHECK_ARG(layer != NULL, return);
    LV_CHECK_ARG(dsc != NULL, return);
    LV_CHECK_ARG(point != NULL, return);

    if(dsc->opa <= LV_OPA_MIN) return;
    if(dsc->font == NULL) {
        LV_LOG_WARN("dsc->font == NULL");
        return;
    }

    LV_PROFILER_DRAW_BEGIN;
    lv_draw_letter_dsc_t local = *dsc;
    const lv_font_t * font = dsc->font;
    int32_t width;
    if(dsc->glyph_id == LV_FONT_GLYPH_ID_NONE) {
        lv_font_character_glyph_t g;
        lv_font_get_character_glyph_internal(dsc->font, &g, dsc->unicode, 0);
        if(g.resolved_font) font = g.resolved_font;
        width = g.adv_w;
        local.pivot.x = g.adv_w / 2;
    }
    else {
        lv_font_glyph_box_t box;
        lv_font_get_glyph_box_internal(dsc->font, dsc->glyph_id, &box);
        width = LV_MAX(box.ofs_x + box.box_w, 0);
    }

    lv_area_t a;
    a.x1 = point->x;
    a.y1 = point->y;
    a.x2 = a.x1 + width;
    a.y2 = a.y1 + lv_font_get_line_height_internal(font);

    local.pivot.y = font->line_height - font->base_line;
    lv_draw_dsc_submit(&local.base, LV_DRAW_DSC_TYPE_LETTER, layer, &a);
    LV_PROFILER_DRAW_END;
}

void lv_draw_label_iterate_characters(lv_layer_t * layer, const lv_area_t * clip_area,
                                      const lv_draw_label_dsc_t * dsc, const lv_area_t * coords,
                                      lv_draw_glyph_cb_t cb, void * user_data)
{
    LV_CHECK_ARG(layer != NULL, return);
    LV_CHECK_ARG(clip_area != NULL, return);
    LV_CHECK_ARG(dsc != NULL, return);
    LV_CHECK_ARG(coords != NULL, return);

    lv_draw_label_iterate_glyphs_internal(layer, clip_area, dsc, coords, lv_draw_unit_draw_glyph_internal, cb, user_data);
}

void lv_draw_label_iterate_glyphs_internal(lv_layer_t * layer, const lv_area_t * clip_area,
                                           const lv_draw_label_dsc_t * dsc, const lv_area_t * coords,
                                           lv_draw_label_glyph_cb_t glyph_cb, lv_draw_glyph_cb_t cb, void * user_data)
{
    LV_ASSERT(layer != NULL);
    LV_ASSERT(clip_area != NULL);
    LV_ASSERT(dsc != NULL);
    LV_ASSERT(coords != NULL);
    LV_ASSERT(glyph_cb != NULL);
    LV_ASSERT(cb != NULL);

    const lv_font_t * font = dsc->font;

    lv_area_t clipped_area;
    bool clip_ok = lv_area_intersect(&clipped_area, coords, clip_area);
    if(!clip_ok) return;

    lv_text_align_t align = dsc->align;
    lv_base_dir_t base_dir = dsc->bidi_dir;

    lv_bidi_calculate_align_internal(&align, &base_dir, dsc->text, dsc->flag & LV_TEXT_FLAG_RECOLOR);

    lv_typesetting_attributes_t attributes;
    lv_typesetting_attributes_init(&attributes);
    attributes.letter_space = dsc->letter_space;
    attributes.line_space = dsc->line_space;
    attributes.max_width = lv_area_get_width(coords);
    attributes.text_length = dsc->text_length;
    attributes.flags = dsc->flag;
    attributes.base_dir = base_dir;

    const int32_t line_height_font = lv_font_get_line_height_internal(font);
    const int32_t line_height = line_height_font + dsc->line_space;
    lv_point_t pos;
    pos.y = coords->y1 + dsc->ofs_y;

    lv_typesetting_shape_state_t ts;
    lv_typesetting_line_t line;
    lv_typesetting_shape_begin(&ts, dsc->text, font, &attributes);

    /*Go to the first visible line*/
    if(line_height > 0 && pos.y + line_height_font < clip_area->y1 &&
       lv_typesetting_line_cache_is_valid(dsc->line_cache, font, &attributes)) {
        uint32_t hidden_cnt = (uint32_t)(clip_area->y1 - pos.y - line_height_font + line_height - 1) / line_height;
        hidden_cnt = LV_MIN(hidden_cnt, dsc->line_cache->line_cnt - 1);
        lv_typesetting_shape_go_to(&ts, dsc->line_cache->lines[hidden_cnt].text_start);
        pos.y += (int32_t)hidden_cnt * line_height;
    }

    /*Convert the selection to byte index. In a recolored text the characters of the command don't count,
     *so it needs an other range.*/
    uint32_t sel_start[2] = {0};
    uint32_t sel_end[2] = {0};
    const bool has_selection = dsc->sel_start != LV_DRAW_LABEL_NO_TXT_SEL && dsc->sel_end != LV_DRAW_LABEL_NO_TXT_SEL;
    if(has_selection) {
        const uint32_t start = LV_MIN(dsc->sel_start, dsc->sel_end);
        const uint32_t end = LV_MAX(dsc->sel_start, dsc->sel_end);
        sel_start[0] = lv_text_encoded_get_byte_id(dsc->text, start);
        sel_end[0] = lv_text_encoded_get_byte_id(dsc->text, end);
        if(dsc->flag & LV_TEXT_FLAG_RECOLOR) {
            sel_start[1] = lv_text_encoded_get_byte_id(dsc->text, start + LABEL_RECOLOR_PAR_LENGTH + 1);
            sel_end[1] = lv_text_encoded_get_byte_id(dsc->text, end + LABEL_RECOLOR_PAR_LENGTH + 1);
        }
    }

    lv_area_t bg_coords;
    lv_draw_glyph_dsc_t draw_letter_dsc;
    lv_draw_glyph_dsc_init(&draw_letter_dsc);
    draw_letter_dsc.opa = dsc->opa;
    draw_letter_dsc.bg_coords = &bg_coords;
    draw_letter_dsc.color = dsc->color;
    draw_letter_dsc.rotation = dsc->rotation;

    /* Set letter outline stroke attributes */
    draw_letter_dsc.outline_stroke_width = dsc->outline_stroke_width;
    draw_letter_dsc.outline_stroke_opa = dsc->outline_stroke_opa;
    draw_letter_dsc.outline_stroke_color = dsc->outline_stroke_color;

    lv_draw_fill_dsc_t fill_dsc;
    lv_draw_fill_dsc_init(&fill_dsc);
    fill_dsc.opa = dsc->opa;

    lv_text_recolor_t recolor = {0};
    const bool has_recolor = dsc->flag & LV_TEXT_FLAG_RECOLOR;

    /*Write out the lines until the bottom of the clip area*/
    while(pos.y <= clip_area->y2 && lv_typesetting_shape_line(&ts, &line)) {
        const int32_t line_y = pos.y;
        pos.y += line_height;
        if(line_y + line_height_font < clip_area->y1) continue;

        const int32_t line_x = coords->x1 + dsc->ofs_x +
                               lv_typesetting_align_line(align, lv_area_get_width(coords), line.width);

        /*The decoration is drawn before the last character of the line, which can be a new line character*/
        uint32_t decor_index = UINT32_MAX;
        if(line.width > 0 && dsc->decor != LV_TEXT_DECOR_NONE) {
            const char last_char = dsc->text[line.text_start + line.text_len - 1];
            const bool has_new_line = last_char == '\n' || last_char == '\r';
            decor_index = has_new_line || line.glyph_cnt == 0 ? line.glyph_cnt : line.glyph_cnt - 1;
        }

        uint32_t i;
        for(i = 0; i < line.glyph_cnt; i++) {
            const lv_typesetting_glyph_t * glyph = &line.glyphs[i];
            lv_point_t glyph_pos;
            glyph_pos.x = line_x + lv_typesetting_64_to_px(glyph->x_64);
            glyph_pos.y = line_y + lv_typesetting_64_to_px(glyph->y_64);
            /*Round the end and not the width, so that there is no gap between the backgrounds*/
            const int32_t glyph_end = line_x + lv_typesetting_64_to_px(glyph->x_64 + glyph->adv_w_64);

            /*Always set the bg_coordinates for placeholder drawing*/
            bg_coords.x1 = glyph_pos.x - dsc->letter_space / 2;
            bg_coords.y1 = line_y;
            bg_coords.x2 = glyph_end - 1 + (dsc->letter_space + 1) / 2;
            bg_coords.y2 = line_y + line_height - 1;

            if(i == decor_index) {
                fill_dsc.color = dsc->color;
                draw_decor(layer, clip_area, dsc, line_x, line_y, line.width, &fill_dsc, cb, user_data);
            }

            if(has_recolor) lv_text_recolor_go_to(&recolor, dsc->text, glyph->text_index, dsc->color);

            /* Handle text selection */
            const uint32_t sel_i = recolor.cmd_state == LV_TEXT_CMD_STATE_IN ? 1 : 0;
            if(has_selection && glyph->text_index >= sel_start[sel_i] && glyph->text_index < sel_end[sel_i]) {
                draw_letter_dsc.color = dsc->sel_color;
                fill_dsc.color = dsc->sel_bg_color;
                if(bg_coords.x1 <= bg_coords.x2) cb(layer, clip_area, NULL, &fill_dsc, &bg_coords, user_data);
            }
            else if(recolor.cmd_state == LV_TEXT_CMD_STATE_IN) {
                draw_letter_dsc.color = recolor.color;
            }
            else {
                draw_letter_dsc.color = dsc->color;
            }

            /*There can be characters without anything to draw. Without font draw a placeholder.*/
            if(glyph->font && glyph->glyph_id == LV_FONT_GLYPH_ID_NONE) continue;

            draw_letter_dsc.font = glyph->font;
            draw_letter_dsc.glyph_id = glyph->glyph_id;
            glyph_cb(layer, clip_area, &draw_letter_dsc, &glyph_pos, font, cb, user_data);
        }

        if(i == decor_index) {
            fill_dsc.color = dsc->color;
            draw_decor(layer, clip_area, dsc, line_x, line_y, line.width, &fill_dsc, cb, user_data);
        }
    }
    lv_typesetting_shape_end(&ts);

    if(draw_letter_dsc.shared_draw_buf) lv_draw_buf_destroy(draw_letter_dsc.shared_draw_buf);

    LV_ASSERT_MEM_INTEGRITY();
}

/**********************
 *   STATIC FUNCTIONS
 **********************/

/**
 * Draw the underline and the strike through of a line
 */
static void draw_decor(lv_layer_t * layer, const lv_area_t * clip_area, const lv_draw_label_dsc_t * dsc, int32_t x,
                       int32_t y, int32_t width, lv_draw_fill_dsc_t * fill_dsc, lv_draw_glyph_cb_t cb, void * user_data)
{
    const lv_font_t * font = dsc->font;
    const int32_t thickness = font->underline_thickness ? font->underline_thickness : 1;
    lv_area_t fill_area;
    fill_area.x1 = x;
    fill_area.x2 = x + width - 1;

    if(dsc->decor & LV_TEXT_DECOR_UNDERLINE) {
        fill_area.y1 = y + font->line_height - font->base_line - font->underline_position;
        fill_area.y2 = fill_area.y1 + thickness - 1;
        cb(layer, clip_area, NULL, fill_dsc, &fill_area, user_data);
    }
    if(dsc->decor & LV_TEXT_DECOR_STRIKETHROUGH) {
        fill_area.y1 = y + (font->line_height - font->base_line) * 2 / 3 + font->underline_thickness / 2;
        fill_area.y2 = fill_area.y1 + thickness - 1;
        cb(layer, clip_area, NULL, fill_dsc, &fill_area, user_data);
    }
}

void lv_draw_unit_draw_letter(lv_layer_t * layer, const lv_area_t * clip_area, lv_draw_glyph_dsc_t * dsc,
                              const lv_point_t * pos, const lv_font_t * font, uint32_t letter,
                              lv_draw_glyph_cb_t cb, void * user_data)
{
    LV_CHECK_ARG(layer != NULL, return);
    LV_CHECK_ARG(clip_area != NULL, return);
    LV_CHECK_ARG(dsc != NULL, return);
    LV_CHECK_ARG(pos != NULL, return);
    LV_CHECK_ARG(font != NULL, return);
    LV_CHECK_ARG(cb != NULL, return);
    lv_draw_unit_draw_letter_internal(layer, clip_area, dsc, pos, font, letter, cb, user_data);

}

void lv_draw_unit_draw_letter_internal(lv_layer_t * layer, const lv_area_t * clip_area, lv_draw_glyph_dsc_t * dsc,
                                       const lv_point_t * pos, const lv_font_t * font, uint32_t letter,
                                       lv_draw_glyph_cb_t cb, void * user_data)
{
    LV_ASSERT(layer != NULL);
    LV_ASSERT(clip_area != NULL);
    LV_ASSERT(dsc != NULL);
    LV_ASSERT(pos != NULL);
    LV_ASSERT(font != NULL);
    LV_ASSERT(cb != NULL);

    if(lv_text_is_marker(letter)) /*Markers are valid letters but should not be rendered.*/
        return;

    lv_font_character_glyph_t glyph;
    if(!lv_font_get_character_glyph_internal(font, &glyph, letter, 0)) {
        LV_LOG_WARN("lv_draw_letter: glyph not found for U+%" LV_PRIX32, letter);
    }

    dsc->font = glyph.resolved_font;
    dsc->glyph_id = glyph.glyph_id;
    lv_draw_unit_draw_glyph_internal(layer, clip_area, dsc, pos, font, cb, user_data);
}

void lv_draw_unit_draw_letter_dsc_internal(lv_layer_t * layer, const lv_area_t * clip_area, lv_draw_glyph_dsc_t * dsc,
                                           const lv_draw_letter_dsc_t * letter_dsc, const lv_area_t * coords,
                                           lv_draw_glyph_cb_t cb, void * user_data)
{
    LV_ASSERT(dsc != NULL);
    LV_ASSERT(letter_dsc != NULL);
    LV_ASSERT(coords != NULL);

    const lv_point_t pos = {coords->x1, coords->y1};
    if(letter_dsc->glyph_id == LV_FONT_GLYPH_ID_NONE) {
        lv_draw_unit_draw_letter_internal(layer, clip_area, dsc, &pos, letter_dsc->font, letter_dsc->unicode, cb,
                                          user_data);
    }
    else {
        dsc->font = letter_dsc->font;
        dsc->glyph_id = letter_dsc->glyph_id;
        lv_draw_unit_draw_glyph_internal(layer, clip_area, dsc, &pos, letter_dsc->font, cb, user_data);
    }
}

void lv_draw_unit_draw_glyph_internal(lv_layer_t * layer, const lv_area_t * clip_area, lv_draw_glyph_dsc_t * dsc,
                                      const lv_point_t * pos, const lv_font_t * base_font,
                                      lv_draw_glyph_cb_t cb, void * user_data)
{
    LV_ASSERT(layer != NULL);
    LV_ASSERT(clip_area != NULL);
    LV_ASSERT(dsc != NULL);
    LV_ASSERT(pos != NULL);
    LV_ASSERT(base_font != NULL);
    LV_ASSERT(cb != NULL);

    LV_PROFILER_DRAW_BEGIN;
    lv_font_glyph_box_t g;
    lv_font_bitmap_dsc_t bitmap_dsc = {0};
    if(dsc->font) {
        lv_font_get_glyph_box_internal(dsc->font, dsc->glyph_id, &g);
    }
    else {
        lv_memzero(&g, sizeof(g));
#if LV_USE_FONT_PLACEHOLDER
        g.box_w = base_font->line_height / 2;
#endif
        g.box_h = base_font->line_height;
    }

    /* here we store stack variables on pointers that outlive this function
     * we correctly reset them to NULL at `exit:` but cpp-check chokes on it and warns us*/
    /* cppcheck-suppress autoVariables */
    dsc->glyph_box = &g;
    /* cppcheck-suppress autoVariables */
    dsc->bitmap_dsc = &bitmap_dsc;

    /*Don't draw anything if the character is empty. E.g. space*/
    if((g.box_h == 0) || (g.box_w == 0)) {
        goto exit;
    }

    lv_area_t glyph_coords;
    glyph_coords.x1 = pos->x + g.ofs_x;
    glyph_coords.x2 = glyph_coords.x1 + g.box_w - 1;
    glyph_coords.y1 = pos->y + (base_font->line_height - base_font->base_line) - g.box_h - g.ofs_y;
    glyph_coords.y2 = glyph_coords.y1 + g.box_h - 1;
    lv_area_move(&glyph_coords, -dsc->pivot.x, -dsc->pivot.y);

    /*If the letter is completely out of mask don't draw it*/
    if(lv_area_is_out(&glyph_coords, clip_area, 0) &&
       dsc->bg_coords &&
       lv_area_is_out(dsc->bg_coords, clip_area, 0)) {
        goto exit;
    }

    const lv_draw_buf_interface_t * ifc = lv_display_get_draw_buf_interface(layer->display);

    if(dsc->font) {
        if(LV_FONT_GLYPH_FORMAT_NONE < g.format && g.format < LV_FONT_GLYPH_FORMAT_IMAGE) {
            /*Only check draw buf for bitmap glyph*/
            lv_draw_buf_t * draw_buf = lv_draw_buf_reshape(dsc->shared_draw_buf, 0, g.box_w, g.box_h, LV_STRIDE_AUTO);
            if(draw_buf == NULL) {
                if(dsc->shared_draw_buf) {
                    lv_draw_buf_destroy(dsc->shared_draw_buf);
                    dsc->shared_draw_buf = NULL;
                }

                uint32_t h = LV_ROUND_UP(g.box_h, 32); /*Assume a larger size to avoid many reallocations*/
                draw_buf = lv_draw_buf_create_glyph(ifc, g.box_w, h, LV_COLOR_FORMAT_A8);
                LV_ASSERT_MALLOC(draw_buf);
                if(!draw_buf) {
                    LV_LOG_WARN("Failed to allocate memory for glyph draw buffer");
                    goto exit;
                }
                draw_buf->header.h = g.box_h;
                dsc->shared_draw_buf = draw_buf;
            }
            bitmap_dsc.draw_buf = draw_buf;
        }

        dsc->format = g.format;

        if(g.format == LV_FONT_GLYPH_FORMAT_VECTOR) {

            /*Load the outline of the glyph, even if the function says bitmap*/
            dsc->glyph_data = (void *) lv_font_get_glyph_bitmap_internal(dsc->font, dsc->glyph_id, &bitmap_dsc, ifc);
            dsc->format = dsc->glyph_data ? g.format : LV_FONT_GLYPH_FORMAT_NONE;
        }
    }
    else {
        dsc->format = LV_FONT_GLYPH_FORMAT_NONE;
    }

    dsc->glyph_coords = &glyph_coords;
    cb(layer, clip_area, dsc, NULL, NULL, user_data);
    dsc->glyph_coords = NULL;

    if(dsc->font) lv_font_glyph_release_draw_data_internal(dsc->font, &bitmap_dsc);

exit:
    dsc->glyph_box = NULL;
    dsc->bitmap_dsc = NULL;
    LV_PROFILER_DRAW_END;
}
