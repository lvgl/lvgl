/**
 * @file lv_example_obj_bind_style.c
 */

#include "../../lv_examples.h"
#if LV_USE_BUTTON && LV_USE_LABEL && LV_BUILD_EXAMPLES

static lv_subject_t * subject_flag;

static lv_style_t style_dark;

static void container_style_enabled_cb(lv_observer_t * observer, lv_subject_t * subject)
{
    LV_UNUSED(subject);
    lv_obj_t * obj = lv_observer_get_target_obj(observer);
    lv_obj_set_style_enabled(obj, &style_dark, 0, lv_subject_get_int(subject_flag) == 1);
}

static void set_subject_cb(lv_event_t * e)
{
    LV_UNUSED(e);
    lv_subject_set_int(subject_flag, !lv_subject_get_int(subject_flag));
}

/**
 * @title Obj bind style (theme toggle)
 * @brief Turn a named style on and off from a subject.
 *
 * The "dark" style is attached to the panel with `enabled="{subject_flag == 1}"`: it's
 * applied whenever `subject_flag` is 1 and turned off otherwise. The toggle button flips
 * `subject_flag` with `<set_subject_event>` and the `{!subject_flag}` expression. The
 * same pattern works for switching a whole theme.
 */
void lv_example_obj_bind_style(void)
{
    static bool inited = false;

    if(!inited) {
        lv_style_init(&style_dark);
        lv_style_set_bg_color(&style_dark, lv_color_hex(0x1f2937));
        lv_style_set_text_color(&style_dark, lv_color_hex(0xf9fafb));
        lv_style_set_border_color(&style_dark, lv_color_hex(0x4b5563));

        subject_flag = lv_subject_create(LV_SUBJECT_TYPE_INT);
        lv_subject_set_int(subject_flag, 0);
        inited = true;
    }

    lv_obj_t * screen = lv_screen_active();
    lv_obj_set_flex_flow(screen, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_flex_main_place(screen, LV_FLEX_ALIGN_CENTER, 0);
    lv_obj_set_style_flex_cross_place(screen, LV_FLEX_ALIGN_CENTER, 0);
    lv_obj_set_style_flex_track_place(screen, LV_FLEX_ALIGN_CENTER, 0);
    lv_obj_set_style_pad_row(screen, 16, 0);

    /* 💡 Click the toggle to flip `subject_flag` between 0 and 1; `style_dark` turns on and off with it. */
    lv_obj_t * container = lv_obj_create(screen);
    lv_obj_set_size(container, 240, 120);
    lv_obj_set_style_pad_all(container, 16, 0);
    lv_obj_set_style_radius(container, 8, 0);
    lv_obj_set_style_border_width(container, 1, 0);
    lv_obj_add_style(container, &style_dark, 0);
    lv_subject_add_observer_obj(subject_flag, container_style_enabled_cb, container, NULL);
    lv_obj_t * label_1 = lv_label_create(container);
    lv_obj_set_align(label_1, LV_ALIGN_CENTER);
    lv_label_set_text(label_1, "Panel content");

    lv_obj_t * button = lv_button_create(screen);
    lv_obj_t * label_2 = lv_label_create(button);
    lv_obj_set_align(label_2, LV_ALIGN_CENTER);
    lv_label_set_text(label_2, "Toggle theme");

    lv_obj_add_event_cb(button, set_subject_cb, LV_EVENT_CLICKED, NULL);
}
#endif
