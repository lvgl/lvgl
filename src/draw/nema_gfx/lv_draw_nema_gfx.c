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
 * @file lv_draw_nema_gfx.c
 *
 */

/*********************
 *      INCLUDES
 *********************/
#include "lv_draw_nema_gfx.h"
#include "../sw/lv_draw_sw_private.h"
#include "../lv_draw_image_private.h"

#if LV_USE_NEMA_GFX

/*********************
 *      DEFINES
 *********************/


/**********************
 *      TYPEDEFS
 **********************/

/**********************
 *  STATIC PROTOTYPES
 **********************/

static bool draw_begin(lv_layer_t * layer, const lv_area_t * clip_area, const lv_area_t * area, lv_area_t * buf_area);
static void draw_end(lv_draw_unit_t * draw_unit, lv_layer_t * layer, const lv_area_t * buf_area);

static bool nema_gfx_can_draw_fill(lv_draw_unit_t * draw_unit, lv_layer_t * layer, const lv_draw_fill_dsc_t * dsc);
static bool nema_gfx_can_draw_border(lv_draw_unit_t * draw_unit, lv_layer_t * layer, const lv_draw_border_dsc_t * dsc);
static bool nema_gfx_can_draw_label(lv_draw_unit_t * draw_unit, lv_layer_t * layer, const lv_draw_label_dsc_t * dsc);
static bool nema_gfx_can_draw_img(lv_draw_unit_t * draw_unit, lv_layer_t * layer, const lv_draw_image_dsc_t * dsc);
static bool nema_gfx_can_draw_line(lv_draw_unit_t * draw_unit, lv_layer_t * layer, const lv_draw_line_dsc_t * dsc);
static bool nema_gfx_can_draw_triangle(lv_draw_unit_t * draw_unit, lv_layer_t * layer,
                                       const lv_draw_triangle_dsc_t * dsc);
static bool nema_gfx_can_draw_layer(lv_draw_unit_t * draw_unit, lv_layer_t * layer, const lv_draw_image_dsc_t * dsc);
#if LV_USE_NEMA_VG
    static bool nema_gfx_can_draw_arc(lv_draw_unit_t * draw_unit, lv_layer_t * layer, const lv_draw_arc_dsc_t * dsc);
#endif
#if LV_USE_VECTOR_GRAPHIC && LV_USE_NEMA_VG
static bool nema_gfx_can_draw_vector(lv_draw_unit_t * draw_unit, lv_layer_t * layer,
                                     const lv_draw_vector_dsc_t * dsc);
#endif
static bool layer_cf_supported(const lv_layer_t * layer);
static bool img_dsc_supported(const lv_draw_image_dsc_t * dsc, lv_color_format_t src_cf);

static int32_t nema_gfx_delete(lv_draw_unit_t * draw_unit);

static int32_t nema_gfx_wait_for_finish(lv_draw_unit_t * draw_unit);

static void nema_gfx_init_handlers(lv_draw_buf_handlers_t * handlers);

static void lv_draw_buf_nema_gfx_init_handlers(void);

static void draw_fill(lv_draw_unit_t * draw_unit, lv_layer_t * layer, const lv_area_t * clip_area,
                      const lv_draw_fill_dsc_t * dsc, const lv_area_t * coords);
static void draw_border(lv_draw_unit_t * draw_unit, lv_layer_t * layer, const lv_area_t * clip_area,
                        const lv_draw_border_dsc_t * dsc, const lv_area_t * coords);
static void draw_label(lv_draw_unit_t * draw_unit, lv_layer_t * layer, const lv_area_t * clip_area,
                       const lv_draw_label_dsc_t * dsc, const lv_area_t * coords);
static void draw_image(lv_draw_unit_t * draw_unit, lv_layer_t * layer, const lv_area_t * clip_area,
                       const lv_draw_image_dsc_t * dsc, const lv_area_t * coords);
static void draw_layer(lv_draw_unit_t * draw_unit, lv_layer_t * layer, const lv_area_t * clip_area,
                       const lv_draw_image_dsc_t * dsc, const lv_area_t * coords);
#if LV_USE_NEMA_VG
static void draw_arc(lv_draw_unit_t * draw_unit, lv_layer_t * layer, const lv_area_t * clip_area,
                     const lv_draw_arc_dsc_t * dsc, const lv_area_t * coords);
#endif
static void draw_line(lv_draw_unit_t * draw_unit, lv_layer_t * layer, const lv_area_t * clip_area,
                      const lv_draw_line_dsc_t * dsc);
static void draw_triangle(lv_draw_unit_t * draw_unit, lv_layer_t * layer, const lv_area_t * clip_area,
                          const lv_draw_triangle_dsc_t * dsc);
#if LV_USE_VECTOR_GRAPHIC && LV_USE_NEMA_VG
static void draw_vector(lv_draw_unit_t * draw_unit, lv_layer_t * layer, const lv_area_t * clip_area,
                        const lv_draw_vector_dsc_t * dsc);
#endif

/**********************
 *  STATIC VARIABLES
 **********************/

static const lv_draw_unit_draw_cbs_t draw_cbs = {
    .draw_fill_cb = draw_fill,
    .can_draw_fill_cb = nema_gfx_can_draw_fill,
    .draw_border_cb = draw_border,
    .can_draw_border_cb = nema_gfx_can_draw_border,
    .draw_label_cb = draw_label,
    .can_draw_label_cb = nema_gfx_can_draw_label,
    .draw_image_cb = draw_image,
    .can_draw_image_cb = nema_gfx_can_draw_img,
    .draw_layer_cb = draw_layer,
    .can_draw_layer_cb = nema_gfx_can_draw_layer,
#if LV_USE_NEMA_VG
    .draw_arc_cb = draw_arc,
    .can_draw_arc_cb = nema_gfx_can_draw_arc,
#endif
    .draw_line_cb = draw_line,
    .can_draw_line_cb = nema_gfx_can_draw_line,
    .draw_triangle_cb = draw_triangle,
    .can_draw_triangle_cb = nema_gfx_can_draw_triangle,
#if LV_USE_VECTOR_GRAPHIC && LV_USE_NEMA_VG
    .draw_vector_cb = draw_vector,
    .can_draw_vector_cb = nema_gfx_can_draw_vector,
#endif
};

/**********************
 *      MACROS
 **********************/

/**********************
 *   GLOBAL FUNCTIONS
 **********************/

void lv_draw_nema_gfx_init(void)
{
    lv_draw_nema_gfx_unit_t * draw_nema_gfx_unit = lv_draw_create_unit(sizeof(lv_draw_nema_gfx_unit_t));
    /*Initialize NemaGFX*/
    nema_init();

    lv_draw_buf_nema_gfx_init_handlers();

    draw_nema_gfx_unit->base_unit.delete_cb = nema_gfx_delete;
    draw_nema_gfx_unit->base_unit.wait_for_finish_cb = nema_gfx_wait_for_finish;
    draw_nema_gfx_unit->base_unit.name = "NEMA_GFX";
    draw_nema_gfx_unit->base_unit.draw_cbs = &draw_cbs;
    draw_nema_gfx_unit->base_unit.fallback = lv_draw_sw_get_draw_unit();

#if LV_USE_NEMA_VG
    /*Initialize NemaVG */
    nema_vg_init(LV_NEMA_GFX_MAX_RESX, LV_NEMA_GFX_MAX_RESY);
    /* Allocate VG Buffers*/
    draw_nema_gfx_unit->paint = nema_vg_paint_create();
    draw_nema_gfx_unit->gradient = nema_vg_grad_create();
    draw_nema_gfx_unit->path = nema_vg_path_create();
    /*Initialize Freetype Support*/
    lv_draw_nema_gfx_label_init(&(draw_nema_gfx_unit->base_unit));
#endif
    /*Create GPU Command List*/
    draw_nema_gfx_unit->cl = nema_cl_create();
    /*Bind Command List*/
    nema_cl_bind_circular(&(draw_nema_gfx_unit->cl));

}

void lv_draw_nema_gfx_deinit(void)
{
    return;
}

/**********************
 *   STATIC FUNCTIONS
 **********************/
static void nema_gfx_init_handlers(lv_draw_buf_handlers_t * handlers)
{
#if LV_NEMA_USE_CACHE
    handlers->invalidate_cache_cb = lv_draw_nema_gfx_invalidate_cache;
    handlers->flush_cache_cb = lv_draw_nema_gfx_flush_cache;
#endif
}

static void lv_draw_buf_nema_gfx_init_handlers(void)
{
    nema_gfx_init_handlers(lv_draw_buf_get_handlers());
    nema_gfx_init_handlers(lv_draw_buf_get_font_handlers());
    nema_gfx_init_handlers(lv_draw_buf_get_image_handlers());
}

static int32_t nema_gfx_wait_for_finish(lv_draw_unit_t * draw_unit)
{
    lv_draw_nema_gfx_unit_t * draw_nema_gfx_unit = (lv_draw_nema_gfx_unit_t *)draw_unit;
    nema_cl_submit(&(draw_nema_gfx_unit->cl));
    nema_cl_wait(&(draw_nema_gfx_unit->cl));
    return 1;
}

/**
 * Check if the GPU can write to the layer: else the draw is left to the fallback unit
 */
static bool layer_cf_supported(const lv_layer_t * layer)
{
    return lv_nemagfx_cf_to_nema(layer->color_format) != LV_NEMA_GFX_CF_UNSUPPORTED;
}

static bool nema_gfx_can_draw_fill(lv_draw_unit_t * draw_unit, lv_layer_t * layer, const lv_draw_fill_dsc_t * dsc)
{
    LV_UNUSED(draw_unit);
    if(!layer_cf_supported(layer)) return false;
#if LV_USE_NEMA_VG
    LV_UNUSED(dsc);
    return true;
#else
    return dsc->grad.dir == (lv_grad_dir_t)LV_GRAD_DIR_NONE;
#endif
}

static bool nema_gfx_can_draw_border(lv_draw_unit_t * draw_unit, lv_layer_t * layer, const lv_draw_border_dsc_t * dsc)
{
    LV_UNUSED(draw_unit);
    if(!layer_cf_supported(layer)) return false;
    return (!(dsc->side != (lv_border_side_t)LV_BORDER_SIDE_FULL && dsc->radius > 0)) &&
           (dsc->radius > dsc->width);
}

static bool nema_gfx_can_draw_label(lv_draw_unit_t * draw_unit, lv_layer_t * layer, const lv_draw_label_dsc_t * dsc)
{
    LV_UNUSED(draw_unit);
    if(!layer_cf_supported(layer)) return false;
    const lv_font_fmt_txt_dsc_t * fdsc = (const lv_font_fmt_txt_dsc_t *)(dsc->font->dsc);
    return fdsc->bitmap_format != LV_FONT_FMT_TXT_COMPRESSED;
}

static bool nema_gfx_can_draw_img(lv_draw_unit_t * draw_unit, lv_layer_t * layer, const lv_draw_image_dsc_t * dsc)
{
    LV_UNUSED(draw_unit);
    if(!layer_cf_supported(layer)) return false;
    const lv_image_dsc_t * img_dsc = dsc->src;
    return img_dsc_supported(dsc, img_dsc->header.cf);
}

static bool nema_gfx_can_draw_line(lv_draw_unit_t * draw_unit, lv_layer_t * layer, const lv_draw_line_dsc_t * dsc)
{
    LV_UNUSED(draw_unit);
    if(!layer_cf_supported(layer)) return false;
    bool is_dashed = (dsc->dash_width && dsc->dash_gap);
    return !is_dashed && !(dsc->round_end || dsc->round_start);
}

static bool nema_gfx_can_draw_triangle(lv_draw_unit_t * draw_unit, lv_layer_t * layer,
                                       const lv_draw_triangle_dsc_t * dsc)
{
    LV_UNUSED(draw_unit);
    if(!layer_cf_supported(layer)) return false;
#if LV_USE_NEMA_VG
    LV_UNUSED(dsc);
    return true;
#else
    return dsc->grad.dir == (lv_grad_dir_t)LV_GRAD_DIR_NONE;
#endif
}

static bool nema_gfx_can_draw_layer(lv_draw_unit_t * draw_unit, lv_layer_t * layer, const lv_draw_image_dsc_t * dsc)
{
    LV_UNUSED(draw_unit);
    if(!layer_cf_supported(layer)) return false;
    /*The layer to draw is read like an image*/
    const lv_layer_t * layer_to_draw = dsc->src;
    return img_dsc_supported(dsc, layer_to_draw->color_format);
}

/**
 * Check if the GPU can draw an image or a layer of the color format `src_cf` with the options of `dsc`
 */
static bool img_dsc_supported(const lv_draw_image_dsc_t * dsc, lv_color_format_t src_cf)
{
    if(!lv_nemagfx_is_cf_supported(src_cf)) return false;
    if(dsc->blend_mode == LV_BLEND_MODE_SUBTRACTIVE) return false;

    bool recolor = dsc->recolor_opa > LV_OPA_MIN;
    /*Guard for previous NemaGFX Version*/
#ifndef NEMA_BLOP_RECOLOR
    if(recolor) return false;
#endif
    /*The GPU mixes the recolor without weighting it by alpha, which is wrong for premultiplied colors*/
    return !(recolor && src_cf == LV_COLOR_FORMAT_ARGB8888_PREMULTIPLIED);
}

#if LV_USE_NEMA_VG
static bool nema_gfx_can_draw_arc(lv_draw_unit_t * draw_unit, lv_layer_t * layer, const lv_draw_arc_dsc_t * dsc)
{
    LV_UNUSED(draw_unit);
    LV_UNUSED(dsc);
    return layer_cf_supported(layer);
}
#endif

#if LV_USE_VECTOR_GRAPHIC && LV_USE_NEMA_VG
static bool nema_gfx_can_draw_vector(lv_draw_unit_t * draw_unit, lv_layer_t * layer,
                                     const lv_draw_vector_dsc_t * dsc)
{
    LV_UNUSED(draw_unit);
    LV_UNUSED(dsc);
    return layer_cf_supported(layer);
}
#endif

/**
 * Write the CPU cache of the part of `area` inside the clip area back before the GPU draws
 * @param buf_area  store that part here, relative to the layer's buffer
 * @return          false if `area` is fully clipped
 */
static bool draw_begin(lv_layer_t * layer, const lv_area_t * clip_area, const lv_area_t * area, lv_area_t * buf_area)
{
    if(!lv_area_intersect(buf_area, area, clip_area)) return false;
    lv_area_move(buf_area, -layer->buf_area.x1, -layer->buf_area.y1);
    lv_draw_buf_flush_cache(layer->draw_buf, buf_area);
    return true;
}

/**
 * Wait until the GPU has stopped accessing the buffers, then invalidate the CPU cache of `buf_area`
 */
static void draw_end(lv_draw_unit_t * draw_unit, lv_layer_t * layer, const lv_area_t * buf_area)
{
    lv_draw_nema_gfx_unit_t * u = (lv_draw_nema_gfx_unit_t *)draw_unit;
    nema_cl_wait(&(u->cl));

    lv_draw_buf_invalidate_cache(layer->draw_buf, buf_area);
}

static void draw_fill(lv_draw_unit_t * draw_unit, lv_layer_t * layer, const lv_area_t * clip_area,
                      const lv_draw_fill_dsc_t * dsc, const lv_area_t * coords)
{
    lv_area_t buf_area;
    if(!draw_begin(layer, clip_area, coords, &buf_area)) return;
    lv_draw_nema_gfx_fill(draw_unit, layer, clip_area, dsc, coords);
    draw_end(draw_unit, layer, &buf_area);
}

static void draw_border(lv_draw_unit_t * draw_unit, lv_layer_t * layer, const lv_area_t * clip_area,
                        const lv_draw_border_dsc_t * dsc, const lv_area_t * coords)
{
    lv_area_t buf_area;
    if(!draw_begin(layer, clip_area, coords, &buf_area)) return;
    lv_draw_nema_gfx_border(draw_unit, layer, clip_area, dsc, coords);
    draw_end(draw_unit, layer, &buf_area);
}

static void draw_label(lv_draw_unit_t * draw_unit, lv_layer_t * layer, const lv_area_t * clip_area,
                       const lv_draw_label_dsc_t * dsc, const lv_area_t * coords)
{
    lv_area_t buf_area;
    if(!draw_begin(layer, clip_area, coords, &buf_area)) return;
    lv_draw_nema_gfx_label(draw_unit, layer, clip_area, dsc, coords);
    draw_end(draw_unit, layer, &buf_area);
}

static void draw_image(lv_draw_unit_t * draw_unit, lv_layer_t * layer, const lv_area_t * clip_area,
                       const lv_draw_image_dsc_t * dsc, const lv_area_t * coords)
{
    lv_area_t area;
    lv_draw_image_get_transformed_area(&area, dsc, coords);
    lv_area_t buf_area;
    if(!draw_begin(layer, clip_area, &area, &buf_area)) return;
    lv_draw_nema_gfx_img(draw_unit, layer, clip_area, dsc, coords);
    draw_end(draw_unit, layer, &buf_area);
}

static void draw_layer(lv_draw_unit_t * draw_unit, lv_layer_t * layer, const lv_area_t * clip_area,
                       const lv_draw_image_dsc_t * dsc, const lv_area_t * coords)
{
    lv_area_t area;
    lv_draw_image_get_transformed_area(&area, dsc, coords);
    lv_area_t buf_area;
    if(!draw_begin(layer, clip_area, &area, &buf_area)) return;
    lv_draw_nema_gfx_layer(draw_unit, layer, clip_area, dsc, coords);
    draw_end(draw_unit, layer, &buf_area);
}

#if LV_USE_NEMA_VG
static void draw_arc(lv_draw_unit_t * draw_unit, lv_layer_t * layer, const lv_area_t * clip_area,
                     const lv_draw_arc_dsc_t * dsc, const lv_area_t * coords)
{
    lv_area_t buf_area;
    if(!draw_begin(layer, clip_area, coords, &buf_area)) return;
    lv_draw_nema_gfx_arc(draw_unit, layer, clip_area, dsc, coords);
    draw_end(draw_unit, layer, &buf_area);
}
#endif

static void draw_line(lv_draw_unit_t * draw_unit, lv_layer_t * layer, const lv_area_t * clip_area,
                      const lv_draw_line_dsc_t * dsc)
{
    lv_area_t buf_area;
    if(!draw_begin(layer, clip_area, clip_area, &buf_area)) return;
    lv_draw_line_iterate(layer, clip_area, dsc, lv_draw_nema_gfx_line, draw_unit);
    draw_end(draw_unit, layer, &buf_area);
}

static void draw_triangle(lv_draw_unit_t * draw_unit, lv_layer_t * layer, const lv_area_t * clip_area,
                          const lv_draw_triangle_dsc_t * dsc)
{
    lv_area_t buf_area;
    if(!draw_begin(layer, clip_area, clip_area, &buf_area)) return;
    lv_draw_nema_gfx_triangle(draw_unit, layer, clip_area, dsc);
    draw_end(draw_unit, layer, &buf_area);
}

#if LV_USE_VECTOR_GRAPHIC && LV_USE_NEMA_VG
static void draw_vector(lv_draw_unit_t * draw_unit, lv_layer_t * layer, const lv_area_t * clip_area,
                        const lv_draw_vector_dsc_t * dsc)
{
    lv_area_t buf_area;
    if(!draw_begin(layer, clip_area, clip_area, &buf_area)) return;
    lv_draw_nema_gfx_vector(draw_unit, layer, clip_area, dsc);
    draw_end(draw_unit, layer, &buf_area);
}
#endif

static int32_t nema_gfx_delete(lv_draw_unit_t * draw_unit)
{
#if LV_USE_NEMA_VG
    /*Free VG Buffers*/
    lv_draw_nema_gfx_unit_t * draw_nema_gfx_unit = (lv_draw_nema_gfx_unit_t *) draw_unit;
    nema_vg_paint_destroy(draw_nema_gfx_unit->paint);
    nema_vg_path_destroy(draw_nema_gfx_unit->path);
    nema_vg_grad_destroy(draw_nema_gfx_unit->gradient);
#endif

#if LV_USE_NEMA_VG == 0
    LV_UNUSED(draw_unit);
#endif
    return 0;
}

#endif
