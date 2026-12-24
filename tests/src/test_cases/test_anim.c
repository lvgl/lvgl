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
    lv_anim_delete_all();
    lv_anim_enable_vsync_mode(false);
}

static void start_cb(lv_anim_t * anim)
{
    (*(int *)lv_anim_get_user_data(anim))++;
}

static void exec_cb(void * var, int32_t v)
{
    int32_t * var_i32 = var;
    *var_i32 = v;
}

static void custom_exec_cb(lv_anim_t * a, int32_t v)
{
    int32_t * var_i32 = a->var;
    *var_i32 = v;
}

void test_anim_delete(void)
{
    int32_t var;

    /*Start an animation*/
    lv_anim_t a;
    lv_anim_init(&a);
    lv_anim_set_var(&a, &var);
    lv_anim_set_values(&a, 0, 100);
    lv_anim_set_exec_cb(&a, exec_cb);
    lv_anim_set_duration(&a, 100);
    lv_anim_start(&a);

    lv_test_wait(20);
    TEST_ASSERT_EQUAL(19, var);

    bool deleted;
    /*Wrong variable, nothing should happen*/
    deleted = lv_anim_delete(&a, exec_cb);
    TEST_ASSERT_FALSE(deleted);

    lv_test_wait(20);
    TEST_ASSERT_EQUAL(39, var);

    /*The value shouldn't change after delete*/
    deleted = lv_anim_delete(&var, exec_cb);
    TEST_ASSERT_TRUE(deleted);

    lv_test_wait(20);
    TEST_ASSERT_EQUAL(39, var);
}

void test_anim_delete_custom(void)
{
    int32_t var;

    /*Start an animation*/
    lv_anim_t a;
    lv_anim_init(&a);
    lv_anim_set_var(&a, &var);
    lv_anim_set_values(&a, 0, 100);
    lv_anim_set_custom_exec_cb(&a, custom_exec_cb);
    lv_anim_set_duration(&a, 100);
    lv_anim_start(&a);

    lv_test_wait(20);
    TEST_ASSERT_EQUAL(19, var);

    bool deleted;
    /*Wrong callback, nothing should happen*/
    deleted = lv_anim_delete(&var, exec_cb);
    TEST_ASSERT_FALSE(deleted);

    lv_test_wait(20);
    TEST_ASSERT_EQUAL(39, var);

    /*The value shouldn't change after delete*/
    deleted = lv_anim_delete(&var, NULL);
    TEST_ASSERT_TRUE(deleted);

    lv_test_wait(20);
    TEST_ASSERT_EQUAL(39, var);
}

void test_anim_custom_delete_and_get(void)
{
    int32_t var;

    lv_anim_t a;
    lv_anim_init(&a);
    lv_anim_set_var(&a, &var);
    lv_anim_set_values(&a, 0, 100);
    lv_anim_set_custom_exec_cb(&a, custom_exec_cb);
    lv_anim_set_duration(&a, 100);
    lv_anim_start(&a);

    lv_test_wait(20);
    TEST_ASSERT_EQUAL(19, var);

    /*The animation is found by its custom exec callback*/
    TEST_ASSERT_NOT_NULL(lv_anim_custom_get(&a, custom_exec_cb));

    /*And deleted by it*/
    TEST_ASSERT_TRUE(lv_anim_custom_delete(&a, custom_exec_cb));
    TEST_ASSERT_NULL(lv_anim_custom_get(&a, custom_exec_cb));

    lv_test_wait(20);
    TEST_ASSERT_EQUAL(19, var);
}

void test_anim_custom_delete_and_get_match_user_data(void)
{
    int32_t var;
    int tag_a;
    int tag_b;

    /*Two animations of the same variable with the same custom exec callback,
     *as bindings make them, told apart only by their user_data*/
    lv_anim_t a;
    lv_anim_init(&a);
    lv_anim_set_var(&a, &var);
    lv_anim_set_values(&a, 0, 100);
    lv_anim_set_custom_exec_cb(&a, custom_exec_cb);
    lv_anim_set_duration(&a, 100);
    lv_anim_set_user_data(&a, &tag_a);
    lv_anim_t * running_a = lv_anim_start(&a);

    lv_anim_t b;
    lv_anim_init(&b);
    lv_anim_set_var(&b, &var);
    lv_anim_set_values(&b, 0, 100);
    lv_anim_set_custom_exec_cb(&b, custom_exec_cb);
    lv_anim_set_duration(&b, 100);
    lv_anim_set_user_data(&b, &tag_b);
    lv_anim_t * running_b = lv_anim_start(&b);

    TEST_ASSERT_EQUAL(2, lv_anim_count_running());

    /*Each template finds its own animation*/
    TEST_ASSERT_EQUAL_PTR(running_a, lv_anim_custom_get(&a, custom_exec_cb));
    TEST_ASSERT_EQUAL_PTR(running_b, lv_anim_custom_get(&b, custom_exec_cb));

    /*Deleting with the first template keeps the second animation*/
    TEST_ASSERT_TRUE(lv_anim_custom_delete(&a, custom_exec_cb));
    TEST_ASSERT_EQUAL(1, lv_anim_count_running());
    TEST_ASSERT_NULL(lv_anim_custom_get(&a, custom_exec_cb));
    TEST_ASSERT_EQUAL_PTR(running_b, lv_anim_custom_get(&b, custom_exec_cb));

    /*NULL still matches every animation of the variable*/
    TEST_ASSERT_TRUE(lv_anim_custom_delete(&b, NULL));
    TEST_ASSERT_EQUAL(0, lv_anim_count_running());
}

void test_anim_custom_delete_with_the_running_animation(void)
{
    int32_t var;
    int tag_a;
    int tag_b;

    lv_anim_t a;
    lv_anim_init(&a);
    lv_anim_set_var(&a, &var);
    lv_anim_set_values(&a, 0, 100);
    lv_anim_set_custom_exec_cb(&a, custom_exec_cb);
    lv_anim_set_duration(&a, 100);
    lv_anim_set_user_data(&a, &tag_a);
    lv_anim_t * running_a = lv_anim_start(&a);

    lv_anim_t b;
    lv_anim_init(&b);
    lv_anim_set_var(&b, &var);
    lv_anim_set_values(&b, 0, 100);
    lv_anim_set_custom_exec_cb(&b, custom_exec_cb);
    lv_anim_set_duration(&b, 100);
    lv_anim_set_user_data(&b, &tag_b);
    lv_anim_t * running_b = lv_anim_start(&b);

    /*The running animation is freed by the deletion, so its fields must be read before.
     *The second animation is compared after the first one is freed.*/
    TEST_ASSERT_TRUE(lv_anim_custom_delete(running_a, custom_exec_cb));
    TEST_ASSERT_EQUAL(1, lv_anim_count_running());
    TEST_ASSERT_EQUAL_PTR(running_b, lv_anim_custom_get(&b, custom_exec_cb));
}

void test_anim_pause(void)
{
    int32_t var;

    /*Start an animation*/
    lv_anim_t a;
    lv_anim_init(&a);
    lv_anim_set_var(&a, &var);
    lv_anim_set_values(&a, 0, 100);
    lv_anim_set_exec_cb(&a, exec_cb);
    lv_anim_set_duration(&a, 100);
    lv_anim_t * animation = lv_anim_start(&a);

    lv_test_wait(40);
    TEST_ASSERT_EQUAL(39, var);

    lv_anim_pause(animation);

    lv_test_wait(40);
    TEST_ASSERT_EQUAL(39, var);

    lv_anim_resume(animation);

    lv_test_wait(20);
    TEST_ASSERT_EQUAL(59, var);

    lv_test_wait(41);
    TEST_ASSERT_EQUAL(100, var);
}

void test_anim_pause_for(void)
{
    int32_t var;

    /*Start an animation*/
    lv_anim_t a;
    lv_anim_init(&a);
    lv_anim_set_var(&a, &var);
    lv_anim_set_values(&a, 0, 100);
    lv_anim_set_exec_cb(&a, exec_cb);
    lv_anim_set_duration(&a, 100);
    lv_anim_t * animation = lv_anim_start(&a);

    lv_anim_pause_for(animation, 20);
    lv_test_wait(40);

    TEST_ASSERT_EQUAL(19, var);

    lv_anim_pause_for(animation, 20);

    lv_test_wait(40);
    lv_test_wait(40);

    TEST_ASSERT_EQUAL(79, var);

    /*Delete the animation to avoid accessing it after return*/
    lv_anim_delete(&var, exec_cb);
}

void test_anim_pause_for_resume(void)
{
    int32_t var;

    /*Start an animation*/
    lv_anim_t a;
    lv_anim_init(&a);
    lv_anim_set_var(&a, &var);
    lv_anim_set_values(&a, 0, 100);
    lv_anim_set_exec_cb(&a, exec_cb);
    lv_anim_set_duration(&a, 100);
    lv_anim_t * animation = lv_anim_start(&a);

    lv_anim_pause_for(animation, 40);

    lv_test_wait(20);
    lv_anim_resume(animation);

    lv_test_wait(20);
    TEST_ASSERT_EQUAL(19, var);
}

static void event_cb(lv_event_t * e)
{
    lv_obj_t * obj = lv_event_get_target_obj(e);
    int * var = lv_event_get_user_data(e);
    lv_anim_delete(obj, NULL);
    *var += 1;
}

void test_scroll_anim_delete(void)
{
    int var = 0;
    lv_obj_t * obj = lv_obj_create(lv_screen_active());
    lv_obj_add_event_cb(obj, event_cb, LV_EVENT_SCROLL_END, &var);
    lv_obj_scroll_by(obj, 0, 100, LV_ANIM_ON);
    lv_test_wait(20);
    lv_obj_scroll_by(obj, 0, 100, LV_ANIM_ON);

    TEST_ASSERT_EQUAL(1, var);
}
void test_anim_start_cb_is_called(void)
{
    int32_t var;
    int start_cb_call_count = 0;
    lv_anim_t a;
    lv_anim_init(&a);
    lv_anim_set_var(&a, &var);
    lv_anim_set_user_data(&a, (void *)&start_cb_call_count);
    lv_anim_set_start_cb(&a, start_cb);
    lv_anim_set_values(&a, 0, 100);
    lv_anim_set_exec_cb(&a, exec_cb);
    lv_anim_set_duration(&a, 100);
    lv_anim_set_repeat_count(&a, 2);
    lv_anim_start(&a);
    lv_test_wait(50);
    TEST_ASSERT_EQUAL(1, start_cb_call_count);
    lv_test_wait(100);
    TEST_ASSERT_EQUAL(2, start_cb_call_count);
    lv_test_wait(50);
    /*Delete the animation to avoid accessing it after return*/
    lv_anim_delete(&var, exec_cb);
}

void test_anim_vsync_mode(void)
{
    lv_anim_enable_vsync_mode(true);

    /* anim timer should be NULL when vsync mode is enabled */
    TEST_ASSERT_NULL(lv_anim_get_timer());

    int32_t var;

    /*Start an animation*/
    lv_anim_t a;
    lv_anim_init(&a);
    lv_anim_set_var(&a, &var);
    lv_anim_set_values(&a, 0, 1000);
    lv_anim_set_exec_cb(&a, exec_cb);
    lv_anim_set_duration(&a, 1000);
    lv_anim_start(&a);

    /*Use vsync events to notify anim updates*/
    lv_tick_inc(10);
    lv_display_send_vsync_event(lv_display_get_default(), NULL);
    TEST_ASSERT_EQUAL(9, var);

    lv_tick_inc(10);
    lv_display_send_vsync_event(lv_display_get_default(), NULL);
    TEST_ASSERT_EQUAL(19, var);

    lv_anim_enable_vsync_mode(false);
    TEST_ASSERT_NOT_NULL(lv_anim_get_timer());

    /* Should not update the animation with vsync events when vsync mode is disabled */
    lv_tick_inc(20);
    lv_display_send_vsync_event(lv_display_get_default(), NULL);
    TEST_ASSERT_EQUAL(19, var);

    /* Test normal timer mode */
    lv_test_wait(20);
    TEST_ASSERT_EQUAL(59, var);

    lv_anim_delete(&var, exec_cb);
}

static void start_cb_delete_self(lv_anim_t * anim)
{
    (*(int *)lv_anim_get_user_data(anim))++;
    lv_anim_delete(anim->var, NULL);
}

void test_anim_delete_in_start_cb(void)
{
    int32_t var = -1;
    int start_cb_call_count = 0;

    lv_anim_t a;
    lv_anim_init(&a);
    lv_anim_set_var(&a, &var);
    lv_anim_set_user_data(&a, &start_cb_call_count);
    lv_anim_set_start_cb(&a, start_cb_delete_self);
    lv_anim_set_values(&a, 0, 100);
    lv_anim_set_exec_cb(&a, exec_cb);
    lv_anim_set_duration(&a, 100);
    lv_anim_set_delay(&a, 20);
    lv_anim_set_early_apply(&a, false);
    lv_anim_start(&a);

    lv_test_wait(50);

    TEST_ASSERT_EQUAL(1, start_cb_call_count);
    TEST_ASSERT_EQUAL(-1, var);
    TEST_ASSERT_EQUAL(0, lv_anim_count_running());
}

#endif
