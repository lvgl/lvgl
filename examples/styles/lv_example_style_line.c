/**
 * @file lv_example_style_line.c
 */

#include "../lv_examples.h"
#if LV_USE_LINE && LV_BUILD_EXAMPLES

/**
 * @title Line stroke
 * @brief Style a polyline's color, thickness, and rounded end caps.
 *
 * `line_color` and `line_width` set the stroke while `line_rounded="true"`
 * rounds both the end caps and the vertices, so the bends read as smooth
 * curves instead of sharp mitred corners. The point list is fixed — only
 * the stroke style changes how the same polyline looks.
 */
void lv_example_style_line(void)
{
    static lv_style_t style_stroke;

    static bool inited = false;

    if(!inited) {
        lv_style_init(&style_stroke);
        lv_style_set_line_color(&style_stroke, lv_color_hex(0x9e9e9e));
        lv_style_set_line_width(&style_stroke, 6);
        lv_style_set_line_rounded(&style_stroke, true);

        inited = true;
    }

    lv_obj_t * screen = lv_screen_active();

    /* 💡 Raise `line_width` or toggle `line_rounded`; the stroke thickens and the bends round off instead of mitring. */
    lv_obj_t * line = lv_line_create(screen);
    lv_obj_set_align(line, LV_ALIGN_CENTER);
    static const lv_point_precise_t line_points_0[] = {{10, 30}, {60, 90}, {130, 20}, {200, 70}};
    lv_line_set_points(line, line_points_0, 4);
    lv_obj_add_style(line, &style_stroke, 0);
}
#endif
