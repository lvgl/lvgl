/**
 * @file lv_draw_mesh.h
 *
 */

#ifndef LV_DRAW_MESH_H
#define LV_DRAW_MESH_H

#ifdef __cplusplus
extern "C" {
#endif

/*********************
 *      INCLUDES
 *********************/

#include "lv_draw.h"

#if LV_USE_DRAW_SW_MESH

/*********************
 *      DEFINES
 *********************/

/** A cleared depth sample accepts every vertex, including the far plane. */
#define LV_MESH_DEPTH_CLEAR 65535U

/**********************
 *      TYPEDEFS
 **********************/

/** Addressing outside a normalized texture rectangle. */
typedef enum {
    LV_MESH_WRAP_CLAMP,   /**< Extend the first and last texels */
    LV_MESH_WRAP_REPEAT,  /**< Tile the texture */
    LV_MESH_WRAP_MIRROR,  /**< Reverse every second copy */
} lv_mesh_wrap_t;

/** A projected vertex. The point (0, 0) is the top left corner of the first
 * pixel. Its center is (0.5, 0.5). Set inv_w to 1 for an affine surface. */
typedef struct {
    lv_value_precise_t x;
    lv_value_precise_t y;
    lv_value_precise_t z;               /**< Screen depth from 0 (near) to 1 (far) */
    lv_value_precise_t u;               /**< Normalized horizontal texture coordinate */
    lv_value_precise_t v;               /**< Normalized vertical texture coordinate */
    lv_value_precise_t inv_w;           /**< Positive reciprocal projection weight */
    lv_color32_t color;    /**< Straight RGBA multiplier. Opaque white preserves a texel. */
} lv_mesh_vertex_t;

/** Optional application-owned depth storage, shared across draw calls.
 * Each row starts stride samples after the previous row, including padding. */
typedef struct {
    uint16_t * data;
    uint32_t stride;
    uint32_t capacity;
    lv_area_t area;        /**< Absolute pixel coordinates, independent of the current clip */
} lv_mesh_depth_t;

/** Geometry and material for a single indexed triangle list. Pointers are
 * borrowed. Do not modify the buffers until the draw unit has finished. */
typedef struct {
    lv_draw_dsc_t base;
    const lv_mesh_vertex_t * vertices;
    const uint16_t * indices;    /**< Three indices per triangle, either winding */
    uint32_t vertex_count;
    uint32_t index_count;
    const lv_draw_buf_t * texture; /**< Decoded pixels or NULL for vertex colors */
    lv_mesh_depth_t * depth;       /**< Optional depth test, smaller values win */
    lv_point_t offset;           /**< Translation in layer coordinates */
    lv_mesh_wrap_t wrap_u;
    lv_mesh_wrap_t wrap_v;
    lv_color_t recolor;
    lv_opa_t recolor_opa;
    lv_opa_t opa;
    lv_blend_mode_t blend_mode;
    bool bilinear;               /**< Interpolate four texels with alpha weighting */
    bool depth_read_only;        /**< Test against depth without updating it */
    bool cull_back;              /**< Draw only clockwise faces in screen coordinates */
} lv_draw_mesh_dsc_t;

/** Texture coordinates and depth at the center of a picked pixel. */
typedef struct {
    lv_value_precise_t u;
    lv_value_precise_t v;
    lv_value_precise_t z;
    uint32_t triangle;           /**< Zero-based triangle number in the index list */
} lv_mesh_hit_t;

/**********************
 * GLOBAL PROTOTYPES
 **********************/

/**
 * Initialize an opaque mesh using nearest sampling and clamped coordinates.
 * @param dsc       descriptor to initialize
 */
void lv_draw_mesh_dsc_init(lv_draw_mesh_dsc_t * dsc);

/**
 * Get the mesh descriptor from a draw event.
 * @param dsc       descriptor of type LV_DRAW_DSC_TYPE_MESH
 * @return          the typed descriptor
 */
lv_draw_mesh_dsc_t * lv_draw_dsc_get_mesh_dsc(lv_draw_dsc_t * dsc);

/**
 * Submit an indexed mesh to a draw unit with mesh support or a software fallback.
 * @param layer     destination layer
 * @param dsc       initialized mesh descriptor
 * @note The source texture and the destination must use separate memory.
 */
void lv_draw_mesh(lv_layer_t * layer, const lv_draw_mesh_dsc_t * dsc);

/**
 * Rasterize a mesh synchronously into a writable CPU buffer. This bypasses
 * display dispatch and draw events. Use it to prepare an image for a GPU
 * without a software fallback. Keep the destination separate from the texture.
 * @param dest      RGB565, RGB888, XRGB8888 or straight ARGB8888 draw buffer
 * @param dsc       mesh in buffer coordinates
 * @param clip      inclusive update area, NULL for the whole buffer @nullable
 * @return          LV_RESULT_INVALID for invalid geometry, storage or unsupported format
 */
lv_result_t lv_draw_mesh_to_buf(lv_draw_buf_t * dest, const lv_draw_mesh_dsc_t * dsc, const lv_area_t * clip);

/**
 * Find the bounds of a mesh including its offset, before clipping.
 * @param dsc       mesh descriptor
 * @param bounds    destination for the inclusive rectangle
 * @return          false for empty geometry or out of range coordinates
 */
bool lv_draw_mesh_get_bounds(const lv_draw_mesh_dsc_t * dsc, lv_area_t * bounds);

/**
 * Test a point against the geometry. Returns the last face covering the pixel,
 * or the nearest face for writable depth, with earlier faces winning ties. The query does not sample
 * texture alpha or read the contents of a depth buffer.
 * @param dsc       mesh descriptor
 * @param point     pixel in layer coordinates
 * @param hit       destination for interpolated UV and depth
 * @return          true if a triangle contains the pixel center
 */
bool lv_draw_mesh_hit_test(const lv_draw_mesh_dsc_t * dsc, const lv_point_t * point, lv_mesh_hit_t * hit);

/**
 * Initialize and clear an application-owned depth buffer.
 * @param depth     descriptor to initialize
 * @param data      storage for 16-bit samples
 * @param capacity  number of samples available, including padding
 * @param stride    row stride in samples
 * @param area      pixel rectangle covered by the buffer
 * @return          LV_RESULT_INVALID if the storage is too small
 */
lv_result_t lv_mesh_depth_init(lv_mesh_depth_t * depth, uint16_t * data, uint32_t capacity,
                               uint32_t stride, const lv_area_t * area);

/**
 * Reset depth to LV_MESH_DEPTH_CLEAR, preserving padding.
 * @param depth     initialized depth buffer
 * @param area      area to reset in layer coordinates, NULL for the entire buffer @nullable
 */
void lv_mesh_depth_clear(lv_mesh_depth_t * depth, const lv_area_t * area);

#endif /*LV_USE_DRAW_SW_MESH*/

#ifdef __cplusplus
} /*extern "C"*/
#endif

#endif /*LV_DRAW_MESH_H*/
