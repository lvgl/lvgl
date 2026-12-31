#if LV_BUILD_TEST
#include "../lvgl.h"
#include "../../lvgl_private.h"
#include "unity/unity.h"

void setUp(void)
{
    /* Function run before every test */
}

void tearDown(void)
{
    /* Function run after every test */
    lv_obj_clean(lv_screen_active());
}

typedef struct {
    uint32_t num_gesture;
    float scale;
} click_counts_t;

static void gesture_event_cb(lv_event_t * e)
{
    click_counts_t * counts = lv_event_get_user_data(e);
    counts->scale = lv_event_get_pinch_scale(e);
    ++counts->num_gesture;
}

void test_gesture_pinch(void)
{
    /*Setup button that counts events.*/

    click_counts_t counts;
    lv_memzero(&counts, sizeof(counts));

    lv_obj_t * label = lv_label_create(lv_screen_active());
    lv_obj_set_clickable(label, true);
    lv_obj_set_size(label, 320, 320);
    lv_obj_add_event_cb(label, gesture_event_cb, LV_EVENT_GESTURE, &counts);

    /*Simple multi-touch.*/

    lv_point_t point_begin_0 = {120, 200};
    lv_point_t point_begin_1 = {200, 120};
    lv_point_t point_end_0 = {80, 250};
    lv_point_t point_end_1 = {250, 80};
    lv_test_gesture_pinch(point_begin_0, point_begin_1, point_end_0, point_end_1);
    TEST_ASSERT_GREATER_THAN(0, counts.num_gesture);
}

void test_gesture_counts_a_finger_with_a_large_id_once(void)
{
    lv_indev_t * indev = lv_test_indev_get_indev(LV_INDEV_TYPE_POINTER);
    lv_indev_gesture_recognizer_t * recognizer = &indev->recognizers[LV_INDEV_GESTURE_PINCH];
    lv_indev_touch_data_t touch = {.id = 200, .state = LV_INDEV_STATE_PRESSED, .point = {100, 100}};

    lv_indev_gesture_recognizers_update(indev, &touch, 1);
    touch.point.x = 110;
    lv_indev_gesture_recognizers_update(indev, &touch, 1);
    TEST_ASSERT_EQUAL(1, recognizer->info->finger_cnt);

    touch.state = LV_INDEV_STATE_RELEASED;
    lv_indev_gesture_recognizers_update(indev, &touch, 1);
    TEST_ASSERT_EQUAL(0, recognizer->info->finger_cnt);
}

#endif
