#if LV_BUILD_TEST
#include "../lvgl.h"
#include "unity/unity.h"

#if LV_USE_DRAW_SW_MESH
    static lv_mesh_vertex_t rest[4];
    static lv_mesh_vertex_t output[4];
    static uint16_t indices[6];
    static lv_draw_mesh_dsc_t dsc;
    static lv_mesh_pose_t poses[2];
    static lv_anim_mesh_frame_t frames[2];
    static lv_mesh_bone_t root;
    static lv_mesh_weights_t weights[4];
    static lv_mesh_transform_t transform;
    static lv_anim_mesh_t clip;
#endif

void setUp(void)
{
#if LV_USE_DRAW_SW_MESH
    lv_area_t area = {0, 0, 9, 9};
    lv_draw_mesh_dsc_init(&dsc);
    TEST_ASSERT_EQUAL(LV_RESULT_OK, lv_mesh_init_grid(&dsc, rest, 4, indices, 6, 1, 1, &area));
    root.parent = LV_MESH_BONE_NONE;
    lv_memzero(weights, sizeof(weights));
    for(uint32_t i = 0; i < 4; i++) weights[i].weight[0] = 255;
    for(uint32_t i = 0; i < 2; i++) {
        lv_mesh_pose_init(&poses[i]);
        frames[i].poses = &poses[i];
        frames[i].time = i * 1000;
        frames[i].curve = LV_ANIM_MESH_LINEAR;
    }
    poses[1].translation.x = 20;
    lv_memzero(&clip, sizeof(clip));
    clip.bones = &root;
    clip.bone_count = 1;
    clip.frames = frames;
    clip.frame_count = 2;
    clip.vertices = rest;
    clip.weights = weights;
    clip.vertex_count = 4;
    clip.output = output;
    clip.transforms = &transform;
#endif
}

void tearDown(void)
{
    lv_obj_clean(lv_screen_active());
}

void test_anim_mesh_seeks_from_bind_pose_and_holds_keys(void)
{
#if LV_USE_DRAW_SW_MESH
    weights[0].weight[0] = 0;
    poses[1].rotation.w = -1;
    TEST_ASSERT_EQUAL(LV_RESULT_OK, lv_anim_mesh_validate(&clip));
    TEST_ASSERT_EQUAL(LV_RESULT_OK, lv_anim_mesh_set_time(&clip, 1500));
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 30, output[1].x);
    TEST_ASSERT_EQUAL(LV_RESULT_OK, lv_anim_mesh_set_time(&clip, 500));
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 20, output[1].x);
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 0, output[0].x);
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 10, rest[1].x);
    frames[0].curve = LV_ANIM_MESH_EASE_IN;
    TEST_ASSERT_EQUAL(LV_RESULT_OK, lv_anim_mesh_set_time(&clip, 500));
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 15, output[1].x);
    frames[0].curve = LV_ANIM_MESH_HOLD;
    TEST_ASSERT_EQUAL(LV_RESULT_OK, lv_anim_mesh_set_time(&clip, 999));
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 10, output[1].x);
    TEST_ASSERT_EQUAL(LV_RESULT_OK, lv_anim_mesh_set_time(&clip, 1000));
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 30, output[1].x);
#endif
}

void test_anim_mesh_parent_pivot_and_weight_normalization(void)
{
#if LV_USE_DRAW_SW_MESH
    lv_mesh_bone_t bones[] = {{{0, 0, 0}, LV_MESH_BONE_NONE}, {{5, 0, 0}, 0}};
    lv_mesh_transform_t transforms[2];
    lv_mesh_vec3_t axis = {0, 0, 2};
    poses[0].translation.x = 2;
    poses[1].translation.x = 0;
    TEST_ASSERT_EQUAL(LV_RESULT_OK, lv_mesh_pose_set_rotation(&poses[1], &axis, 90));
    TEST_ASSERT_EQUAL(LV_RESULT_OK, lv_mesh_build_transforms(bones, poses, transforms, 2));
    weights[1].weight[0] = 1;
    weights[1].bone[1] = 1;
    weights[1].weight[1] = 3;
    TEST_ASSERT_EQUAL(LV_RESULT_OK, lv_mesh_skin(rest, rest, weights, 4, transforms, 2));
    /*The parent moves (10,0) to (12,0), and the child moves it to (7,5).*/
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 8.25f, rest[1].x);
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 3.75f, rest[1].y);
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 1, rest[1].u);
#endif
}

void test_anim_mesh_depth_map_and_projection(void)
{
#if LV_USE_DRAW_SW_MESH
    uint8_t data[] = {0, 255, 99, 99, 255, 0, 99, 99};
    lv_draw_buf_t map;
    TEST_ASSERT_EQUAL(LV_RESULT_OK, lv_draw_buf_init(&map, 2, 2, LV_COLOR_FORMAT_L8, 4, data, sizeof(data)));
    rest[2].u = rest[2].v = 0.5f;
    TEST_ASSERT_EQUAL(LV_RESULT_OK, lv_mesh_apply_depth_map(rest, 4, &map, 100, 0));
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 100, rest[0].z);
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 0, rest[1].z);
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 50, rest[2].z);
    lv_mesh_camera_t camera = {0, 0, 100, 50, 200};
    clip.camera = &camera;
    TEST_ASSERT_EQUAL(LV_RESULT_OK, lv_anim_mesh_set_time(&clip, 0));
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 5, output[3].x);
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 1, output[3].z);
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 0.5f, output[3].inv_w);
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 10, output[1].x);
#endif
}

void test_anim_mesh_timeline_plays_in_both_directions(void)
{
#if LV_USE_DRAW_SW_MESH
    lv_anim_t a;
    TEST_ASSERT_EQUAL(LV_RESULT_OK, lv_anim_mesh_init(&a, &clip));
    lv_anim_timeline_t * timeline = lv_anim_timeline_create();
    TEST_ASSERT_NOT_NULL(timeline);
    lv_anim_timeline_add(timeline, 0, &a);
    lv_anim_timeline_set_progress(timeline, LV_ANIM_TIMELINE_PROGRESS_MAX);
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 30, output[1].x);
    lv_anim_timeline_set_progress(timeline, LV_ANIM_TIMELINE_PROGRESS_MAX / 2);
    TEST_ASSERT_FLOAT_WITHIN(0.04f, 20, output[1].x);
    lv_anim_timeline_set_progress(timeline, 0);
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 10, output[1].x);
    lv_anim_timeline_delete(timeline);
#endif
}

#if LV_USE_DRAW_SW_MESH
static void count_mesh_cb(lv_event_t * e)
{
    lv_draw_dsc_t * base = lv_event_get_draw_dsc(e);
    if(lv_draw_dsc_get_type(base) != LV_DRAW_DSC_TYPE_MESH) return;
    lv_draw_mesh_dsc_t * mesh = lv_draw_dsc_get_mesh_dsc(base);
    TEST_ASSERT_EQUAL_PTR(output, mesh->vertices);
    TEST_ASSERT_EQUAL_UINT8(128, mesh->opa);
    TEST_ASSERT_EQUAL_UINT8(255, mesh->recolor_opa);
    uint32_t * calls = lv_event_get_user_data(e);
    (*calls)++;
}
#endif

void test_anim_mesh_attached_surface_follows_widget_and_stops_on_delete(void)
{
#if LV_USE_DRAW_SW_MESH
    lv_obj_t * obj = lv_obj_create(lv_screen_active());
    lv_obj_remove_style_all(obj);
    lv_obj_set_pos(obj, 30, 40);
    lv_obj_set_size(obj, 30, 20);
    lv_obj_set_style_pad_all(obj, 2, 0);
    lv_obj_set_style_image_opa(obj, 128, 0);
    lv_obj_set_style_image_recolor_opa(obj, 255, 0);
    lv_obj_set_send_draw_dsc_events(obj, true);
    uint32_t calls = 0;
    lv_obj_add_event_cb(obj, count_mesh_cb, LV_EVENT_DRAW_DSC_BEGIN, &calls);
    TEST_ASSERT_EQUAL(LV_RESULT_OK, lv_obj_set_mesh(obj, &dsc, &clip));
    lv_refr_now(NULL);
    TEST_ASSERT_GREATER_THAN_UINT32(0, calls);
    TEST_ASSERT_EQUAL(LV_RESULT_OK, lv_obj_set_mesh_time(obj, 1500));
    TEST_ASSERT_EQUAL_UINT32(1000, lv_obj_get_mesh_time(obj));
    lv_area_t bounds;
    TEST_ASSERT_TRUE(lv_obj_get_mesh_bounds(obj, &bounds));
    TEST_ASSERT_EQUAL(52, bounds.x1);
    TEST_ASSERT_EQUAL(57, bounds.x2);
    lv_point_t point = {57, 43};
    lv_mesh_hit_t hit;
    TEST_ASSERT_TRUE(lv_obj_mesh_hit_test(obj, &point, &hit));
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 0.55f, hit.u);
    point.x++;
    TEST_ASSERT_FALSE(lv_obj_mesh_hit_test(obj, &point, &hit));

    lv_anim_t a;
    TEST_ASSERT_EQUAL(LV_RESULT_OK, lv_obj_init_mesh_anim(obj, &a));
    uint32_t running = lv_anim_count_running();
    TEST_ASSERT_NOT_NULL(lv_anim_start(&a));
    TEST_ASSERT_EQUAL_UINT32(running + 1, lv_anim_count_running());
    TEST_ASSERT_EQUAL(LV_RESULT_OK, lv_obj_set_mesh(obj, NULL, NULL));
    TEST_ASSERT_EQUAL_UINT32(running, lv_anim_count_running());
    TEST_ASSERT_FALSE(lv_obj_get_mesh_bounds(obj, &bounds));

    TEST_ASSERT_EQUAL(LV_RESULT_OK, lv_obj_set_mesh(obj, &dsc, &clip));
    TEST_ASSERT_EQUAL(LV_RESULT_OK, lv_obj_init_mesh_anim(obj, &a));
    TEST_ASSERT_NOT_NULL(lv_anim_start(&a));
    lv_obj_delete(obj);
    TEST_ASSERT_EQUAL_UINT32(running, lv_anim_count_running());
#endif
}

#endif
