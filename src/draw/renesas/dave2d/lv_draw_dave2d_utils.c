/**
 * @file lv_draw_dave2d_utils.c
 *
 */

/*********************
 *      INCLUDES
 *********************/
#include "lv_draw_dave2d.h"
#include "../../lv_draw_buf_private.h"
#include "../../../misc/lv_area_private.h"

#if LV_USE_DRAW_DAVE2D

/*********************
 *      DEFINES
 *********************/

/**********************
 *      TYPEDEFS
 **********************/

/**********************
 *  STATIC PROTOTYPES
 **********************/

/**********************
 *  STATIC VARIABLES
 **********************/

/**********************
 *      MACROS
 **********************/

/**********************
 *   GLOBAL FUNCTIONS
 **********************/

d2_color  lv_draw_dave2d_lv_colour_to_d2_colour(lv_color_t color)
{
    uint8_t alpha, red, green, blue;

    alpha = 0x00;
    red = color.red ;
    green = color.green ;
    blue = color.blue;
    /*Color depth: 8 (A8), 16 (RGB565), 24 (RGB888), 32 (XRGB8888)*/
    switch(LV_COLOR_DEPTH) {
        case(8):
            LV_ASSERT(0);
            break;
        case(16):
            break;
        case(24):
            break;
        case(32):
            break;

        default:
            break;
    }

    return (alpha) << 24UL
           | (red) << 16UL
           | (green) << 8UL
           | (blue) << 0UL;
}

d2_u32 lv_draw_dave2d_lv_colour_fmt_to_d2_fmt(lv_color_format_t colour_format)
{
    d2_u32 d2_lvgl_mode = 0;

    switch(colour_format) {
        case(LV_COLOR_FORMAT_I1):
            d2_lvgl_mode = d2_mode_i1;
            break;
        case(LV_COLOR_FORMAT_I2):
            d2_lvgl_mode = d2_mode_i2;
            break;
        case(LV_COLOR_FORMAT_I4):
            d2_lvgl_mode = d2_mode_i4;
            break;
        case(LV_COLOR_FORMAT_I8):
            d2_lvgl_mode = d2_mode_i8;
            break;
        case(LV_COLOR_FORMAT_A8):
            d2_lvgl_mode = d2_mode_alpha8;
            break;
        case(LV_COLOR_FORMAT_RGB565):
            d2_lvgl_mode = d2_mode_rgb565;
            break;
        case(LV_COLOR_FORMAT_ARGB1555):
            d2_lvgl_mode = d2_mode_argb1555;
            break;
        case(LV_COLOR_FORMAT_ARGB4444):
            d2_lvgl_mode = d2_mode_argb4444;
            break;
        case(LV_COLOR_FORMAT_ARGB8888):
            d2_lvgl_mode = d2_mode_argb8888;
            break;
        case(LV_COLOR_FORMAT_XRGB8888):
            d2_lvgl_mode = d2_mode_argb8888;
            break;

        case(LV_COLOR_FORMAT_RGB888): //LV_COLOR_FORMAT_RGB888 is a 3 byte format, d2_mode_rgb888 is a 4 byte format, not supported
        default:
            LV_ASSERT(0);
            break;

    }
    return d2_lvgl_mode;
}

void d2_framebuffer_from_layer(d2_device * handle, lv_layer_t * layer)
{
    lv_draw_buf_t * draw_buf = layer->draw_buf;
    lv_area_t buffer_area = layer->buf_area;
    lv_area_move(&buffer_area, -layer->buf_area.x1, -layer->buf_area.y1);

    d2_framebuffer(handle, lv_draw_buf_cpu_get(draw_buf)->data,
                   (d2_s32) draw_buf->header.stride / lv_color_format_get_size(layer->color_format),
                   (d2_u32)lv_area_get_width(&buffer_area),
                   (d2_u32)lv_area_get_height(&buffer_area),
                   lv_draw_dave2d_lv_colour_fmt_to_d2_fmt(layer->color_format));
}

bool lv_draw_dave2d_is_dest_cf_supported(lv_color_format_t cf)
{
    bool result;

    switch(cf) {
        case LV_COLOR_FORMAT_A8:
        case LV_COLOR_FORMAT_RGB565:
        case LV_COLOR_FORMAT_ARGB8888:
        case LV_COLOR_FORMAT_XRGB8888:
        case LV_COLOR_FORMAT_ARGB4444:
            result = true;
            break;

        default:
            result = false;
            break;
    }

    return result;
}

static void render_corner(d2_device * d2, int32_t x1, int32_t y1, int32_t x2, int32_t y2,
                          int32_t cx, int32_t cy, int32_t r, int32_t ring_w, const lv_area_t * clip)
{
    lv_area_t corner = {x1, y1, x2, y2};
    lv_area_t a;
    if(!lv_area_intersect(&a, &corner, clip)) return;

    d2_cliprect(d2, (d2_border)a.x1, (d2_border)a.y1, (d2_border)a.x2, (d2_border)a.y2);
    /*D/AVE 2D coordinates are pixel centers. A ring's radius is its middle*/
    d2_s32 result;
    if(ring_w) {
        /*3/4 px wider, middle 1/4 px out: closest to the SW renderer*/
        result = d2_rendercircle(d2, (d2_point)(D2_FIX4(cx) - D2_FIX4(1) / 2), (d2_point)(D2_FIX4(cy) - D2_FIX4(1) / 2),
                                 (d2_width)(D2_FIX4(r) - D2_FIX4(ring_w) / 2 + D2_FIX4(1) / 4),
                                 (d2_width)(D2_FIX4(ring_w) + D2_FIX4(3) / 4));
    }
    else {
        /*Radius 7/16 px larger: closest to the SW renderer*/
        result = d2_rendercircle(d2, (d2_point)(D2_FIX4(cx) - D2_FIX4(1) / 2), (d2_point)(D2_FIX4(cy) - D2_FIX4(1) / 2),
                                 (d2_width)(D2_FIX4(r) + 7), 0);
    }
    LV_ASSERT(D2_OK == result);
    LV_UNUSED(result);
}

void lv_draw_dave2d_render_corners(d2_device * d2, const lv_area_t * area, int32_t r, int32_t ring_w,
                                   const lv_area_t * clip)
{
    if(r > 0) {
        render_corner(d2, area->x1, area->y1, area->x1 + r - 1, area->y1 + r - 1,
                      area->x1 + r, area->y1 + r, r, ring_w, clip);
        render_corner(d2, area->x2 - r + 1, area->y1, area->x2, area->y1 + r - 1,
                      area->x2 + 1 - r, area->y1 + r, r, ring_w, clip);
        render_corner(d2, area->x2 - r + 1, area->y2 - r + 1, area->x2, area->y2,
                      area->x2 + 1 - r, area->y2 + 1 - r, r, ring_w, clip);
        render_corner(d2, area->x1, area->y2 - r + 1, area->x1 + r - 1, area->y2,
                      area->x1 + r, area->y2 + 1 - r, r, ring_w, clip);
    }

    d2_cliprect(d2, (d2_border)clip->x1, (d2_border)clip->y1, (d2_border)clip->x2, (d2_border)clip->y2);
}

static void render_box(d2_device * d2, int32_t x1, int32_t y1, int32_t x2, int32_t y2)
{
    if(x2 < x1 || y2 < y1) return;
    d2_renderbox(d2, (d2_point)D2_FIX4(x1), (d2_point)D2_FIX4(y1), (d2_width)D2_FIX4(x2 - x1 + 1),
                 (d2_width)D2_FIX4(y2 - y1 + 1));
}

void lv_draw_dave2d_render_rounded_box(d2_device * d2, const lv_area_t * area, int32_t r, const lv_area_t * clip)
{
    lv_draw_dave2d_render_corners(d2, area, r, 0, clip);

    /*Top, middle and bottom bands, not overlapping the corners*/
    render_box(d2, area->x1 + r, area->y1, area->x2 - r, area->y1 + r - 1);
    render_box(d2, area->x1, area->y1 + r, area->x2, area->y2 - r);
    render_box(d2, area->x1 + r, area->y2 - r + 1, area->x2 - r, area->y2);
}

/**********************
 *   STATIC FUNCTIONS
 **********************/

#endif /*LV_USE_DRAW_DAVE2D*/
