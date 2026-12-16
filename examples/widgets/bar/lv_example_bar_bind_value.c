/**
 * @file lv_example_bar_bind_value.c
 */

#include "../../lv_examples.h"
#if LV_USE_BAR && LV_BUILD_EXAMPLES

static lv_subject_t * subject_value;

static void set_subject_cb(lv_event_t * e)
{
    LV_UNUSED(e);
    lv_subject_set_int(subject_value, lv_subject_get_int(subject_value) <= 0 ? 100 : lv_subject_get_int(subject_value) - 5);
}

static void set_subject_cb_2(lv_event_t * e)
{
    LV_UNUSED(e);
    lv_subject_set_int(subject_value, lv_subject_get_int(subject_value) <= 0 ? 100 : lv_subject_get_int(subject_value) - 5);
}

static void set_subject_cb_3(lv_event_t * e)
{
    LV_UNUSED(e);
    lv_subject_set_int(subject_value, lv_subject_get_int(subject_value) >= 100 ? 0 : lv_subject_get_int(subject_value) + 5);
}

static void set_subject_cb_4(lv_event_t * e)
{
    LV_UNUSED(e);
    lv_subject_set_int(subject_value, lv_subject_get_int(subject_value) >= 100 ? 0 : lv_subject_get_int(subject_value) + 5);
}

/**
 * @title Bar bind value with increment buttons
 * @brief Step a bound int subject with +/- buttons and wrap around at the limits.
 *
 * The bar listens to `subject_value`. Each +/- button carries two `<set_subject_event>`
 * children — one on `clicked` and one on `long_pressed_repeat` — so a tap steps by 5 and
 * a hold keeps repeating. The `value` expression adds or subtracts the step, and wraps
 * around once the limit is reached: hold + at 100 to see it jump back to 0.
 */
void lv_example_bar_bind_value(void)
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

    /* 💡 Tap +/- to step; hold to repeat. At the limit the value wraps around. */
    lv_obj_t * bar = lv_bar_create(screen);
    lv_obj_set_size(bar, lv_pct(90), 20);
    lv_bar_bind_value(bar, subject_value);

    lv_obj_t * container = lv_obj_create(screen);
    lv_obj_set_flex_flow(container, LV_FLEX_FLOW_ROW);
    lv_obj_set_style_flex_cross_place(container, LV_FLEX_ALIGN_CENTER, 0);
    lv_obj_set_style_flex_main_place(container, LV_FLEX_ALIGN_SPACE_BETWEEN, 0);
    lv_obj_set_style_pad_column(container, 12, 0);
    lv_obj_set_style_bg_opa(container, 0, 0);
    lv_obj_set_style_border_width(container, 0, 0);
    lv_obj_set_size(container, 180, LV_SIZE_CONTENT);
    lv_obj_t * button_1 = lv_button_create(container);
    lv_obj_t * label_2 = lv_label_create(button_1);
    lv_obj_set_align(label_2, LV_ALIGN_CENTER);
    lv_label_set_text(label_2, "-");

    lv_obj_add_event_cb(button_1, set_subject_cb, LV_EVENT_CLICKED, NULL);
    lv_obj_add_event_cb(button_1, set_subject_cb_2, LV_EVENT_LONG_PRESSED_REPEAT, NULL);

    lv_obj_t * label_1 = lv_label_create(container);
    lv_label_bind_text(label_1, subject_value, "%d%%");

    lv_obj_t * button_2 = lv_button_create(container);
    lv_obj_t * label_3 = lv_label_create(button_2);
    lv_obj_set_align(label_3, LV_ALIGN_CENTER);
    lv_label_set_text(label_3, "+");

    lv_obj_add_event_cb(button_2, set_subject_cb_3, LV_EVENT_CLICKED, NULL);
    lv_obj_add_event_cb(button_2, set_subject_cb_4, LV_EVENT_LONG_PRESSED_REPEAT, NULL);
}
#endif
