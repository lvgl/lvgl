/**
 * @file lv_example_label_bind_text.c
 */

#include "../../lv_examples.h"
#if LV_USE_LABEL && LV_BUILD_EXAMPLES

static lv_subject_t * subject_text;
static char subject_text_buf[256];
static char subject_text_prev_buf[256];

static void set_subject_cb(lv_event_t * e)
{
    LV_UNUSED(e);
    lv_subject_set_string(subject_text, "Idle");
}

static void set_subject_cb_2(lv_event_t * e)
{
    LV_UNUSED(e);
    lv_subject_set_string(subject_text, "Running");
}

/**
 * @title Label bind text
 * @brief Bind a label to a string subject; buttons rewrite the subject on click.
 *
 * `subject_text` is a string subject from `examples/xml_project/globals.xml`. The
 * label uses `bind_text` to listen for changes. Each button carries a
 * `<set_subject_event>` child that, on click, writes a fixed value into
 * `subject_text` — and the label re-renders automatically.
 */
void lv_example_label_bind_text(void)
{
    static bool inited = false;

    if(!inited) {
        subject_text = lv_subject_create(LV_SUBJECT_TYPE_STRING);
        lv_subject_set_string_buffer_static(subject_text,
                                            subject_text_buf,
                                            subject_text_prev_buf,
                                            256);
        lv_subject_set_string(subject_text, "Hello");
        inited = true;
    }

    lv_obj_t * screen = lv_screen_active();

    /* 💡 Click either button; the label updates because it reads `subject_text` live. */
    lv_obj_t * label_1 = lv_label_create(screen);
    lv_label_bind_text(label_1, subject_text, NULL);
    lv_obj_set_align(label_1, LV_ALIGN_CENTER);
    lv_obj_set_y(label_1, -50);

    lv_obj_t * button_1 = lv_button_create(screen);
    lv_obj_set_align(button_1, LV_ALIGN_CENTER);
    lv_obj_t * label_2 = lv_label_create(button_1);
    lv_obj_set_align(label_2, LV_ALIGN_CENTER);
    lv_label_set_text(label_2, "Idle");

    lv_obj_add_event_cb(button_1, set_subject_cb, LV_EVENT_CLICKED, NULL);

    lv_obj_t * button_2 = lv_button_create(screen);
    lv_obj_set_align(button_2, LV_ALIGN_CENTER);
    lv_obj_set_y(button_2, 50);
    lv_obj_t * label_3 = lv_label_create(button_2);
    lv_obj_set_align(label_3, LV_ALIGN_CENTER);
    lv_label_set_text(label_3, "Running");

    lv_obj_add_event_cb(button_2, set_subject_cb_2, LV_EVENT_CLICKED, NULL);
}
#endif
