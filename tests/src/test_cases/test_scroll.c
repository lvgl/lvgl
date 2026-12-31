#if LV_BUILD_TEST
#include "../lvgl.h"
#include "../../lvgl_private.h"
#include "unity/unity.h"

void setUp(void)
{
}

void tearDown(void)
{
    lv_test_mouse_release();
    lv_obj_clean(lv_screen_active());
}

void test_scroll_readjust_goes_back_to_the_start_in_rtl(void)
{
    lv_obj_t * cont = lv_obj_create(lv_screen_active());
    lv_obj_remove_style_all(cont);
    lv_obj_set_style_base_dir(cont, LV_BASE_DIR_RTL, 0);
    lv_obj_set_size(cont, 200, 100);

    lv_obj_t * content = lv_obj_create(cont);
    lv_obj_set_size(content, 600, 50);
    lv_obj_update_layout(cont);
    lv_obj_scroll_by(cont, 30, 0, LV_ANIM_OFF);
    TEST_ASSERT_EQUAL_INT32(30, lv_obj_get_scroll_right(cont));

    /*The content fits now, so it should be back on the right side*/
    lv_obj_set_width(content, 50);
    lv_obj_update_layout(cont);
    lv_obj_readjust_scroll(cont, LV_ANIM_OFF);
    TEST_ASSERT_EQUAL_INT32(0, lv_obj_get_scroll_right(cont));
    TEST_ASSERT_EQUAL_INT32(cont->coords.x2, content->coords.x2);
}

#endif
