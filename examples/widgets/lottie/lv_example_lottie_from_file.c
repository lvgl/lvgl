#include "../../lv_examples.h"
#if LV_BUILD_EXAMPLES
#if LV_USE_LOTTIE

/**
 * @title Lottie animation from file path
 * @brief Play a Lottie JSON animation loaded through the filesystem driver.
 *
 * An `lv_lottie` widget is created on the active screen and receives
 * its source through `lv_lottie_set_src_file`, pointing at
 * `lvgl/examples/widgets/lottie/lv_example_lottie_approve.json`, so a
 * filesystem driver for the working directory must be registered. The
 * widget allocates a 64x64 buffer with `lv_lottie_create_draw_buf`,
 * then it is centered.
 */
void lv_example_lottie_from_file(void)
{
    lv_obj_t * lottie = lv_lottie_create(lv_screen_active());
    lv_lottie_set_src_file(lottie, "lvgl/examples/widgets/lottie/lv_example_lottie_approve.json");

    lv_lottie_create_draw_buf(lottie, 64, 64);

    lv_obj_center(lottie);
}

#else

void lv_example_lottie_from_file(void)
{
    /*fallback for online examples*/

    lv_obj_t * label = lv_label_create(lv_screen_active());
    lv_label_set_text(label, "Lottie cannot be previewed online");
    lv_obj_center(label);
}

#endif /*LV_USE_LOTTIE*/

#endif /*LV_BUILD_EXAMPLES*/
