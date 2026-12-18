/**
 * @file lv_example_scroll_bind_snap.c
 */

#include "../lv_examples.h"
#if LV_USE_OBSERVER && LV_BUILD_EXAMPLES

static void bullet_observer_cb(lv_observer_t * observer, lv_subject_t * subject)
{
    lv_obj_t * bullet = lv_observer_get_target_obj(observer);
    int32_t idx = lv_obj_get_index(bullet);
    lv_obj_set_state(bullet, LV_STATE_CHECKED, lv_subject_get_int(subject) == idx);
}

static void bullet_click_cb(lv_event_t * e)
{
    lv_obj_t * bullet = lv_event_get_target_obj(e);
    int32_t idx = lv_obj_get_index(bullet);
    lv_subject_t * subject = lv_event_get_user_data(e);
    lv_subject_set_int(subject, idx);
}

/**
 * @title Carousel with page indicators
 * @brief Bind the snapped child of a carousel and a row of bullets to the same subject.
 *
 * `lv_obj_bind_snap` keeps `subject_page` equal to the index of the card the
 * carousel snaps to, updated live while it's dragged. Each bullet is checked
 * while its card is snapped, and clicking a bullet sets the subject, which
 * scrolls its card into the snap position.
 */
void lv_example_scroll_bind_snap(void)
{
    static lv_subject_t * subject_page;
    subject_page = lv_subject_create(LV_SUBJECT_TYPE_INT);

    lv_obj_t * carousel = lv_obj_create(lv_screen_active());
    lv_obj_set_size(carousel, 300, 200);
    lv_obj_align(carousel, LV_ALIGN_TOP_MID, 0, 10);
    lv_obj_set_flex_flow(carousel, LV_FLEX_FLOW_ROW);
    lv_obj_set_scroll_snap_x(carousel, LV_SCROLL_SNAP_CENTER);
    lv_obj_bind_snap(carousel, subject_page);

    lv_obj_t * bullet_row = lv_obj_create(lv_screen_active());
    lv_obj_set_flex_flow(bullet_row, LV_FLEX_FLOW_ROW);
    lv_obj_set_style_flex_main_place(bullet_row, LV_FLEX_ALIGN_CENTER, 0);
    lv_obj_set_size(bullet_row, 300, LV_SIZE_CONTENT);
    lv_obj_align(bullet_row, LV_ALIGN_TOP_MID, 0, 210);

    for(int32_t i = 0; i < 10; i++) {
        lv_obj_t * card = lv_obj_create(carousel);
        lv_obj_set_size(card, lv_pct(100), lv_pct(100));
        lv_obj_t * label = lv_label_create(card);
        lv_label_set_text_fmt(label, "%" LV_PRId32, i);
        lv_obj_center(label);

        /*Checked while its card is snapped*/
        lv_obj_t * bullet = lv_obj_create(bullet_row);
        lv_obj_set_size(bullet, 15, 15);
        lv_obj_set_style_bg_color(bullet, lv_palette_main(LV_PALETTE_BLUE), LV_STATE_CHECKED);
        lv_subject_add_observer_obj(subject_page, bullet_observer_cb, bullet, NULL);
        lv_obj_add_event_cb(bullet, bullet_click_cb, LV_EVENT_CLICKED, subject_page);
        lv_obj_set_scrollbar_mode(bullet, LV_SCROLLBAR_MODE_OFF);
    }
}

#endif
