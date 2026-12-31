#include "../../lv_examples.h"
#if LV_BUILD_EXAMPLES
#if LV_USE_LOTTIE

/**
 * @title Lottie animation from memory
 * @brief Play a Lottie JSON animation embedded as a C byte array.
 *
 * An `lv_lottie` widget on the active screen receives the approve
 * animation through `lv_lottie_set_src_data`, pointing at the
 * `lv_example_lottie_approve` byte array and its size. The widget
 * allocates a 64x64 buffer with `lv_lottie_create_draw_buf`, then it
 * is centered.
 */
void lv_example_lottie_from_data(void)
{
    extern const uint8_t lv_example_lottie_approve[];
    extern const size_t lv_example_lottie_approve_size;

    lv_obj_t * lottie = lv_lottie_create(lv_screen_active());
    lv_lottie_set_src_data(lottie, lv_example_lottie_approve, lv_example_lottie_approve_size);

    lv_lottie_create_draw_buf(lottie, 64, 64);

    lv_obj_center(lottie);
}

#else

void lv_example_lottie_from_data(void)
{
    /*fallback for online examples*/

    lv_obj_t * label = lv_label_create(lv_screen_active());
    lv_label_set_text(label, "Lottie cannot be previewed online");
    lv_obj_center(label);
}

#endif /*LV_USE_LOTTIE*/

#endif /*LV_BUILD_EXAMPLES*/
