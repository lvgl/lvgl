/**
 * @file lv_anim_mesh.h
 *
 */

#ifndef LV_ANIM_MESH_H
#define LV_ANIM_MESH_H

#ifdef __cplusplus
extern "C" {
#endif

/*********************
 *      INCLUDES
 *********************/

#include "lv_anim.h"
#include "../draw/lv_draw_mesh.h"

#if LV_USE_DRAW_SW_MESH

/*********************
 *      DEFINES
 *********************/

#define LV_MESH_BONE_NONE 65535U
#define LV_MESH_INFLUENCES 4

/**********************
 *      TYPEDEFS
 **********************/

typedef struct {
    lv_value_precise_t x;
    lv_value_precise_t y;
    lv_value_precise_t z;
} lv_mesh_vec3_t;

/** A rotation about a unit axis, stored as (axis * sin(angle / 2), cos(angle / 2)). */
typedef struct {
    lv_value_precise_t x;
    lv_value_precise_t y;
    lv_value_precise_t z;
    lv_value_precise_t w;
} lv_mesh_quat_t;

/** Local pose relative to the bind pose. The rotation and scale act about the bone's pivot. */
typedef struct {
    lv_mesh_vec3_t translation;
    lv_mesh_quat_t rotation;
    lv_mesh_vec3_t scale;
} lv_mesh_pose_t;

/** Parent bones must appear before their children. Several roots are allowed. */
typedef struct {
    lv_mesh_vec3_t pivot;       /**< Pivot in undeformed model coordinates */
    uint16_t parent;            /**< Index of the parent, or LV_MESH_BONE_NONE */
} lv_mesh_bone_t;

/** Nonzero weights are normalized by their sum. Zero total weight pins a vertex
 * in the bind pose and needs no bone index. */
typedef struct {
    uint16_t bone[LV_MESH_INFLUENCES];
    uint8_t weight[LV_MESH_INFLUENCES];
} lv_mesh_weights_t;

/** Row-major affine transform, including a translation column. */
typedef struct {
    lv_value_precise_t m[3][4];
} lv_mesh_transform_t;

/** Curve for the interval that starts at a keyframe. */
typedef enum {
    LV_ANIM_MESH_LINEAR,
    LV_ANIM_MESH_HOLD,
    LV_ANIM_MESH_EASE_IN,
    LV_ANIM_MESH_EASE_OUT,
    LV_ANIM_MESH_EASE_IN_OUT,
} lv_anim_mesh_curve_t;

/** All poses at one time. Times are strictly increasing and start at zero. */
typedef struct {
    uint32_t time;                 /**< Milliseconds */
    const lv_mesh_pose_t * poses;  /**< One local pose per bone */
    lv_anim_mesh_curve_t curve;
} lv_anim_mesh_frame_t;

/** Pinhole projection. The camera looks along positive Z. Model coordinates
 * are pixels on the plane Z = 0. Distances are measured from the camera. */
typedef struct {
    lv_value_precise_t center_x;
    lv_value_precise_t center_y;
    lv_value_precise_t focal_length;
    lv_value_precise_t near_plane;
    lv_value_precise_t far_plane;
} lv_mesh_camera_t;

/** All arrays are application-owned. Only transforms and output are written.
 * Keep the bind pose separate so every seek starts from the same geometry. */
typedef struct {
    const lv_mesh_vertex_t * vertices;
    const lv_mesh_weights_t * weights;
    uint32_t vertex_count;
    const lv_mesh_bone_t * bones;
    uint16_t bone_count;
    const lv_anim_mesh_frame_t * frames;
    uint32_t frame_count;
    lv_mesh_transform_t * transforms;   /**< Workspace with bone_count elements */
    lv_mesh_vertex_t * output;          /**< Workspace with vertex_count elements */
    const lv_mesh_camera_t * camera;     /**< NULL for screen coordinates */
    lv_obj_t * obj;                     /**< Optional widget invalidated after each successful sample */
} lv_anim_mesh_t;

/**********************
 * GLOBAL PROTOTYPES
 **********************/

/**
 * Build a regular grid covering an inclusive pixel rectangle. The top left
 * vertex has UV (0,0) and the bottom right has UV (1,1).
 * @param dsc            initialized mesh descriptor, material fields are preserved
 * @param vertices       storage for (cols + 1) * (rows + 1) vertices
 * @param vertex_capacity available vertex count
 * @param indices        storage for cols * rows * 6 indices
 * @param index_capacity available index count
 * @param cols           number of horizontal cells
 * @param rows           number of vertical cells
 * @param area           rectangle covered before applying the descriptor offset
 * @return               LV_RESULT_OK on success
 */
lv_result_t lv_mesh_init_grid(lv_draw_mesh_dsc_t * dsc, lv_mesh_vertex_t * vertices, uint32_t vertex_capacity,
                              uint16_t * indices, uint32_t index_capacity, uint16_t cols, uint16_t rows,
                              const lv_area_t * area);

/**
 * Set each vertex's Z from a grayscale depth map at its UV coordinate.
 * The map is bilinearly sampled with clamped coordinates.
 * @param vertices       vertices to update
 * @param count          number of vertices
 * @param map            L8 draw buffer
 * @param black_z        model Z assigned to value 0
 * @param white_z        model Z assigned to value 255
 * @return               LV_RESULT_OK on success
 */
lv_result_t lv_mesh_apply_depth_map(lv_mesh_vertex_t * vertices, uint32_t count, const lv_draw_buf_t * map,
                                    lv_value_precise_t black_z, lv_value_precise_t white_z);

/**
 * Project vertices into screen coordinates for lv_draw_mesh(). The source
 * and destination can be the same array. UVs and colors are preserved.
 * @param camera         camera parameters
 * @param src            model vertices
 * @param dst            space for count projected vertices
 * @param count          number of vertices
 * @return               LV_RESULT_INVALID without modifying dst if a vertex is outside the depth range
 */
lv_result_t lv_mesh_project(const lv_mesh_camera_t * camera, const lv_mesh_vertex_t * src,
                            lv_mesh_vertex_t * dst, uint32_t count);

/**
 * Initialize a pose to zero translation, identity rotation and unit scale.
 * @param pose           pose to initialize
 */
void lv_mesh_pose_init(lv_mesh_pose_t * pose);

/**
 * Set the rotation of a local pose from an axis and angle.
 * @param pose           pose to update
 * @param axis           nonzero rotation axis, need not be normalized
 * @param angle          rotation in degrees
 * @return               LV_RESULT_OK on success
 */
lv_result_t lv_mesh_pose_set_rotation(lv_mesh_pose_t * pose, const lv_mesh_vec3_t * axis, lv_value_precise_t angle);

/**
 * Build one transform per bone, applying parents before their children.
 * @param bones          skeleton in parent-first order
 * @param poses          one local pose per bone
 * @param transforms     space for count transforms
 * @param count          number of bones
 * @return               LV_RESULT_OK on success
 */
lv_result_t lv_mesh_build_transforms(const lv_mesh_bone_t * bones, const lv_mesh_pose_t * poses,
                                     lv_mesh_transform_t * transforms, uint16_t count);

/**
 * Blend up to four transforms per vertex. The source and destination can be
 * the same array for a single deformation. For animation use a separate bind pose.
 * @param src            undeformed mesh vertices
 * @param dst            storage for count deformed vertices
 * @param weights        one set of bone indices and weights per vertex
 * @param count          number of vertices
 * @param transforms     bone transforms
 * @param bone_count     number of transforms
 * @return               LV_RESULT_INVALID if a nonzero weight references an absent bone
 */
lv_result_t lv_mesh_skin(const lv_mesh_vertex_t * src, lv_mesh_vertex_t * dst, const lv_mesh_weights_t * weights,
                         uint32_t count, const lv_mesh_transform_t * transforms, uint16_t bone_count);

/**
 * Check key order, skeleton hierarchy, pose data and nonzero weights.
 * @param mesh           mesh animation
 * @return               LV_RESULT_OK if the animation is well formed
 */
lv_result_t lv_anim_mesh_validate(const lv_anim_mesh_t * mesh);

/**
 * Seek directly to a time, clamped at the last key. This samples a pose,
 * deforms the original vertices, optionally projects and invalidates the widget.
 * @param mesh           mesh animation
 * @param time           milliseconds since the start of the clip
 * @return               LV_RESULT_OK if the output is ready to draw
 */
lv_result_t lv_anim_mesh_set_time(const lv_anim_mesh_t * mesh, uint32_t time);

/**
 * Initialize a standard LVGL animation to play a mesh clip. The application
 * may set repeats, delays, reverse duration and callbacks before lv_anim_start().
 * @param a              animation to initialize
 * @param mesh           clip and output arrays, borrowed until playback stops
 * @return               LV_RESULT_OK for a valid clip with a positive duration
 */
lv_result_t lv_anim_mesh_init(lv_anim_t * a, lv_anim_mesh_t * mesh);

#endif /*LV_USE_DRAW_SW_MESH*/

#ifdef __cplusplus
} /*extern "C"*/
#endif

#endif /*LV_ANIM_MESH_H*/
