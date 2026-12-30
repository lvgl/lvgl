/**
 * MIT License
 *
 * -----------------------------------------------------------------------------
 * Copyright (c) 2008-24 Think Silicon Single Member PC
 * -----------------------------------------------------------------------------
 *
 * Permission is hereby granted, free of charge, to any person obtaining a copy
 * of this software and associated documentation files (the "Software"), to deal
 * in the Software without restriction, including without limitation the rights to
 * use, copy, modify, merge, publish, distribute, sublicense, and/or sell copies of
 * the Software, and to permit persons to whom the Software is furnished to do so,
 * subject to the following conditions:
 *
 * The above copyright notice and this permission notice (including the next paragraph)
 * shall be included in all copies or substantial portions of the Software.
 *
 * THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR IMPLIED,
 * INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY, FITNESS FOR A
 * PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE AUTHORS OR COPYRIGHT
 * HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF
 * CONTRACT, TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE SOFTWARE
 * OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.
 *
 */

/**
 * @file lv_draw_nema_gfx_label.c
 *
 */

/*********************
 *      INCLUDES
 *********************/
#include "lv_draw_nema_gfx.h"
#include "../lv_draw_buf_private.h"
#include "../lv_draw_label_private.h"

#if LV_USE_NEMA_GFX
#include "../../misc/lv_utils.h"
#include "../../lvgl.h"
#include "../../font/lv_font_private.h"
#include "../../font/freetype/lv_freetype_private.h"
#include "../../core/lv_global.h"

/*********************
 *      DEFINES
 *********************/
#define FT_F26DOT6_SHIFT 6
#define NEMA_COORD_LIMIT 2046


/** After converting the font reference size, it is also necessary to scale the 26dot6 data
 * in the path to the real physical size
 */
#define FT_F26DOT6_TO_PATH_SCALE(x) (LV_FREETYPE_F26DOT6_TO_FLOAT(x) / (1 << FT_F26DOT6_SHIFT))

/*Forward declarations*/
void nema_set_matrix(nema_matrix3x3_t m);
void nema_raster_rect(int x, int y, int w, int h);

/**********************
 *  STATIC PROTOTYPES
 **********************/

static void _draw_nema_gfx_letter(lv_layer_t * layer, const lv_area_t * clip_area,
                                  lv_draw_glyph_dsc_t * glyph_draw_dsc, lv_draw_fill_dsc_t * fill_draw_dsc,
                                  const lv_area_t * fill_area, void * user_data);

static inline uint8_t _bpp_nema_gfx_format(lv_draw_glyph_dsc_t * glyph_draw_dsc);

static void _draw_letter(lv_layer_t * layer, const lv_area_t * clip_area, lv_draw_glyph_dsc_t * dsc,
                         const lv_point_t * pos, const lv_font_t * font, lv_draw_glyph_cb_t cb, void * user_data);

static bool is_raw_bitmap;

#if LV_USE_FREETYPE && LV_USE_NEMA_VG

#include "lv_nema_gfx_path.h"

static void _draw_nema_gfx_outline(lv_draw_unit_t * draw_unit, const lv_area_t * clip_area,
                                   lv_draw_glyph_dsc_t * glyph_draw_dsc);

static void freetype_outline_event_cb(lv_event_t * e);

static void lv_nema_gfx_outline_push(const lv_freetype_outline_event_param_t * param);

static void lv_nema_outline_event_alloc(const lv_freetype_outline_event_param_t * param);
#endif

/**********************
 *   GLOBAL FUNCTIONS
 **********************/
void lv_draw_nema_gfx_label_init(lv_draw_unit_t * draw_unit)
{
#if LV_USE_FREETYPE
    /*Set up the freetype outline event*/
    lv_freetype_outline_add_event(freetype_outline_event_cb, LV_EVENT_ALL, draw_unit);
#else
    LV_UNUSED(draw_unit);
#endif /* LV_USE_FREETYPE */
}

void lv_draw_nema_gfx_label(lv_draw_unit_t * draw_unit, lv_layer_t * layer, const lv_area_t * clip_area,
                            const lv_draw_label_dsc_t * dsc, const lv_area_t * coords)
{
    if(dsc->opa <= LV_OPA_MIN) return;

    lv_area_t rel_clip_area;
    rel_clip_area = *clip_area;
    lv_area_move(&rel_clip_area, -layer->buf_area.x1, -layer->buf_area.y1);


    lv_nemagfx_bind_dst(layer);

    nema_set_clip(rel_clip_area.x1, rel_clip_area.y1, lv_area_get_width(&rel_clip_area),
                  lv_area_get_height(&rel_clip_area));

    lv_draw_label_iterate_glyphs_internal(layer, clip_area, dsc, coords, _draw_letter, _draw_nema_gfx_letter, draw_unit);

    lv_draw_nema_gfx_unit_t * draw_nema_gfx_unit = (lv_draw_nema_gfx_unit_t *)draw_unit;
    nema_cl_submit(&(draw_nema_gfx_unit->cl));
    nema_cl_wait(&(draw_nema_gfx_unit->cl));
}

/**********************
 *   STATIC FUNCTIONS
 **********************/
#if LV_USE_FREETYPE && LV_USE_NEMA_VG

static void _draw_nema_gfx_outline(lv_draw_unit_t * draw_unit, const lv_area_t * clip_area,
                                   lv_draw_glyph_dsc_t * glyph_draw_dsc)
{

    lv_area_t blend_area;
    if(!_lv_area_intersect(&blend_area, glyph_draw_dsc->glyph_coords, clip_area))
        return;

    lv_draw_nema_gfx_unit_t * draw_nema_gfx_unit = (lv_draw_nema_gfx_unit_t *)draw_unit;

    lv_nema_gfx_path_t * nema_gfx_path = (lv_nema_gfx_path_t *)glyph_draw_dsc->glyph_data;

    lv_point_t pos = {glyph_draw_dsc->glyph_coords->x1, glyph_draw_dsc->glyph_coords->y1};

    float scale = FT_F26DOT6_TO_PATH_SCALE(lv_freetype_outline_get_scale(glyph_draw_dsc->font));

    /*Calculate Path Matrix*/
    nema_matrix3x3_t matrix;
    nema_mat3x3_load_identity(matrix);
    nema_mat3x3_scale(matrix, scale, -scale);
    nema_mat3x3_translate(matrix, pos.x - glyph_draw_dsc->glyph_box->ofs_x,
                          pos.y + glyph_draw_dsc->glyph_box->box_h + glyph_draw_dsc->glyph_box->ofs_y);

    nema_vg_path_clear(nema_gfx_path->path);
    nema_vg_paint_clear(nema_gfx_path->paint);

    nema_vg_set_fill_rule(NEMA_VG_FILL_EVEN_ODD);

    nema_vg_path_set_shape(nema_gfx_path->path, nema_gfx_path->seg_size, nema_gfx_path->seg, nema_gfx_path->data_size,
                           nema_gfx_path->data);

    nema_vg_paint_set_type(nema_gfx_path->paint, NEMA_VG_PAINT_COLOR);

    lv_color32_t dsc_col32 = lv_color_to_32(glyph_draw_dsc->color, glyph_draw_dsc->opa);
    uint32_t nema_dsc_color = nema_rgba(dsc_col32.red, dsc_col32.green, dsc_col32.blue, dsc_col32.alpha);

    nema_vg_paint_set_paint_color(nema_gfx_path->paint, nema_dsc_color);

    nema_vg_path_set_matrix(nema_gfx_path->path, matrix);
    nema_vg_draw_path(nema_gfx_path->path, nema_gfx_path->paint);

    return;
}

static void freetype_outline_event_cb(lv_event_t * e)
{
    LV_PROFILER_DRAW_BEGIN;
    lv_event_code_t code = lv_event_get_code(e);
    lv_freetype_outline_event_param_t * param = lv_event_get_param(e);

    switch(code) {
        case LV_EVENT_CREATE:
            param->outline = lv_nema_gfx_path_create();
            lv_nema_outline_event_alloc(param);
            break;
        case LV_EVENT_DELETE:
            lv_nema_gfx_path_destroy(param->outline);
            break;
        case LV_EVENT_INSERT:
            lv_nema_gfx_outline_push(param);
            break;
        default:
            LV_LOG_WARN("unknown event code: %d", code);
            break;
    }
    LV_PROFILER_DRAW_END;
}

static void lv_nema_gfx_outline_push(const lv_freetype_outline_event_param_t * param)
{
    LV_PROFILER_DRAW_BEGIN;
    lv_nema_gfx_path_t * outline = param->outline;
    LV_ASSERT_NULL(outline);

    lv_freetype_outline_type_t type = param->type;
    switch(type) {
        case LV_FREETYPE_OUTLINE_END:
            lv_nema_gfx_path_end(outline);
            break;
        case LV_FREETYPE_OUTLINE_MOVE_TO:
            lv_nema_gfx_path_move_to(outline, param->to.x, param->to.y);
            break;
        case LV_FREETYPE_OUTLINE_LINE_TO:
            lv_nema_gfx_path_line_to(outline, param->to.x, param->to.y);
            break;
        case LV_FREETYPE_OUTLINE_CUBIC_TO:
            lv_nema_gfx_path_cubic_to(outline, param->control1.x, param->control1.y,
                                      param->control2.x, param->control2.y,
                                      param->to.x, param->to.y);
            break;
        case LV_FREETYPE_OUTLINE_CONIC_TO:
            lv_nema_gfx_path_quad_to(outline, param->control1.x, param->control1.y,
                                     param->to.x, param->to.y);
            break;
        default:
            LV_LOG_ERROR("unknown point type: %d", type);
            LV_ASSERT(false);
            break;
    }
    LV_PROFILER_DRAW_END;
}

static void lv_nema_outline_event_alloc(const lv_freetype_outline_event_param_t * param)
{
    lv_nema_gfx_path_t * outline = param->outline;
    outline->data_size = param->sizes.data_size;
    outline->seg_size = param->sizes.segments_size;
    lv_nema_gfx_path_alloc(outline);
}

#endif /* LV_USE_FREETYPE && LV_USE_NEMA_VG */

static inline uint8_t _bpp_nema_gfx_format(lv_draw_glyph_dsc_t * glyph_draw_dsc)
{
    uint32_t format = glyph_draw_dsc->glyph_box->format;

    switch(format) {
        case LV_FONT_GLYPH_FORMAT_A1:
            return NEMA_A1;
        case LV_FONT_GLYPH_FORMAT_A2:
            return NEMA_A2;
        case LV_FONT_GLYPH_FORMAT_A4:
            return NEMA_A4;
        case LV_FONT_GLYPH_FORMAT_A8:
        default:
            return NEMA_A8;
    }
}

static inline void _set_color_blend(uint32_t color, uint8_t alpha)
{
    nema_set_tex_color(color);

    if(alpha < 255U) {
        nema_set_blend_blit(NEMA_BL_SIMPLE | NEMA_BLOP_MODULATE_A);
        nema_set_const_color(color);
    }
    else {
        nema_set_blend_blit(NEMA_BL_SIMPLE);
    }
}

static void _draw_nema_gfx_letter(lv_layer_t * layer, const lv_area_t * clip_area,
                                  lv_draw_glyph_dsc_t * glyph_draw_dsc, lv_draw_fill_dsc_t * fill_draw_dsc,
                                  const lv_area_t * fill_area, void * user_data)
{
    lv_draw_unit_t * draw_unit = user_data;

    if(glyph_draw_dsc) {
        if(glyph_draw_dsc->format == LV_FONT_GLYPH_FORMAT_NONE) {
#if LV_USE_FONT_PLACEHOLDER
            /* Draw a placeholder rectangle*/
            lv_draw_border_dsc_t border_draw_dsc;
            lv_draw_border_dsc_init(&border_draw_dsc);
            border_draw_dsc.opa = glyph_draw_dsc->opa;
            border_draw_dsc.color = glyph_draw_dsc->color;
            border_draw_dsc.width = 1;
            lv_draw_nema_gfx_border(draw_unit, layer, clip_area, &border_draw_dsc,
                                    glyph_draw_dsc->bg_coords);
#endif
        }
        else if(glyph_draw_dsc->format >= LV_FONT_GLYPH_FORMAT_A1 &&
                glyph_draw_dsc->format <= LV_FONT_GLYPH_FORMAT_A8) {
            /*Do not draw transparent things*/
            if(glyph_draw_dsc->opa <= LV_OPA_MIN)
                return;

            lv_area_t blend_area;
            if(!lv_area_intersect(&blend_area, glyph_draw_dsc->glyph_coords, clip_area))
                return;

            /*Set it for each glyph as the color can change, and fills and borders alter the GPU's blend state*/
            lv_color32_t col32 = lv_color_to_32(glyph_draw_dsc->color, glyph_draw_dsc->opa);
            _set_color_blend(nema_rgba(col32.red, col32.green, col32.blue, col32.alpha), col32.alpha);

            const lv_draw_buf_t * draw_buf = glyph_draw_dsc->glyph_data;
            const uint8_t * mask_buf;
            uint32_t src_cf;
            lv_area_t mask_area = *glyph_draw_dsc->glyph_coords;

            lv_area_t rel_coords;
            rel_coords = blend_area;
            lv_area_move(&rel_coords, -layer->buf_area.x1, -layer->buf_area.y1);

            int32_t x, y, w, h;

            /*Read the static font*/
            if(is_raw_bitmap) {
                mask_buf = glyph_draw_dsc->glyph_data;
                src_cf = _bpp_nema_gfx_format(glyph_draw_dsc);
                x = glyph_draw_dsc->glyph_coords->x1 - layer->buf_area.x1;
                y = glyph_draw_dsc->glyph_coords->y1 - layer->buf_area.y1;
                w = glyph_draw_dsc->glyph_box->box_w;
                h = glyph_draw_dsc->glyph_box->box_h;
            }
            /*Read the draw buffer*/
            else {
                mask_buf = lv_draw_buf_cpu_get(draw_buf)->data;
                src_cf = lv_nemagfx_cf_to_nema(draw_buf->header.cf);
                mask_area.x2 = mask_area.x1 + (int32_t)draw_buf->header.stride - 1;
                mask_buf += draw_buf->header.stride * (blend_area.y1 - mask_area.y1) + (blend_area.x1 - mask_area.x1);
                x = rel_coords.x1;
                y = rel_coords.y1;
                w = lv_area_get_width(&rel_coords);
                h = lv_area_get_height(&rel_coords);
            }

            if(is_raw_bitmap && (glyph_draw_dsc->format <= LV_FONT_GLYPH_FORMAT_A4)) {
                nema_bind_src_tex((uintptr_t)(mask_buf), w * h, 1, src_cf, glyph_draw_dsc->glyph_box->stride, NEMA_FILTER_PS);
                nema_matrix3x3_t m = {
                    {1,    w,   -x - (y * w) - (0.5f * w)},
                    {0,    1,                   0},
                    {0,    0,                   1}
                };
                nema_set_matrix(m);
                nema_raster_rect(x, y, w, h);
            }
            else {
                nema_bind_src_tex((uintptr_t)(mask_buf), lv_area_get_width(&mask_area), lv_area_get_height(&mask_area), src_cf,
                                  glyph_draw_dsc->glyph_box->stride ? glyph_draw_dsc->glyph_box->stride : lv_area_get_width(&mask_area),
                                  NEMA_FILTER_BL);
                nema_blit_rect(x, y, w, h);
                lv_draw_nema_gfx_unit_t * draw_nema_gfx_unit = (lv_draw_nema_gfx_unit_t *)draw_unit;
                nema_cl_submit(&(draw_nema_gfx_unit->cl));
                nema_cl_wait(&(draw_nema_gfx_unit->cl));
            }
        }
        else if(glyph_draw_dsc->format == LV_FONT_GLYPH_FORMAT_IMAGE) {
#if LV_USE_IMGFONT
            lv_draw_img_dsc_t img_dsc;
            lv_draw_img_dsc_init(&img_dsc);
            img_dsc.angle = 0;
            img_dsc.zoom = LV_ZOOM_NONE;
            img_dsc.opa = glyph_draw_dsc->opa;
            img_dsc.src = glyph_draw_dsc->glyph_data;
            lv_draw_nema_gfx_img(draw_unit, layer, clip_area, &img_dsc,
                                 glyph_draw_dsc->glyph_coords);
#endif
        }

#if LV_USE_FREETYPE && LV_USE_NEMA_VG
        else if(glyph_draw_dsc->format == LV_FONT_GLYPH_FORMAT_VECTOR) {
            if(lv_freetype_is_outline_font(glyph_draw_dsc->font)) {
                _draw_nema_gfx_outline(draw_unit, clip_area, glyph_draw_dsc);
            }
        }
#endif

    }

    if(fill_draw_dsc && fill_area) {
        lv_draw_nema_gfx_fill(draw_unit, layer, clip_area, fill_draw_dsc, fill_area);
    }

}

static void _draw_letter(lv_layer_t * layer, const lv_area_t * clip_area, lv_draw_glyph_dsc_t * dsc,
                         const lv_point_t * pos, const lv_font_t * font, lv_draw_glyph_cb_t cb, void * user_data)
{
    LV_PROFILER_DRAW_BEGIN;

    const lv_font_t * glyph_font = dsc->font;
    lv_font_glyph_box_t g;
    lv_font_bitmap_dsc_t bitmap_dsc = {0};
    if(glyph_font) {
        lv_font_get_glyph_box_internal(glyph_font, dsc->glyph_id, &g);
    }
    else {
        lv_memzero(&g, sizeof(g));
#if LV_USE_FONT_PLACEHOLDER
        g.box_w = font->line_height / 2;
#endif
        g.box_h = font->line_height;
    }

    /*Don't draw anything if the character is empty. E.g. space*/
    if((g.box_h == 0) || (g.box_w == 0)) {
        LV_PROFILER_DRAW_END;
        return;
    }

    lv_area_t glyph_coords;
    glyph_coords.x1 = pos->x + g.ofs_x;
    glyph_coords.x2 = glyph_coords.x1 + g.box_w - 1;
    glyph_coords.y1 = pos->y + (font->line_height - font->base_line) - g.box_h - g.ofs_y;
    glyph_coords.y2 = glyph_coords.y1 + g.box_h - 1;
    lv_area_move(&glyph_coords, -dsc->pivot.x, -dsc->pivot.y);

    /*If the letter is completely out of mask don't draw it*/
    if(lv_area_is_out(&glyph_coords, clip_area, 0) &&
       dsc->bg_coords &&
       lv_area_is_out(dsc->bg_coords, clip_area, 0)) {
        LV_PROFILER_DRAW_END;
        return;
    }

    const lv_draw_buf_interface_t * ifc = lv_display_get_draw_buf_interface(layer->display);

    if(glyph_font) {
        if(LV_FONT_GLYPH_FORMAT_NONE < g.format && g.format < LV_FONT_GLYPH_FORMAT_IMAGE) {
            /*Only check draw buf for bitmap glyph*/
            lv_draw_buf_t * draw_buf = lv_draw_buf_reshape(dsc->shared_draw_buf, 0, g.box_w, g.box_h, LV_STRIDE_AUTO);
            if(draw_buf == NULL) {
                if(dsc->shared_draw_buf) lv_draw_buf_destroy(dsc->shared_draw_buf);

                uint32_t h = LV_ROUND_UP(g.box_h, 32); /*Assume a larger size to avoid many reallocations*/
                draw_buf = lv_draw_buf_create_glyph(ifc, g.box_w, h, LV_COLOR_FORMAT_A8);
                LV_ASSERT_MALLOC(draw_buf);
                draw_buf->header.h = g.box_h;
                dsc->shared_draw_buf = draw_buf;
            }
            bitmap_dsc.draw_buf = draw_buf;
        }

        /* Performance Optimization for lv_font_fmt_txt_dsc_t fonts, always request raw bitmaps */
        /*Exception for w*h >= NEMA_COORD_LIMIT due to HW limitation on data handling*/
        is_raw_bitmap = false;
        if(g.box_h * g.box_w <= NEMA_COORD_LIMIT) {
            bitmap_dsc.raw = true;
            if(glyph_font->get_glyph_bitmap == lv_font_get_bitmap_fmt_txt) {
                lv_font_fmt_txt_dsc_t * fdsc = (lv_font_fmt_txt_dsc_t *)glyph_font->dsc;
                if(fdsc->are_glyphs_dynamic_loaded) {
                    bitmap_dsc.raw = false;
                }
                else if(fdsc->bitmap_format == LV_FONT_FMT_TXT_PLAIN) {
                    is_raw_bitmap = true;
                }
            }
        }

        dsc->glyph_data = lv_font_get_glyph_bitmap_internal(glyph_font, dsc->glyph_id, &bitmap_dsc, ifc);

        dsc->format = dsc->glyph_data ? g.format : LV_FONT_GLYPH_FORMAT_NONE;
    }
    else {
        dsc->format = LV_FONT_GLYPH_FORMAT_NONE;
    }

    dsc->glyph_coords = &glyph_coords;
    dsc->glyph_box = &g;
    dsc->bitmap_dsc = &bitmap_dsc;
    cb(layer, clip_area, dsc, NULL, NULL, user_data);

    if(glyph_font && glyph_font->release_glyph) {
        lv_draw_nema_gfx_unit_t * draw_nema_gfx_unit = (lv_draw_nema_gfx_unit_t *)user_data;
        nema_cl_submit(&(draw_nema_gfx_unit->cl));
        nema_cl_wait(&(draw_nema_gfx_unit->cl));
        glyph_font->release_glyph(glyph_font, &bitmap_dsc);
    }

    LV_PROFILER_DRAW_END;
}

#endif /*LV_USE_NEMA_GFX*/
