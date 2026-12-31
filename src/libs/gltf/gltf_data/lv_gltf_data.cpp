/**
 * @file lv_gltf_data.c
 *
 */

/*********************
 *      INCLUDES
 *********************/

#include "lv_gltf_data_internal.hpp"

#if LV_USE_GLTF

#include <fastgltf/tools.hpp>

/*********************
 *      DEFINES
 *********************/

#define LV_GLTF_ANIMATION_RESET_TIME 50

/**********************
 *      TYPEDEFS
 **********************/

/**********************
 *  STATIC PROTOTYPES
 **********************/

static void update_animation_cb(lv_timer_t * timer);

/**********************
 *  STATIC VARIABLES
 **********************/

/**********************
 *      MACROS
 **********************/

/**********************
 *   GLOBAL FUNCTIONS
 **********************/

lv_gltf_model_t * lv_gltf_data_load_from_file(const char * file_path, lv_gltf_model_loader_t * loader)
{
    LV_CHECK_ARG(file_path != NULL, return NULL);
    return lv_gltf_data_load_internal(file_path, 0, loader);
}


lv_gltf_model_t * lv_gltf_data_load_from_bytes(const uint8_t * data, size_t data_size, lv_gltf_model_loader_t * loader)
{
    LV_CHECK_ARG(data != NULL, return NULL);
    LV_CHECK_ARG(data_size > 0, return NULL);
    return lv_gltf_data_load_internal(data, data_size, loader);
}

void lv_gltf_model_delete(lv_gltf_model_t * model)
{
    if(!model) {
        return;
    }

    /* Each call drops one entry, and with it one viewer from the array being walked */
    while(!lv_array_is_empty(&model->viewers)) {
        lv_gltf_detach_model(*(lv_obj_t **)lv_array_at(&model->viewers, 0), model);
    }

    lv_timer_delete(model->animation_update_timer);
    model->animation_update_timer = NULL;

    lv_gltf_data_delete_textures(model);

    /* The material textures belong to the loader. Delete them only if the loader belongs to the model */
    lv_gltf_model_loader_delete(model->owned_loader);

    for(auto & mesh : model->meshes) {
        for(auto & primitive : mesh.primitives) {
            GL_CALL(glDeleteVertexArrays(1, &primitive.vertexArray));
            const GLuint buffers[2] = { primitive.vertexBuffer, primitive.indexBuffer };
            GL_CALL(glDeleteBuffers(2, buffers));
        }
    }

    uint32_t node_count = lv_array_size(&model->nodes);
    for(uint32_t i = 0; i < node_count; ++i) {
        lv_gltf_model_node_t * node  = (lv_gltf_model_node_t *) lv_array_at(&model->nodes, i);
        lv_gltf_model_node_deinit(node);
    }
    lv_array_deinit(&model->viewers);
    lv_array_deinit(&model->nodes);

    /* Explicitly call destructors for C++ objects initialized with placement new */
    model->ibm_by_skin_then_node.~IbmBySkinThenNodeMap();
    model->textures.~vector();
    model->meshes.~vector();
    model->node_by_light_index.~vector();
    model->local_mesh_to_center_points_by_primitive.~map();
    model->skin_tex.~vector();
    model->validated_skins.~vector();
    model->blended_nodes_by_material_index.~map();
    model->opaque_nodes_by_material_index.~map();
    model->transforms.~map();
    model->channel_set_cache.~map();
    model->asset.~Asset();

    lv_free(model);
}

size_t lv_gltf_model_get_image_count(const lv_gltf_model_t * model)
{
    LV_CHECK_ARG(model != NULL, return 0);
    return model->asset.images.size();
}

size_t lv_gltf_model_get_texture_count(const lv_gltf_model_t * model)
{
    LV_CHECK_ARG(model != NULL, return 0);
    return model->asset.textures.size();
}

size_t lv_gltf_model_get_material_count(const lv_gltf_model_t * model)
{
    LV_CHECK_ARG(model != NULL, return 0);
    return model->asset.materials.size();
}

size_t lv_gltf_model_get_camera_count(const lv_gltf_model_t * model)
{
    LV_CHECK_ARG(model != NULL, return 0);
    return model->asset.cameras.size();
}

size_t lv_gltf_model_get_node_count(const lv_gltf_model_t * model)
{
    LV_CHECK_ARG(model != NULL, return 0);
    return model->asset.nodes.size();
}

size_t lv_gltf_model_get_mesh_count(const lv_gltf_model_t * model)
{
    LV_CHECK_ARG(model != NULL, return 0);
    return model->asset.meshes.size();
}

size_t lv_gltf_model_get_scene_count(const lv_gltf_model_t * model)
{
    LV_CHECK_ARG(model != NULL, return 0);
    return model->asset.scenes.size();
}

size_t lv_gltf_model_get_animation_count(const lv_gltf_model_t * model)
{
    LV_CHECK_ARG(model != NULL, return 0);
    return model->asset.animations.size();
}

lv_result_t lv_gltf_model_play_animation(lv_gltf_model_t * model, size_t index)
{
    LV_CHECK_ARG(model != NULL, return LV_RESULT_INVALID);
    LV_CHECK_ARG(index < model->asset.animations.size(), return LV_RESULT_INVALID);

    if(lv_timer_get_paused(model->animation_update_timer)) {
        model->last_tick = lv_tick_get();
        lv_timer_resume(model->animation_update_timer);
    }

    model->current_animation_max_time = lv_gltf_data_get_animation_total_time(model, index);
    model->current_animation = index;
    model->is_animation_enabled = true;
    return LV_RESULT_OK;
}

void lv_gltf_model_pause_animation(lv_gltf_model_t * model)
{
    LV_CHECK_ARG(model != NULL, return);
    model->is_animation_enabled = false;
    lv_timer_pause(model->animation_update_timer);
}

bool lv_gltf_model_is_animation_paused(lv_gltf_model_t * model)
{
    LV_CHECK_ARG(model != NULL, return false);
    return !model->is_animation_enabled;
}

size_t lv_gltf_model_get_animation(lv_gltf_model_t * model)
{
    LV_CHECK_ARG(model != NULL, return 0);
    return model->current_animation;
}


void lv_gltf_model_set_animation_speed(lv_gltf_model_t * model, uint32_t value)
{
    LV_CHECK_ARG(model != NULL, return);
    if(model->animation_speed_ratio == value) {
        return;
    }
    model->animation_speed_ratio = value;
    lv_gltf_model_invalidate(model);
}

uint32_t lv_gltf_model_get_animation_speed(const lv_gltf_model_t * model)
{
    LV_CHECK_ARG(model != NULL,  return 0);
    return model->animation_speed_ratio;
}

/* Private API */

lv_gltf_model_t * lv_gltf_data_create_internal(const char * gltf_path,
                                               fastgltf::Asset && asset)
{
    LV_ASSERT(gltf_path != NULL);
    lv_gltf_model_t * data = (lv_gltf_model_t *)lv_zalloc(sizeof(*data));
    LV_ASSERT_MALLOC(data);
    new(data) lv_gltf_model_t;
    new(&data->asset) fastgltf::Asset(std::move(asset));
    data->filename = gltf_path;
    data->owned_loader = NULL;
    data->last_anim_num = -5;
    data->current_animation_max_time = 0;
    data->local_timestamp = 0.0f;

    data->animation_speed_ratio = LV_GLTF_ANIM_SPEED_NORMAL;
    data->animation_update_timer = lv_timer_create(update_animation_cb, LV_DEF_REFR_PERIOD, data);
    lv_timer_pause(data->animation_update_timer);
    LV_ASSERT_NULL(data->animation_update_timer);

    new(&data->transforms) NodeTransformMap();
    new(&data->opaque_nodes_by_material_index) MaterialIndexMap();
    new(&data->blended_nodes_by_material_index) MaterialIndexMap();
    new(&data->validated_skins) LongVector();
    new(&data->skin_tex) IntVector();
    new(&data->local_mesh_to_center_points_by_primitive)
    NodePrimCenterMap();
    new(&data->node_by_light_index) NodeVector();
    new(&data->meshes) std::vector<lv_gltf_mesh_data_t>();
    new(&data->textures) std::vector<GLuint>();
    new(&data->ibm_by_skin_then_node) std::map<int32_t, std::map<fastgltf::Node *, fastgltf::math::fmat4x4>>;

    lv_array_init(&data->viewers, 1, sizeof(lv_gltf_t *));
    return data;
}

lv_result_t lv_gltf_model_add_viewer(lv_gltf_model_t * model, lv_obj_t * viewer)
{
    LV_ASSERT_NULL(model);
    LV_ASSERT_NULL(viewer);
    return lv_array_push_back(&model->viewers, &viewer);
}

void lv_gltf_model_remove_viewer(lv_gltf_model_t * model, lv_obj_t * target_viewer)
{
    LV_ASSERT_NULL(model);
    LV_ASSERT_NULL(target_viewer);
    const uint32_t viewer_count = lv_array_size(&model->viewers);
    for(uint32_t i = 0; i < viewer_count; ++i) {
        lv_obj_t * viewer = *(lv_obj_t **)lv_array_at(&model->viewers, i);
        if(viewer == target_viewer) {
            lv_array_remove_unordered(&model->viewers, i);
            return;
        }
    }
}

void lv_gltf_model_invalidate(lv_gltf_model_t * model)
{
    LV_ASSERT_NULL(model);
    const uint32_t viewer_count = lv_array_size(&model->viewers);
    for(uint32_t i = 0; i < viewer_count; ++i) {
        lv_obj_t * viewer = *(lv_obj_t **)lv_array_at(&model->viewers, i);
        lv_obj_invalidate(viewer);
    }
}

fastgltf::Asset * lv_gltf_data_get_asset(lv_gltf_model_t * data)
{
    LV_ASSERT_NULL(data);
    return &data->asset;
}

GLuint lv_gltf_data_get_texture(lv_gltf_model_t * data, size_t index)
{
    LV_ASSERT_NULL(data);
    LV_ASSERT(index < data->textures.size());
    return data->textures[index];
}

const char * lv_gltf_get_filename(const lv_gltf_model_t * data)
{
    LV_ASSERT_NULL(data);
    return data->filename;
}

double lv_gltf_data_get_radius(const lv_gltf_model_t * data)
{
    LV_ASSERT_NULL(data);
    return data->bound_radius;
}

fastgltf::math::fvec3 lv_gltf_data_get_center(const lv_gltf_model_t * data)
{
    LV_ASSERT_NULL(data);
    return data->vertex_cen;
}
fastgltf::math::fvec3 lv_gltf_data_get_bounds_min(const lv_gltf_model_t * data)
{
    LV_ASSERT_NULL(data);
    return data->vertex_min;
}
fastgltf::math::fvec3 lv_gltf_data_get_bounds_max(const lv_gltf_model_t * data)
{
    LV_ASSERT_NULL(data);
    return data->vertex_max;
}


void lv_gltf_model_set_animation_time(lv_gltf_model_t * model, uint32_t millis)
{
    LV_CHECK_ARG(model != NULL, return);
    if(millis > model->current_animation_max_time) {
        millis = model->current_animation_max_time;
    }
    model->local_timestamp = millis;
    lv_gltf_model_invalidate(model);
}

void lv_gltf_model_set_animation_ratio(lv_gltf_model_t * model, float ratio)
{
    LV_CHECK_ARG(model != NULL, return);
    if(ratio < 0.0f) {
        ratio = 0.0f;
    }
    else if(ratio > 1.0f) {
        ratio = 1.0f;
    }
    lv_gltf_model_set_animation_time(model, (uint32_t)(model->current_animation_max_time * ratio));
}

/**********************
 *   STATIC FUNCTIONS
 **********************/

static void update_animation_cb(lv_timer_t * timer)
{
    LV_ASSERT(timer != NULL);
    lv_gltf_model_t * model = (lv_gltf_model_t *)lv_timer_get_user_data(timer);
    LV_ASSERT(model != NULL);

    const uint32_t current_tick = lv_tick_get();
    const uint32_t delta = lv_tick_diff(current_tick, model->last_tick);

    model->last_tick = current_tick;

    uint64_t next_timestamp = model->local_timestamp + ((delta * model->animation_speed_ratio) / 1000);
    if(next_timestamp >= model->current_animation_max_time) {
        next_timestamp = LV_GLTF_ANIMATION_RESET_TIME;
    }
    lv_gltf_model_set_animation_time(model, (uint32_t)next_timestamp);
}


#endif /*LV_USE_GLTF*/
