/**
 * @file lv_example_slider_bind_state.c
 */

#include "../../lv_examples.h"
#if LV_USE_SLIDER && LV_BUILD_EXAMPLES

static lv_subject_t * subject_value;

static void button_disabled_binding_cb(lv_observer_t * observer, lv_subject_t * subject)
{
    LV_UNUSED(subject);
    lv_obj_t * obj = lv_observer_get_target_obj(observer);
    lv_obj_set_disabled(obj, lv_subject_get_int(subject_value) > 80);
}

/**
 * @title Slider drives another widget's state
 * @brief Bind a button's `disabled` state to a subject driven by a slider's value.
 *
 * The slider edits `subject_value` (0..100). The "Submit" button sets `disabled` to the
 * expression `{subject_value GT 80}`, which is re-evaluated whenever the subject changes —
 * modelling a guard like "block submit when the value is out of range". Slide past 80
 * to watch the button grey out.
 */
void lv_example_slider_bind_state(void)
{
    static bool inited = false;

    if(!inited) {
        subject_value = lv_subject_create(LV_SUBJECT_TYPE_INT);
        lv_subject_set_min_value_int(subject_value, 0);
        lv_subject_set_max_value_int(subject_value, 100);
        lv_subject_set_int(subject_value, 50);
        inited = true;
    }

    lv_obj_t * screen = lv_screen_active();
    lv_obj_set_flex_flow(screen, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_flex_main_place(screen, LV_FLEX_ALIGN_CENTER, 0);
    lv_obj_set_style_flex_cross_place(screen, LV_FLEX_ALIGN_CENTER, 0);
    lv_obj_set_style_flex_track_place(screen, LV_FLEX_ALIGN_CENTER, 0);
    lv_obj_set_style_pad_row(screen, 16, 0);

    /* 💡 Drag past 80: the button becomes disabled; go back to 80 or below to re-enable it. */
    lv_obj_t * slider = lv_slider_create(screen);
    lv_obj_set_width(slider, lv_pct(90));
    lv_slider_bind_value(slider, subject_value);

    lv_obj_t * label_1 = lv_label_create(screen);
    lv_label_bind_text(label_1, subject_value, "Current: %d (disabled above 80)");

    lv_obj_t * button = lv_button_create(screen);
    lv_subject_add_observer_obj(subject_value, button_disabled_binding_cb, button, NULL);
    lv_obj_t * label_2 = lv_label_create(button);
    lv_obj_set_align(label_2, LV_ALIGN_CENTER);
    lv_label_set_text(label_2, "Submit");
}
#endif
