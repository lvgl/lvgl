#include "../../lv_examples.h"

#if LV_USE_ROLLER && LV_DRAW_SW_COMPLEX && LV_BUILD_EXAMPLES && 1

static void generate_mask(lv_draw_buf_t * mask)
{
    /*Create a "8 bit alpha" canvas and clear it*/
    lv_obj_t * canvas = lv_canvas_create(lv_screen_active());
    lv_canvas_set_draw_buf(canvas, mask);
    lv_canvas_fill_bg(canvas, lv_color_white(), LV_OPA_TRANSP);

    lv_layer_t layer;
    lv_canvas_init_layer(canvas, &layer);

    /*Draw a label to the canvas. The result "image" will be used as mask*/
    lv_draw_rect_dsc_t rect_dsc;
    lv_draw_rect_dsc_init(&rect_dsc);
    rect_dsc.bg_grad.dir = LV_GRAD_DIR_VER;
    rect_dsc.bg_grad.stops[0].color = lv_color_black();
    rect_dsc.bg_grad.stops[1].color = lv_color_white();
    rect_dsc.bg_grad.stops[0].opa = LV_OPA_COVER;
    rect_dsc.bg_grad.stops[1].opa = LV_OPA_COVER;
    const lv_draw_buf_header_t * header = lv_draw_buf_get_header(mask);
    lv_area_t a = {0, 0, header->w - 1, header->h / 2 - 10};
    lv_draw_rect(&layer, &rect_dsc, &a);

    a.y1 = header->h / 2 + 10;
    a.y2 = header->h - 1;
    rect_dsc.bg_grad.stops[0].color = lv_color_white();
    rect_dsc.bg_grad.stops[1].color = lv_color_black();
    lv_draw_rect(&layer, &rect_dsc, &a);

    lv_canvas_finish_layer(canvas, &layer);

    /*Comment it to make the mask visible*/
    lv_obj_delete(canvas);
}

/**
 * @title Roller with top and bottom fade
 * @brief Fade the roller edges to black using a generated bitmap mask.
 *
 * The active screen is tinted `LV_PALETTE_BLUE_GREY` and a month roller in
 * `LV_ROLLER_MODE_NORMAL` takes a style that paints it black with white text
 * and no border. A 130x150 `LV_COLOR_FORMAT_L8` draw buffer is filled on a
 * canvas with two `LV_GRAD_DIR_VER` rectangles (black-to-white on top,
 * white-to-black on bottom), leaving the middle opaque. The resulting buffer is
 * attached through `lv_obj_set_style_bitmap_mask_src` so the first and last
 * rows fade out.
 */
void lv_example_roller_fade_mask(void)
{
    lv_obj_set_style_bg_color(lv_screen_active(), lv_palette_main(LV_PALETTE_BLUE_GREY), 0);

    static lv_style_t style;
    lv_style_init(&style);
    lv_style_set_bg_color(&style, lv_color_black());
    lv_style_set_text_color(&style, lv_color_white());
    lv_style_set_border_width(&style, 0);
    lv_style_set_radius(&style, 0);

    lv_obj_t * roller1 = lv_roller_create(lv_screen_active());
    lv_obj_add_style(roller1, &style, 0);
    lv_obj_set_style_bg_opa(roller1, LV_OPA_50, LV_PART_SELECTED);

    lv_roller_set_options(roller1,
                          "January\n"
                          "February\n"
                          "March\n"
                          "April\n"
                          "May\n"
                          "June\n"
                          "July\n"
                          "August\n"
                          "September\n"
                          "October\n"
                          "November\n"
                          "December",
                          LV_ROLLER_MODE_NORMAL);

    lv_obj_center(roller1);
    lv_roller_set_visible_row_count(roller1, 4);

    /* Create the mask to make the top and bottom part of roller faded.
     * The width and height are empirical values for simplicity*/
    const lv_draw_buf_interface_t * ifc = lv_display_get_draw_buf_interface(lv_obj_get_display(roller1));
    lv_draw_buf_t * mask = lv_draw_buf_create_image(ifc, 130, 150, LV_COLOR_FORMAT_L8);
    if(mask == NULL) return;

    generate_mask(mask);
    lv_obj_set_style_bitmap_mask_src(roller1, mask, 0);
}
#endif
