/**
 * @file lv_draw_mesh_private.h
 *
 */

#ifndef LV_DRAW_MESH_PRIVATE_H
#define LV_DRAW_MESH_PRIVATE_H

#ifdef __cplusplus
extern "C" {
#endif

/*********************
 *      INCLUDES
 *********************/

#include "../lvgl_public.h"

#if LV_USE_DRAW_SW_MESH

/*********************
 *      DEFINES
 *********************/

/*Subpixel precision for shared edges. Limit the position before snapping so
 *differences, edge products and their sum fit comfortably in 64 bits. */
#define LV_MESH_SUBPX 16
#define LV_MESH_LIMIT 1048575

/**********************
 *      TYPEDEFS
 **********************/

typedef struct {
    int32_t x;
    int32_t y;
    int64_t constant;
    int32_t bias;
} lv_mesh_edge_t;

typedef struct {
    lv_mesh_edge_t edges[3];
    const lv_mesh_vertex_t * v[3];
    lv_area_t bounds;
    lv_value_precise_t inv_area;
} lv_mesh_face_t;

/**********************
 * GLOBAL PROTOTYPES
 **********************/

bool lv_draw_mesh_prepare_face(const lv_draw_mesh_dsc_t * dsc, uint32_t first, lv_mesh_face_t * face);

bool lv_draw_mesh_depth_valid(const lv_mesh_depth_t * depth);

/**********************
 *   STATIC FUNCTIONS
 **********************/

/*Evaluate at the pixel center. Keep the tie break out of the weights so the
 *two triangles sharing an edge agree about the color on that edge. */
static inline int64_t lv_mesh_edge_value(const lv_mesh_edge_t * edge, int32_t x, int32_t y)
{
    return (int64_t)edge->x * x + (int64_t)edge->y * y + edge->constant;
}

static inline uint16_t lv_mesh_depth_sample(lv_value_precise_t z)
{
    return (uint16_t)(LV_CLAMP(0.0f, z, 1.0f) * (LV_MESH_DEPTH_CLEAR - 1) + 0.5f);
}

static inline void lv_mesh_interpolate(const lv_mesh_face_t * face, int64_t a, int64_t b, int64_t c,
                                       lv_value_precise_t * weights, lv_value_precise_t * z)
{
    lv_value_precise_t wa = (lv_value_precise_t)a * face->inv_area;
    lv_value_precise_t wb = (lv_value_precise_t)b * face->inv_area;
    lv_value_precise_t wc = (lv_value_precise_t)c * face->inv_area;
    if(z) *z = wa * face->v[0]->z + wb * face->v[1]->z + wc * face->v[2]->z;

    /*Projected depth is already linear in screen space. The texture and
     *vertex colors require perspective correction. */
    wa *= face->v[0]->inv_w;
    wb *= face->v[1]->inv_w;
    wc *= face->v[2]->inv_w;
    lv_value_precise_t norm = 1.0f / (wa + wb + wc);
    weights[0] = wa * norm;
    weights[1] = wb * norm;
    weights[2] = wc * norm;
}

static inline void lv_mesh_texcoords(const lv_mesh_face_t * face, const lv_value_precise_t * w, lv_value_precise_t * u,
                                     lv_value_precise_t * v)
{
    *u = face->v[0]->u * w[0] + face->v[1]->u * w[1] + face->v[2]->u * w[2];
    *v = face->v[0]->v * w[0] + face->v[1]->v * w[1] + face->v[2]->v * w[2];
}

#endif /*LV_USE_DRAW_SW_MESH*/

#ifdef __cplusplus
} /*extern "C"*/
#endif

#endif /*LV_DRAW_MESH_PRIVATE_H*/
