/**
 * @file lv_example_label_text_selection.c
 */

#include "../../lv_examples.h"
#if LV_USE_LABEL && LV_BUILD_EXAMPLES

/**
 * @title Label text selection range
 * @brief Highlight a substring inside a label.
 *
 * text_selection_start and text_selection_end take character indices and visually highlight
 * the range between them, useful for showing selected or marked-up text. The example
 * highlights characters 11..16 of the label content.
 */
void lv_example_label_text_selection(void)
{
    lv_obj_t * screen = lv_screen_active();
    lv_obj_set_flex_flow(screen, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_flex_main_place(screen, LV_FLEX_ALIGN_CENTER, 0);
    lv_obj_set_style_flex_cross_place(screen, LV_FLEX_ALIGN_CENTER, 0);
    lv_obj_set_style_flex_track_place(screen, LV_FLEX_ALIGN_CENTER, 0);
    lv_obj_set_style_pad_row(screen, 16, 0);

    /* 💡 Adjust text_selection_start/end to highlight different ranges in the same text. */
    lv_obj_t * label = lv_label_create(screen);
    lv_label_set_text(label, "Selectable text range example");
    lv_label_set_text_selection_start(label, 11);
    lv_label_set_text_selection_end(label, 16);
    lv_obj_set_style_bg_color(label, lv_color_hex(0x9429ff), LV_PART_SELECTED);
    lv_obj_set_style_text_color(label, lv_color_hex(0xffffff), LV_PART_SELECTED);
}
#endif
