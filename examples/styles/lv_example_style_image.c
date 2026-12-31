/**
 * @file lv_example_style_image.c
 */

#include "../lv_examples.h"
#if LV_USE_IMAGE && LV_BUILD_EXAMPLES

#define ACCENT (lv_color_hex(0x2196f3))

/**
 * @title Image recolor
 * @brief Tint and frame an image purely through style properties.
 *
 * `image_recolor` with `image_recolor_opa="50%"` mixes a blue tint into the
 * bitmap without touching the source, and the `radius`, `bg_color`, and
 * `border_*` on the same style put a frame around it.
 */
void lv_example_style_image(void)
{
    LV_IMAGE_DECLARE(img_example_lvgl_logo);

    static lv_style_t style_img;

    static bool inited = false;

    if(!inited) {
        lv_style_init(&style_img);
        lv_style_set_radius(&style_img, 5);
        lv_style_set_bg_opa(&style_img, (255 * 100 / 100));
        lv_style_set_bg_color(&style_img, lv_color_hex(0xf5f5f5));
        lv_style_set_border_width(&style_img, 2);
        lv_style_set_border_color(&style_img, ACCENT);
        lv_style_set_image_recolor(&style_img, ACCENT);
        lv_style_set_image_recolor_opa(&style_img, (255 * 50 / 100));

        inited = true;
    }

    lv_obj_t * screen = lv_screen_active();

    /* 💡 The bitmap is tinted by style alone; lower `image_recolor_opa` to fade the tint. */
    lv_obj_t * image = lv_image_create(screen);
    lv_image_set_src(image, &img_example_lvgl_logo);
    lv_obj_set_align(image, LV_ALIGN_CENTER);
    lv_obj_add_style(image, &style_img, 0);
}
#endif
