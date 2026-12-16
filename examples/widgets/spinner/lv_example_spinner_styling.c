/**
 * @file lv_example_spinner_styling.c
 */

#include "../../lv_examples.h"
#if LV_USE_SPINNER && LV_BUILD_EXAMPLES

/**
 * @title Spinner styling
 * @brief Style the background ring and the moving arc separately.
 *
 * A spinner has the same parts as an arc: `MAIN` is the static background ring and
 * `INDICATOR` is the moving segment. A faint, thin ring with a thicker, rounded accent
 * segment gives the familiar loading look.
 */
void lv_example_spinner_styling(void)
{
    static lv_style_t style_spinner_main;
    static lv_style_t style_spinner_indicator;

    static bool inited = false;

    if(!inited) {
        lv_style_init(&style_spinner_main);
        lv_style_init(&style_spinner_indicator);
        lv_style_set_arc_color(&style_spinner_main, lv_color_hex(0x6366f1));
        lv_style_set_arc_opa(&style_spinner_main, (255 * 20 / 100));
        lv_style_set_arc_width(&style_spinner_main, 6);
        lv_style_set_arc_color(&style_spinner_indicator, lv_color_hex(0x6366f1));
        lv_style_set_arc_width(&style_spinner_indicator, 12);
        lv_style_set_arc_rounded(&style_spinner_indicator, true);

        inited = true;
    }

    lv_obj_t * screen = lv_screen_active();

    /* 💡 Change `arc_width` or `arc_color` in either style; the ring and the moving segment restyle independently. */
    lv_obj_t * spinner = lv_spinner_create(screen);
    lv_obj_set_size(spinner, 120, 120);
    lv_obj_set_align(spinner, LV_ALIGN_CENTER);
    lv_spinner_set_anim_duration(spinner, 1200);
    lv_spinner_set_arc_sweep(spinner, 180);
    lv_obj_add_style(spinner, &style_spinner_main, LV_PART_MAIN);
    lv_obj_add_style(spinner, &style_spinner_indicator, LV_PART_INDICATOR);
}
#endif
