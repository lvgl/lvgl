#if LV_BUILD_TEST
#include "../lvgl_private.h"

#include "unity/unity.h"

/*The interface of the buffers that the default display draws*/
static inline const lv_draw_buf_interface_t * display_ifc(void)
{
    return lv_display_get_draw_buf_interface(lv_display_get_default());
}

void setUp(void)
{
}

void tearDown(void)
{
    lv_obj_clean(lv_screen_active());
}

void test_snapshot_reshape_draw_buf_invalid_params(void)
{
    lv_obj_t * obj = lv_obj_create(lv_screen_active());
    lv_obj_set_size(obj, 50, 40);

    /* Create initial draw buffer */
    lv_draw_buf_t * draw_buf = lv_draw_buf_create_image(display_ifc(), 50, 40,
                                                        LV_COLOR_FORMAT_ARGB8888);
    TEST_ASSERT_NOT_NULL(draw_buf);

    /* Only test NULL buffer, not NULL object (function asserts obj != NULL internally) */
    lv_result_t result = lv_snapshot_reshape_draw_buf(obj, NULL);
    TEST_ASSERT_EQUAL(LV_RESULT_INVALID, result);

    lv_draw_buf_destroy(draw_buf);
}

#endif /*LV_BUILD_TEST*/
