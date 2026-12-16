/**
 * @file lv_example_arc_value_range.c
 */

#include "../../lv_examples.h"
#if LV_USE_ARC && LV_BUILD_EXAMPLES

/**
 * @title Arc value and range
 * @brief Map a custom numeric range onto the background arc.
 *
 * The arc covers -20..220 instead of the default 0..100. The indicator length depends on
 * (value - min_value) / (max_value - min_value), so the range can have any size and can
 * even cross zero.
 */
void lv_example_arc_value_range(void)
{
    static lv_subject_t * subject_value;

    static bool inited = false;

    if(!inited) {
        subject_value = lv_subject_create(LV_SUBJECT_TYPE_INT);
        lv_subject_set_min_value_int(subject_value, 0);
        lv_subject_set_max_value_int(subject_value, 100);
        lv_subject_set_int(subject_value, 50);
        inited = true;
    }

    lv_obj_t * screen = lv_screen_active();
    lv_obj_set_flex_flow(screen, LV_FLEX_FLOW_ROW);
    lv_obj_set_style_flex_main_place(screen, LV_FLEX_ALIGN_SPACE_EVENLY, 0);
    lv_obj_set_style_flex_track_place(screen, LV_FLEX_ALIGN_CENTER, 0);

    /* Arc with a custom range that crosses zero */
    lv_obj_t * arc = lv_arc_create(screen);
    lv_obj_set_size(arc, 120, 120);
    lv_arc_set_min_value(arc, -20);
    lv_arc_set_max_value(arc, 220);
    lv_arc_set_bg_start_angle(arc, 135);
    lv_arc_set_bg_end_angle(arc, 45);
    lv_arc_bind_value(arc, subject_value);
    lv_obj_t * label_1 = lv_label_create(arc);
    lv_obj_set_align(label_1, LV_ALIGN_CENTER);
    lv_obj_set_y(label_1, -10);
    lv_label_bind_text(label_1, subject_value, NULL);

    lv_obj_t * label_2 = lv_label_create(arc);
    lv_obj_set_align(label_2, LV_ALIGN_CENTER);
    lv_obj_set_y(label_2, 10);
    lv_label_set_text(label_2, "[-20..220]");
}
#endif
