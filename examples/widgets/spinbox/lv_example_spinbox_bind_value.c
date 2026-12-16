/**
 * @file lv_example_spinbox_bind_value.c
 */

#include "../../lv_examples.h"
#if LV_USE_SPINBOX && LV_BUILD_EXAMPLES

static lv_subject_t * subject_value;

static void set_subject_cb(lv_event_t * e)
{
    LV_UNUSED(e);
    lv_subject_set_int(subject_value, lv_subject_get_int(subject_value) - 1);
}

static void set_subject_cb_2(lv_event_t * e)
{
    LV_UNUSED(e);
    lv_subject_set_int(subject_value, lv_subject_get_int(subject_value) - 1);
}

static void set_subject_cb_3(lv_event_t * e)
{
    LV_UNUSED(e);
    lv_subject_set_int(subject_value, lv_subject_get_int(subject_value) + 1);
}

static void set_subject_cb_4(lv_event_t * e)
{
    LV_UNUSED(e);
    lv_subject_set_int(subject_value, lv_subject_get_int(subject_value) + 1);
}

/**
 * @title Spinbox bind value
 * @brief Spinbox edits a subject; a bound arc visualises the same number.
 *
 * The spinbox, the arc, and the +/- buttons all use `subject_value`: the first two
 * through `bind_value`, the buttons by writing it with `<set_subject_event>`. The arc
 * tracks every step without any explicit redraw call. Use this pattern whenever a numeric editor
 * and a graphical indicator both refer to the same underlying quantity.
 */
void lv_example_spinbox_bind_value(void)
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

    /* 💡 Tap - or +, or drag the arc; both follow because they bind to `subject_value`. */
    lv_obj_t * arc = lv_arc_create(screen);
    lv_obj_set_size(arc, 160, 160);
    lv_arc_bind_value(arc, subject_value);
    lv_obj_set_align(arc, LV_ALIGN_CENTER);
    lv_obj_t * spinbox = lv_spinbox_create(arc);
    lv_obj_set_width(spinbox, 80);
    lv_spinbox_set_digit_count(spinbox, 3);
    lv_spinbox_set_min_value(spinbox, 0);
    lv_spinbox_set_max_value(spinbox, 100);
    lv_spinbox_set_step(spinbox, 1);
    lv_spinbox_bind_value(spinbox, subject_value);
    lv_obj_set_align(spinbox, LV_ALIGN_CENTER);
    lv_obj_set_y(spinbox, -20);

    lv_obj_t * button_1 = lv_button_create(arc);
    lv_obj_set_align(button_1, LV_ALIGN_CENTER);
    lv_obj_set_y(button_1, 20);
    lv_obj_set_x(button_1, -20);
    lv_obj_set_size(button_1, 30, 30);
    lv_obj_t * label_1 = lv_label_create(button_1);
    lv_label_set_text(label_1, "-");
    lv_obj_set_align(label_1, LV_ALIGN_CENTER);

    lv_obj_add_event_cb(button_1, set_subject_cb, LV_EVENT_CLICKED, NULL);
    lv_obj_add_event_cb(button_1, set_subject_cb_2, LV_EVENT_LONG_PRESSED_REPEAT, NULL);

    lv_obj_t * button_2 = lv_button_create(arc);
    lv_obj_set_align(button_2, LV_ALIGN_CENTER);
    lv_obj_set_y(button_2, 20);
    lv_obj_set_x(button_2, 20);
    lv_obj_set_size(button_2, 30, 30);
    lv_obj_t * label_2 = lv_label_create(button_2);
    lv_label_set_text(label_2, "+");
    lv_obj_set_align(label_2, LV_ALIGN_CENTER);

    lv_obj_add_event_cb(button_2, set_subject_cb_3, LV_EVENT_CLICKED, NULL);
    lv_obj_add_event_cb(button_2, set_subject_cb_4, LV_EVENT_LONG_PRESSED_REPEAT, NULL);
}
#endif
