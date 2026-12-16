/**
 * @file lv_example_checkbox_bind_checked.c
 */

#include "../../lv_examples.h"
#if LV_USE_CHECKBOX && LV_BUILD_EXAMPLES

static lv_subject_t * subject_flag;

static void label_hidden_binding_cb(lv_observer_t * observer, lv_subject_t * subject)
{
    LV_UNUSED(subject);
    lv_obj_t * obj = lv_observer_get_target_obj(observer);
    lv_obj_set_hidden(obj, lv_subject_get_int(subject_flag) == 0);
}

/**
 * @title Checkbox bind checked and hidden
 * @brief A checkbox drives an int subject; a sibling label hides when the subject is zero.
 *
 * `bind_checked` connects the checkbox's checked state to `subject_flag` (0 or 1).
 * The note label sets `hidden` to the expression `{subject_flag == 0}`, so it only
 * shows once the box is ticked.
 */
void lv_example_checkbox_bind_checked(void)
{
    static bool inited = false;

    if(!inited) {
        subject_flag = lv_subject_create(LV_SUBJECT_TYPE_INT);
        lv_subject_set_int(subject_flag, 0);
        inited = true;
    }

    lv_obj_t * screen = lv_screen_active();

    /* 💡 Toggle the checkbox; the note appears/disappears as `subject_flag` flips between 0 and 1. */
    lv_obj_t * checkbox = lv_checkbox_create(screen);
    lv_checkbox_set_text(checkbox, "Show extra details");
    lv_obj_set_align(checkbox, LV_ALIGN_CENTER);
    lv_obj_bind_checked(checkbox, subject_flag);

    lv_obj_t * label = lv_label_create(screen);
    lv_label_set_text(label, "Visible while the box is ticked.");
    lv_obj_set_align(label, LV_ALIGN_CENTER);
    lv_obj_set_y(label, 30);
    lv_subject_add_observer_obj(subject_flag, label_hidden_binding_cb, label, NULL);
}
#endif
