/**
 * @file test_obj_style_cache.c
 * Tests for updating the object style cache from `lv_obj_refresh_style`
 */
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

/*A property added after the style was attached should be found once the cache is refreshed*/
void test_obj_style_cache_refresh_inv(void)
{
    static lv_style_t style;
    lv_style_init(&style);

    lv_obj_t * img = lv_image_create(lv_screen_active());
    lv_obj_add_style(img, &style, LV_PART_MAIN);

    lv_style_set_image_recolor_opa(&style, LV_OPA_COVER);
    lv_obj_refresh_style(img, LV_PART_MAIN, LV_STYLE_PROP_INV);

    TEST_ASSERT_EQUAL_UINT8(LV_OPA_COVER, lv_obj_get_style_image_recolor_opa(img, LV_PART_MAIN));

    lv_style_reset(&style);
}

/*`LV_STYLE_PROP_ANY` should refresh the whole cache*/
void test_obj_style_cache_refresh_any(void)
{
    static lv_style_t style;
    lv_style_init(&style);

    lv_obj_t * img = lv_image_create(lv_screen_active());
    lv_obj_add_style(img, &style, LV_PART_MAIN);

    lv_style_set_image_recolor(&style, lv_color_hex(0x123456));
    lv_obj_refresh_style(img, LV_PART_MAIN, LV_STYLE_PROP_ANY);

    TEST_ASSERT_TRUE(lv_color_eq(lv_color_hex(0x123456), lv_obj_get_style_image_recolor(img, LV_PART_MAIN)));

    lv_style_reset(&style);
}

/*`part` can be a full selector (part | state), as the transition code passes it*/
void test_obj_style_cache_refresh_with_state(void)
{
    static lv_style_t style;
    lv_style_init(&style);

    lv_obj_t * img = lv_image_create(lv_screen_active());
    lv_obj_add_style(img, &style, LV_PART_MAIN);
    lv_obj_add_state(img, LV_STATE_CHECKED);

    lv_style_set_image_recolor_opa(&style, LV_OPA_40);
    lv_style_selector_t selector = (lv_style_selector_t)LV_PART_MAIN | (lv_style_selector_t)LV_STATE_CHECKED;
    lv_obj_refresh_style(img, (lv_part_t)selector, LV_STYLE_PROP_ANY);

    TEST_ASSERT_EQUAL_UINT8(LV_OPA_40, lv_obj_get_style_image_recolor_opa(img, LV_PART_MAIN));

    lv_style_reset(&style);
}

/*Refreshing a single property should set the matching cache bit*/
void test_obj_style_cache_refresh_single_prop(void)
{
    static lv_style_t style;
    lv_style_init(&style);

    lv_obj_t * img = lv_image_create(lv_screen_active());
    lv_obj_add_style(img, &style, LV_PART_MAIN);

    lv_style_set_image_recolor_opa(&style, LV_OPA_50);
    lv_obj_refresh_style(img, LV_PART_MAIN, LV_STYLE_IMAGE_RECOLOR_OPA);

    TEST_ASSERT_EQUAL_UINT8(LV_OPA_50, lv_obj_get_style_image_recolor_opa(img, LV_PART_MAIN));

    lv_style_reset(&style);
}

#endif
