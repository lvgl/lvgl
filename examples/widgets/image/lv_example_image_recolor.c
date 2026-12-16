/**
 * @file lv_example_image_recolor.c
 */

#include "../../lv_examples.h"
#if LV_USE_IMAGE && LV_BUILD_EXAMPLES

static lv_subject_t * subject_opa;

static void image_style_image_recolor_opa_binding_cb(lv_observer_t * observer, lv_subject_t * subject)
{
    LV_UNUSED(subject);
    lv_obj_t * obj = lv_observer_get_target_obj(observer);
    lv_obj_set_style_image_recolor_opa(obj, lv_subject_get_int(subject_opa), 0);
}

/**
 * @title Image recolor
 * @brief Mix a tint into an image; a slider drives the recolor intensity.
 *
 * The image's MAIN part exposes `image_recolor` (the colour to mix in) and
 * `image_recolor_opa` (the intensity, 0..255). Here `image_recolor` is set
 * statically and `image_recolor_opa` follows the `{subject_opa}` expression. The slider
 * writes the same subject, so dragging it retints the image in real time.
 */
void lv_example_image_recolor(void)
{
    LV_IMAGE_DECLARE(img_example_lvgl_logo);

    static bool inited = false;

    if(!inited) {
        subject_opa = lv_subject_create(LV_SUBJECT_TYPE_INT);
        lv_subject_set_min_value_int(subject_opa, 0);
        lv_subject_set_max_value_int(subject_opa, 255);
        lv_subject_set_int(subject_opa, 128);
        inited = true;
    }

    lv_obj_t * screen = lv_screen_active();
    lv_obj_set_flex_flow(screen, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_flex_main_place(screen, LV_FLEX_ALIGN_CENTER, 0);
    lv_obj_set_style_flex_cross_place(screen, LV_FLEX_ALIGN_CENTER, 0);
    lv_obj_set_style_flex_track_place(screen, LV_FLEX_ALIGN_CENTER, 0);
    lv_obj_set_style_pad_row(screen, 16, 0);

    /* 💡 Drag the slider; the logo's tint fades in and out as `subject_opa` (0..255) moves. */
    lv_obj_t * image = lv_image_create(screen);
    lv_image_set_src(image, &img_example_lvgl_logo);
    lv_obj_set_style_image_recolor(image, lv_color_hex(0x6366f1), 0);
    lv_subject_add_observer_obj(subject_opa, image_style_image_recolor_opa_binding_cb, image, NULL);

    lv_obj_t * slider = lv_slider_create(screen);
    lv_obj_set_width(slider, 240);
    lv_slider_set_min_value(slider, 0);
    lv_slider_set_max_value(slider, 255);
    lv_slider_bind_value(slider, subject_opa);

    lv_obj_t * label = lv_label_create(screen);
    lv_label_bind_text(label, subject_opa, "recolor_opa = %d / 255");
}
#endif
