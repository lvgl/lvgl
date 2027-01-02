/**
 * @file lv_anim_mesh.c
 *
 */

/*********************
 *      INCLUDES
 *********************/

#include "../lvgl_public.h"

#if LV_USE_DRAW_SW_MESH

#include <math.h>

/*********************
 *      DEFINES
 *********************/

#define HALF_DEG_TO_RAD 0.008726646259971648f

/**********************
 *  STATIC PROTOTYPES
 **********************/

static bool finite_vec(const lv_mesh_vec3_t * v);
static bool valid_rotation(const lv_mesh_quat_t * q);
static bool normalize(lv_mesh_quat_t * q);
static bool weights_valid(const lv_mesh_weights_t * weights, uint32_t count, uint16_t bone_count);
static bool has_storage(const lv_anim_mesh_t * mesh);
static lv_mesh_vec3_t transform_point(const lv_mesh_transform_t * m, const lv_mesh_vec3_t * p);
static void compose(lv_mesh_transform_t * child, const lv_mesh_transform_t * parent);
static bool build_bone(const lv_mesh_bone_t * bone, const lv_mesh_pose_t * pose, lv_mesh_transform_t * transforms,
                       uint16_t index);
static uint32_t find_frame(const lv_anim_mesh_t * mesh, uint32_t time);
static lv_value_precise_t ease(lv_anim_mesh_curve_t curve, lv_value_precise_t t);
static lv_mesh_vec3_t mix_vec(const lv_mesh_vec3_t * a, const lv_mesh_vec3_t * b, lv_value_precise_t t);
static bool mix_pose(const lv_mesh_pose_t * a, const lv_mesh_pose_t * b, lv_value_precise_t t, lv_mesh_pose_t * pose);
static int32_t mesh_path(const lv_anim_t * a);
static void mesh_exec(void * var, int32_t time);

/**********************
 *   GLOBAL FUNCTIONS
 **********************/

void lv_mesh_pose_init(lv_mesh_pose_t * pose)
{
    LV_CHECK_ARG(pose != NULL, return);
    lv_memzero(pose, sizeof(*pose));
    pose->rotation.w = 1.0f;
    pose->scale.x = 1.0f;
    pose->scale.y = 1.0f;
    pose->scale.z = 1.0f;
}

lv_result_t lv_mesh_pose_set_rotation(lv_mesh_pose_t * pose, const lv_mesh_vec3_t * axis, lv_value_precise_t angle)
{
    LV_CHECK_ARG(pose != NULL, return LV_RESULT_INVALID);
    LV_CHECK_ARG(axis != NULL, return LV_RESULT_INVALID);
    lv_value_precise_t squared = axis->x * axis->x + axis->y * axis->y + axis->z * axis->z;
    if(!(squared > 0.0f) || !isfinite(squared) || !isfinite(angle)) return LV_RESULT_INVALID;

    lv_value_precise_t half_angle = angle * HALF_DEG_TO_RAD;
    lv_value_precise_t factor = sinf(half_angle) / sqrtf(squared);
    pose->rotation.x = axis->x * factor;
    pose->rotation.y = axis->y * factor;
    pose->rotation.z = axis->z * factor;
    pose->rotation.w = cosf(half_angle);
    return LV_RESULT_OK;
}

lv_result_t lv_mesh_build_transforms(const lv_mesh_bone_t * bones, const lv_mesh_pose_t * poses,
                                     lv_mesh_transform_t * transforms, uint16_t count)
{
    LV_CHECK_ARG(bones != NULL, return LV_RESULT_INVALID);
    LV_CHECK_ARG(poses != NULL, return LV_RESULT_INVALID);
    LV_CHECK_ARG(transforms != NULL, return LV_RESULT_INVALID);
    LV_CHECK_ARG(count > 0, return LV_RESULT_INVALID);
    for(uint16_t i = 0; i < count; i++) {
        if(!build_bone(&bones[i], &poses[i], transforms, i)) return LV_RESULT_INVALID;
    }
    return LV_RESULT_OK;
}

lv_result_t lv_mesh_skin(const lv_mesh_vertex_t * src, lv_mesh_vertex_t * dst, const lv_mesh_weights_t * weights,
                         uint32_t count, const lv_mesh_transform_t * transforms, uint16_t bone_count)
{
    LV_CHECK_ARG(src != NULL, return LV_RESULT_INVALID);
    LV_CHECK_ARG(dst != NULL, return LV_RESULT_INVALID);
    LV_CHECK_ARG(weights != NULL, return LV_RESULT_INVALID);
    LV_CHECK_ARG(transforms != NULL, return LV_RESULT_INVALID);
    LV_CHECK_ARG(count > 0 && bone_count > 0, return LV_RESULT_INVALID);
    if(!weights_valid(weights, count, bone_count)) return LV_RESULT_INVALID;

    for(uint32_t i = 0; i < count; i++) {
        lv_mesh_vec3_t p = {src[i].x, src[i].y, src[i].z};
        lv_mesh_vec3_t result = {0};
        uint32_t total = 0;
        for(uint32_t j = 0; j < LV_MESH_INFLUENCES; j++) {
            uint32_t w = weights[i].weight[j];
            if(w == 0) continue;
            const lv_mesh_transform_t * m = &transforms[weights[i].bone[j]];
            lv_mesh_vec3_t q = transform_point(m, &p);
            result.x += q.x * w;
            result.y += q.y * w;
            result.z += q.z * w;
            total += w;
        }

        /*UV, reciprocal weight and tint follow the original vertex. An
         *unweighted vertex stays pinned to its position in the bind pose. */
        dst[i] = src[i];
        if(total == 0) continue;
        lv_value_precise_t inv = 1.0f / total;
        dst[i].x = result.x * inv;
        dst[i].y = result.y * inv;
        dst[i].z = result.z * inv;
    }
    return LV_RESULT_OK;
}

lv_result_t lv_anim_mesh_validate(const lv_anim_mesh_t * mesh)
{
    LV_CHECK_ARG(mesh != NULL, return LV_RESULT_INVALID);
    if(!has_storage(mesh)) return LV_RESULT_INVALID;
    if(!weights_valid(mesh->weights, mesh->vertex_count, mesh->bone_count)) return LV_RESULT_INVALID;
    for(uint16_t j = 0; j < mesh->bone_count; j++) {
        uint16_t parent = mesh->bones[j].parent;
        if(parent != LV_MESH_BONE_NONE && parent >= j) return LV_RESULT_INVALID;
        if(!finite_vec(&mesh->bones[j].pivot)) return LV_RESULT_INVALID;
    }

    if(mesh->frames[0].time != 0) return LV_RESULT_INVALID;
    for(uint32_t i = 0; i < mesh->frame_count; i++) {
        const lv_anim_mesh_frame_t * frame = &mesh->frames[i];
        if(i && frame->time <= mesh->frames[i - 1].time) return LV_RESULT_INVALID;
        if(!frame->poses || frame->time > INT32_MAX) return LV_RESULT_INVALID;
        if((uint32_t)frame->curve > LV_ANIM_MESH_EASE_IN_OUT) return LV_RESULT_INVALID;
        for(uint16_t j = 0; j < mesh->bone_count; j++) {
            const lv_mesh_pose_t * p = &frame->poses[j];
            if(!finite_vec(&p->translation) || !finite_vec(&p->scale)) return LV_RESULT_INVALID;
            if(!valid_rotation(&p->rotation)) return LV_RESULT_INVALID;
        }
    }
    return LV_RESULT_OK;
}

lv_result_t lv_anim_mesh_set_time(const lv_anim_mesh_t * mesh, uint32_t time)
{
    LV_CHECK_ARG(mesh != NULL, return LV_RESULT_INVALID);
    if(!has_storage(mesh) || mesh->frames[0].time != 0) return LV_RESULT_INVALID;

    /*Only read the two surrounding poses. Seeking to the same time must
     *produce the same vertices regardless of previous frames or direction. */
    uint32_t start = find_frame(mesh, time);
    const lv_anim_mesh_frame_t * a = &mesh->frames[start];
    const lv_anim_mesh_frame_t * b = start + 1 < mesh->frame_count ? a + 1 : a;
    if(!a->poses || !b->poses) return LV_RESULT_INVALID;

    lv_value_precise_t t = 0.0f;
    if(a != b) {
        if(b->time <= a->time || time < a->time || time >= b->time) return LV_RESULT_INVALID;
        t = ease(a->curve, (lv_value_precise_t)(time - a->time) / (b->time - a->time));
    }
    for(uint16_t i = 0; i < mesh->bone_count; i++) {
        lv_mesh_pose_t pose;
        if(!mix_pose(&a->poses[i], &b->poses[i], t, &pose)) return LV_RESULT_INVALID;
        if(!build_bone(&mesh->bones[i], &pose, mesh->transforms, i)) return LV_RESULT_INVALID;
    }
    lv_result_t res = lv_mesh_skin(mesh->vertices, mesh->output, mesh->weights, mesh->vertex_count,
                                   mesh->transforms, mesh->bone_count);
    if(res != LV_RESULT_OK) return res;
    if(mesh->camera) {
        res = lv_mesh_project(mesh->camera, mesh->output, mesh->output, mesh->vertex_count);
        if(res != LV_RESULT_OK) return res;
    }
    if(mesh->obj) lv_obj_invalidate(mesh->obj);
    return LV_RESULT_OK;
}

lv_result_t lv_anim_mesh_init(lv_anim_t * a, lv_anim_mesh_t * mesh)
{
    LV_CHECK_ARG(a != NULL, return LV_RESULT_INVALID);
    LV_CHECK_ARG(mesh != NULL, return LV_RESULT_INVALID);
    if(lv_anim_mesh_validate(mesh) != LV_RESULT_OK) return LV_RESULT_INVALID;
    uint32_t duration = mesh->frames[mesh->frame_count - 1].time;
    if(duration == 0) return LV_RESULT_INVALID;
    lv_anim_init(a);
    lv_anim_set_var(a, mesh);
    lv_anim_set_values(a, 0, (int32_t)duration);
    lv_anim_set_duration(a, duration);
    lv_anim_set_path_cb(a, mesh_path);
    lv_anim_set_exec_cb(a, mesh_exec);
    return LV_RESULT_OK;
}

/**********************
 *   STATIC FUNCTIONS
 **********************/

static bool finite_vec(const lv_mesh_vec3_t * v)
{
    return isfinite(v->x) && isfinite(v->y) && isfinite(v->z);
}

static bool valid_rotation(const lv_mesh_quat_t * q)
{
    lv_value_precise_t sq = q->x * q->x + q->y * q->y + q->z * q->z + q->w * q->w;
    return sq > 0.0f && isfinite(sq);
}

static bool normalize(lv_mesh_quat_t * q)
{
    lv_value_precise_t sq = q->x * q->x + q->y * q->y + q->z * q->z + q->w * q->w;
    if(!(sq > 0.0f) || !isfinite(sq)) return false;
    lv_value_precise_t scale = 1.0f / sqrtf(sq);
    q->x *= scale;
    q->y *= scale;
    q->z *= scale;
    q->w *= scale;
    return true;
}

static bool weights_valid(const lv_mesh_weights_t * weights, uint32_t count, uint16_t bone_count)
{
    for(uint32_t i = 0; i < count; i++) {
        for(uint32_t j = 0; j < LV_MESH_INFLUENCES; j++) {
            if(weights[i].weight[j] && weights[i].bone[j] >= bone_count) return false;
        }
    }
    return true;
}

static bool has_storage(const lv_anim_mesh_t * mesh)
{
    return mesh->vertices && mesh->output && mesh->vertices != mesh->output && mesh->vertex_count &&
           mesh->weights && mesh->bones && mesh->bone_count && mesh->frames && mesh->frame_count &&
           mesh->transforms;
}

static lv_mesh_vec3_t transform_point(const lv_mesh_transform_t * m, const lv_mesh_vec3_t * p)
{
    lv_mesh_vec3_t res;
    res.x = m->m[0][0] * p->x + m->m[0][1] * p->y + m->m[0][2] * p->z + m->m[0][3];
    res.y = m->m[1][0] * p->x + m->m[1][1] * p->y + m->m[1][2] * p->z + m->m[1][3];
    res.z = m->m[2][0] * p->x + m->m[2][1] * p->y + m->m[2][2] * p->z + m->m[2][3];
    return res;
}

static void compose(lv_mesh_transform_t * child, const lv_mesh_transform_t * parent)
{
    lv_mesh_transform_t local = *child;
    for(uint32_t row = 0; row < 3; row++) {
        const lv_value_precise_t * p = parent->m[row];
        for(uint32_t col = 0; col < 4; col++) {
            child->m[row][col] = p[0] * local.m[0][col] + p[1] * local.m[1][col] + p[2] * local.m[2][col];
        }
        child->m[row][3] += p[3];
    }
}

static bool build_bone(const lv_mesh_bone_t * bone, const lv_mesh_pose_t * pose, lv_mesh_transform_t * transforms,
                       uint16_t index)
{
    if(bone->parent != LV_MESH_BONE_NONE && bone->parent >= index) return false;
    if(!finite_vec(&bone->pivot) || !finite_vec(&pose->scale) || !finite_vec(&pose->translation)) return false;
    lv_mesh_quat_t q = pose->rotation;
    if(!normalize(&q)) return false;
    lv_mesh_transform_t * tr = &transforms[index];
    const lv_mesh_vec3_t * s = &pose->scale;

    /*Rotate the three scaled basis vectors. The bind-space pivot must stay
     *fixed under rotation and scaling, before applying local translation. */
    tr->m[0][0] = s->x * (1.0f - 2.0f * (q.y * q.y + q.z * q.z));
    tr->m[1][0] = s->x * 2.0f * (q.x * q.y + q.w * q.z);
    tr->m[2][0] = s->x * 2.0f * (q.x * q.z - q.w * q.y);
    tr->m[0][1] = s->y * 2.0f * (q.x * q.y - q.w * q.z);
    tr->m[1][1] = s->y * (1.0f - 2.0f * (q.x * q.x + q.z * q.z));
    tr->m[2][1] = s->y * 2.0f * (q.y * q.z + q.w * q.x);
    tr->m[0][2] = s->z * 2.0f * (q.x * q.z + q.w * q.y);
    tr->m[1][2] = s->z * 2.0f * (q.y * q.z - q.w * q.x);
    tr->m[2][2] = s->z * (1.0f - 2.0f * (q.x * q.x + q.y * q.y));
    tr->m[0][3] = 0;
    tr->m[1][3] = 0;
    tr->m[2][3] = 0;
    lv_mesh_vec3_t offset = transform_point(tr, &bone->pivot);
    tr->m[0][3] = bone->pivot.x + pose->translation.x - offset.x;
    tr->m[1][3] = bone->pivot.y + pose->translation.y - offset.y;
    tr->m[2][3] = bone->pivot.z + pose->translation.z - offset.z;
    if(bone->parent != LV_MESH_BONE_NONE) compose(tr, &transforms[bone->parent]);
    return true;
}

static uint32_t find_frame(const lv_anim_mesh_t * mesh, uint32_t time)
{
    uint32_t lo = 0;
    uint32_t hi = mesh->frame_count;
    while(hi - lo > 1) {
        uint32_t mid = lo + (hi - lo) / 2;
        if(mesh->frames[mid].time <= time) lo = mid;
        else hi = mid;
    }
    return lo;
}

static lv_value_precise_t ease(lv_anim_mesh_curve_t curve, lv_value_precise_t t)
{
    switch(curve) {
        case LV_ANIM_MESH_HOLD:
            return 0.0f;
        case LV_ANIM_MESH_EASE_IN:
            return t * t;
        case LV_ANIM_MESH_EASE_OUT:
            return t * (2.0f - t);
        case LV_ANIM_MESH_EASE_IN_OUT:
            return t * t * (3.0f - 2.0f * t);
        case LV_ANIM_MESH_LINEAR:
        default:
            return t;
    }
}

static lv_mesh_vec3_t mix_vec(const lv_mesh_vec3_t * a, const lv_mesh_vec3_t * b, lv_value_precise_t t)
{
    lv_mesh_vec3_t result;
    result.x = a->x + (b->x - a->x) * t;
    result.y = a->y + (b->y - a->y) * t;
    result.z = a->z + (b->z - a->z) * t;
    return result;
}

static bool mix_pose(const lv_mesh_pose_t * a, const lv_mesh_pose_t * b, lv_value_precise_t t, lv_mesh_pose_t * pose)
{
    if(t == 0.0f) {
        *pose = *a;
        return true;
    }
    pose->translation = mix_vec(&a->translation, &b->translation, t);
    pose->scale = mix_vec(&a->scale, &b->scale, t);

    /*q and -q represent the same orientation. Interpolate on the shorter
     *arc so antipodal encodings cannot cancel at the midpoint. The bone
     *matrix builder normalizes the interpolated rotation. */
    lv_mesh_quat_t p = a->rotation;
    lv_mesh_quat_t q = b->rotation;
    if(!normalize(&p) || !normalize(&q)) return false;
    lv_value_precise_t dot = p.x * q.x + p.y * q.y + p.z * q.z + p.w * q.w;
    lv_value_precise_t w = dot < 0.0f ? -t : t;
    pose->rotation.x = p.x * (1.0f - t) + q.x * w;
    pose->rotation.y = p.y * (1.0f - t) + q.y * w;
    pose->rotation.z = p.z * (1.0f - t) + q.z * w;
    pose->rotation.w = p.w * (1.0f - t) + q.w * w;
    return true;
}

static int32_t mesh_path(const lv_anim_t * a)
{
    /*Preserve millisecond precision for long clips and reverse playback. */
    if(a->act_time <= 0) return a->start_value;
    if(a->act_time >= a->duration) return a->end_value;
    int64_t delta = (int64_t)a->end_value - a->start_value;
    return (int32_t)(a->start_value + delta * a->act_time / a->duration);
}

static void mesh_exec(void * var, int32_t time)
{
    lv_anim_mesh_set_time(var, (uint32_t)LV_MAX(0, time));
}

#endif /*LV_USE_DRAW_SW_MESH*/
