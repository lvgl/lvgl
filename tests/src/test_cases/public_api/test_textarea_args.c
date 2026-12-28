#if LV_BUILD_TEST
#include "../lvgl.h"

#include "unity/unity.h"

void setUp(void)
{
}

void tearDown(void)
{
    lv_obj_clean(lv_screen_active());
}

void test_textarea_placeholder_text_translation_tag_rejects_invalid_tag(void)
{
    lv_obj_t * textarea = lv_textarea_create(lv_screen_active());
    lv_textarea_set_placeholder_text(textarea, "Hint");

    lv_textarea_set_placeholder_text_translation_tag(textarea, NULL);
    TEST_ASSERT_EQUAL_STRING("Hint", lv_textarea_get_placeholder_text(textarea));

    lv_textarea_set_placeholder_text_translation_tag(textarea, "");
    TEST_ASSERT_EQUAL_STRING("Hint", lv_textarea_get_placeholder_text(textarea));
}

#endif /*LV_BUILD_TEST*/
