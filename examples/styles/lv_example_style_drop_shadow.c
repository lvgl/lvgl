/**
 * @file lv_example_style_drop_shadow.c
 */

#include "../lv_examples.h"
#if LV_USE_ARC && LV_BUILD_EXAMPLES

/**
 * @title Drop shadow
 * @brief Blur the indicator's actual shape into a colored, offset shadow.
 *
 * Unlike `shadow_*`, which is always a rectangle, `drop_shadow_*` blurs the
 * real shape of the part. On `selector="indicator"` the arc's active band
 * gets a red shadow: `drop_shadow_radius="16"` softens it and
 * `drop_shadow_offset_x`/`drop_shadow_offset_y` push it off the curve it traces.
 */
void lv_example_style_drop_shadow(void)
{
    static lv_style_t style_drop;

    static bool inited = false;

    if(!inited) {
        lv_style_init(&style_drop);
        lv_style_set_drop_shadow_color(&style_drop, lv_color_hex(0xf44336));
        lv_style_set_drop_shadow_radius(&style_drop, 16);
        lv_style_set_drop_shadow_opa(&style_drop, (255 * 100 / 100));
        lv_style_set_drop_shadow_offset_x(&style_drop, 5);
        lv_style_set_drop_shadow_offset_y(&style_drop, 10);

        inited = true;
    }

    lv_obj_t * screen = lv_screen_active();
    lv_obj_set_flex_flow(screen, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_flex_main_place(screen, LV_FLEX_ALIGN_CENTER, 0);
    lv_obj_set_style_flex_cross_place(screen, LV_FLEX_ALIGN_CENTER, 0);
    lv_obj_set_style_flex_track_place(screen, LV_FLEX_ALIGN_CENTER, 0);
    lv_obj_set_style_pad_row(screen, 16, 0);

    /* 💡 The shadow follows the arc's curve, not a box; change `drop_shadow_offset_x`/`drop_shadow_offset_y` to slide it. */
    lv_obj_t * arc = lv_arc_create(screen);
    lv_obj_set_size(arc, 150, 150);
    lv_arc_set_min_value(arc, 0);
    lv_arc_set_max_value(arc, 100);
    lv_arc_set_value(arc, 60);
    lv_obj_add_style(arc, &style_drop, LV_PART_INDICATOR);
}
#endif
