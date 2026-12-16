/**
 * @file lv_example_checkbox_states.c
 */

#include "../../lv_examples.h"
#if LV_USE_CHECKBOX && LV_BUILD_EXAMPLES

/**
 * @title Checkbox states
 * @brief Show unchecked, checked, and disabled tick boxes.
 *
 * Each checkbox carries the same text but advertises a different state. The
 * `checked` and `disabled` attributes set the initial state and can be combined.
 */
void lv_example_checkbox_states(void)
{
    lv_obj_t * screen = lv_screen_active();
    lv_obj_set_flex_flow(screen, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_flex_main_place(screen, LV_FLEX_ALIGN_CENTER, 0);
    lv_obj_set_style_flex_cross_place(screen, LV_FLEX_ALIGN_CENTER, 0);
    lv_obj_set_style_flex_track_place(screen, LV_FLEX_ALIGN_CENTER, 0);
    lv_obj_set_style_pad_row(screen, 16, 0);

    /* Default unchecked */
    lv_obj_t * checkbox_1 = lv_checkbox_create(screen);
    lv_checkbox_set_text(checkbox_1, "Unchecked");

    /* Checked */
    lv_obj_t * checkbox_2 = lv_checkbox_create(screen);
    lv_checkbox_set_text(checkbox_2, "Checked");
    lv_obj_set_checked(checkbox_2, true);

    /* Disabled */
    lv_obj_t * checkbox_3 = lv_checkbox_create(screen);
    lv_checkbox_set_text(checkbox_3, "Disabled");
    lv_obj_set_disabled(checkbox_3, true);

    /* Disabled and checked */
    lv_obj_t * checkbox_4 = lv_checkbox_create(screen);
    lv_checkbox_set_text(checkbox_4, "Disabled + Checked");
    lv_obj_set_disabled(checkbox_4, true);
    lv_obj_set_checked(checkbox_4, true);
}
#endif
