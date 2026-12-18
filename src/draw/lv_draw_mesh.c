/**
 * @file lv_draw_mesh.c
 *
 */

/*********************
 *      INCLUDES
 *********************/

#include "lv_draw_mesh_private.h"

#if LV_USE_DRAW_SW_MESH

#include "lv_draw_private.h"
#include "../misc/lv_area_private.h"

/*********************
 *      DEFINES
 *********************/

/**********************
 *  STATIC PROTOTYPES
 **********************/

static bool geometry_valid(const lv_draw_mesh_dsc_t * dsc);
static bool vertex_valid(const lv_mesh_vertex_t * v);
static int32_t snap(lv_value_precise_t x);
static void make_edge(lv_mesh_edge_t * edge, const lv_point_t * a, const lv_point_t * b);
static void swap_points(lv_point_t * a, lv_point_t * b);

/**********************
 *   GLOBAL FUNCTIONS
 **********************/

void lv_draw_mesh_dsc_init(lv_draw_mesh_dsc_t * dsc)
{
    LV_CHECK_ARG(dsc != NULL, return);
    lv_memzero(dsc, sizeof(*dsc));
    dsc->base.dsc_size = sizeof(*dsc);
    dsc->opa = LV_OPA_COVER;
}

lv_draw_mesh_dsc_t * lv_draw_dsc_get_mesh_dsc(lv_draw_dsc_t * dsc)
{
    LV_CHECK_ARG(dsc != NULL, return NULL);
    LV_CHECK_ARG(dsc->type == LV_DRAW_DSC_TYPE_MESH, return NULL);
    return (lv_draw_mesh_dsc_t *)dsc;
}

void lv_draw_mesh(lv_layer_t * layer, const lv_draw_mesh_dsc_t * dsc)
{
    LV_CHECK_ARG(layer != NULL, return);
    LV_CHECK_ARG(dsc != NULL, return);
    if(dsc->opa <= LV_OPA_MIN) return;

    lv_area_t bounds;
    if(!lv_draw_mesh_get_bounds(dsc, &bounds)) return;
    if(dsc->depth && !lv_draw_mesh_depth_valid(dsc->depth)) return;

    LV_PROFILER_DRAW_BEGIN;
    lv_draw_mesh_dsc_t local = *dsc;
    lv_draw_dsc_submit(&local.base, LV_DRAW_DSC_TYPE_MESH, layer, &bounds);
    LV_PROFILER_DRAW_END;
}

bool lv_draw_mesh_get_bounds(const lv_draw_mesh_dsc_t * dsc, lv_area_t * bounds)
{
    LV_CHECK_ARG(dsc != NULL, return false);
    LV_CHECK_ARG(bounds != NULL, return false);
    if(!geometry_valid(dsc)) return false;

    lv_area_t area = {LV_MESH_LIMIT, LV_MESH_LIMIT, -LV_MESH_LIMIT, -LV_MESH_LIMIT};
    for(uint32_t i = 0; i < dsc->vertex_count; i++) {
        const lv_mesh_vertex_t * v = &dsc->vertices[i];
        if(!vertex_valid(v)) return false;
        int32_t x = (int32_t)v->x;
        int32_t y = (int32_t)v->y;
        area.x1 = LV_MIN(area.x1, x - (v->x < x));
        area.y1 = LV_MIN(area.y1, y - (v->y < y));
        area.x2 = LV_MAX(area.x2, x - (v->x <= x));
        area.y2 = LV_MAX(area.y2, y - (v->y <= y));
    }
    if(area.x2 < area.x1 || area.y2 < area.y1) return false;
    lv_area_move(&area, dsc->offset.x, dsc->offset.y);
    *bounds = area;
    return true;
}

bool lv_draw_mesh_hit_test(const lv_draw_mesh_dsc_t * dsc, const lv_point_t * point, lv_mesh_hit_t * hit)
{
    LV_CHECK_ARG(dsc != NULL, return false);
    LV_CHECK_ARG(point != NULL, return false);
    LV_CHECK_ARG(hit != NULL, return false);

    lv_area_t bounds;
    if(!lv_draw_mesh_get_bounds(dsc, &bounds)) return false;
    if(!lv_area_is_point_on(&bounds, point, 0)) return false;
    if(dsc->depth && !lv_area_is_point_on(&dsc->depth->area, point, 0)) return false;

    bool found = false;
    for(uint32_t i = 0; i < dsc->index_count; i += 3) {
        lv_mesh_face_t face;
        if(!lv_draw_mesh_prepare_face(dsc, i, &face)) continue;
        if(!lv_area_is_point_on(&face.bounds, point, 0)) continue;
        int64_t edges[3];
        uint32_t j;
        for(j = 0; j < 3; j++) {
            edges[j] = lv_mesh_edge_value(&face.edges[j], point->x, point->y);
            if(edges[j] < face.edges[j].bias) break;
        }
        if(j != 3) continue;

        lv_value_precise_t weights[3];
        lv_value_precise_t z;
        lv_mesh_interpolate(&face, edges[0], edges[1], edges[2], weights, &z);
        if(found && dsc->depth && !dsc->depth_read_only && lv_mesh_depth_sample(z) >= lv_mesh_depth_sample(hit->z)) continue;
        hit->z = z;
        hit->triangle = i / 3;
        lv_mesh_texcoords(&face, weights, &hit->u, &hit->v);
        found = true;
    }
    return found;
}

lv_result_t lv_mesh_depth_init(lv_mesh_depth_t * depth, uint16_t * data, uint32_t capacity,
                               uint32_t stride, const lv_area_t * area)
{
    LV_CHECK_ARG(depth != NULL, return LV_RESULT_INVALID);
    LV_CHECK_ARG(data != NULL, return LV_RESULT_INVALID);
    LV_CHECK_ARG(area != NULL, return LV_RESULT_INVALID);
    lv_mesh_depth_t tmp = {data, stride, capacity, * area};
    if(!lv_draw_mesh_depth_valid(&tmp)) return LV_RESULT_INVALID;
    *depth = tmp;
    lv_mesh_depth_clear(depth, NULL);
    return LV_RESULT_OK;
}

void lv_mesh_depth_clear(lv_mesh_depth_t * depth, const lv_area_t * area)
{
    LV_CHECK_ARG(depth != NULL, return);
    if(!lv_draw_mesh_depth_valid(depth)) return;
    lv_area_t rect = depth->area;
    if(area && !lv_area_intersect(&rect, area, &depth->area)) return;

    uint32_t width = lv_area_get_width(&rect);
    uint32_t offset = rect.x1 - depth->area.x1;
    for(int32_t y = rect.y1; y <= rect.y2; y++) {
        uint32_t row = (y - depth->area.y1) * depth->stride;
        lv_memset(depth->data + row + offset, 0xff, width * sizeof(uint16_t));
    }
}

bool lv_draw_mesh_depth_valid(const lv_mesh_depth_t * depth)
{
    const lv_area_t * a = &depth->area;
    if(!depth->data || a->x1 > a->x2 || a->y1 > a->y2) return false;
    if(a->x1 < LV_COORD_MIN || a->x2 > LV_COORD_MAX || a->y1 < LV_COORD_MIN || a->y2 > LV_COORD_MAX) return false;
    uint32_t w = lv_area_get_width(a);
    uint32_t h = lv_area_get_height(a);
    if(depth->stride < w) return false;
    uint64_t end = (uint64_t)(h - 1) * depth->stride + w;
    return end <= depth->capacity && end <= SIZE_MAX / sizeof(uint16_t);
}

bool lv_draw_mesh_prepare_face(const lv_draw_mesh_dsc_t * dsc, uint32_t first, lv_mesh_face_t * face)
{
    lv_point_t p[3];
    for(uint32_t i = 0; i < 3; i++) {
        uint16_t index = dsc->indices[first + i];
        if(index >= dsc->vertex_count) return false;
        const lv_mesh_vertex_t * v = &dsc->vertices[index];
        face->v[i] = v;
        p[i].x = snap(v->x) + dsc->offset.x * LV_MESH_SUBPX;
        p[i].y = snap(v->y) + dsc->offset.y * LV_MESH_SUBPX;
    }

    int64_t area = (int64_t)(p[1].x - p[0].x) * (p[2].y - p[0].y) -
                   (int64_t)(p[1].y - p[0].y) * (p[2].x - p[0].x);
    if(area == 0) return false;
    if(area < 0) {
        if(dsc->cull_back) return false;
        const lv_mesh_vertex_t * tmp = face->v[1];
        face->v[1] = face->v[2];
        face->v[2] = tmp;
        swap_points(&p[1], &p[2]);
        area = -area;
    }
    face->inv_area = 1.0f / (lv_value_precise_t)area;
    make_edge(&face->edges[0], &p[1], &p[2]);
    make_edge(&face->edges[1], &p[2], &p[0]);
    make_edge(&face->edges[2], &p[0], &p[1]);

    /*Conservative pixel bounds. The edge equations decide actual coverage. */
    face->bounds.x1 = LV_MIN3(p[0].x, p[1].x, p[2].x) / LV_MESH_SUBPX - 1;
    face->bounds.y1 = LV_MIN3(p[0].y, p[1].y, p[2].y) / LV_MESH_SUBPX - 1;
    face->bounds.x2 = LV_MAX3(p[0].x, p[1].x, p[2].x) / LV_MESH_SUBPX;
    face->bounds.y2 = LV_MAX3(p[0].y, p[1].y, p[2].y) / LV_MESH_SUBPX;
    return true;
}

/**********************
 *   STATIC FUNCTIONS
 **********************/

static bool geometry_valid(const lv_draw_mesh_dsc_t * dsc)
{
    if(!dsc->vertices || !dsc->indices || dsc->vertex_count < 3 || dsc->vertex_count > 65536) return false;
    if(!dsc->index_count || dsc->index_count % 3 || dsc->index_count > UINT32_MAX / sizeof(uint16_t)) return false;
    if(dsc->offset.x < -LV_MESH_LIMIT || dsc->offset.x > LV_MESH_LIMIT) return false;
    if(dsc->offset.y < -LV_MESH_LIMIT || dsc->offset.y > LV_MESH_LIMIT) return false;
    return true;
}

static bool vertex_valid(const lv_mesh_vertex_t * v)
{
    return v->x >= -LV_MESH_LIMIT && v->x <= LV_MESH_LIMIT && v->y >= -LV_MESH_LIMIT && v->y <= LV_MESH_LIMIT &&
           v->z >= 0.0f && v->z <= 1.0f && v->u >= -4096.0f && v->u <= 4096.0f && v->v >= -4096.0f && v->v <= 4096.0f &&
           v->inv_w >= 1.0f / 65536.0f && v->inv_w <= 65536.0f;
}

static int32_t snap(lv_value_precise_t x)
{
    return (int32_t)(x * LV_MESH_SUBPX + (x < 0.0f ? -0.5f : 0.5f));
}

static void make_edge(lv_mesh_edge_t * edge, const lv_point_t * a, const lv_point_t * b)
{
    int32_t dx = b->x - a->x;
    int32_t dy = b->y - a->y;
    edge->x = -dy * LV_MESH_SUBPX;
    edge->y = dx * LV_MESH_SUBPX;
    edge->constant = (int64_t)dy * a->x - (int64_t)dx * a->y + (int64_t)(dx - dy) * (LV_MESH_SUBPX / 2);
    /*Include the top and left, exclude the bottom and right. This is what
     *keeps a translucent surface from blending twice at a shared diagonal. */
    edge->bias = (dy < 0 || (dy == 0 && dx > 0)) ? 0 : 1;
}

static void swap_points(lv_point_t * a, lv_point_t * b)
{
    lv_point_t tmp = *a;
    *a = *b;
    *b = tmp;
}

#endif /*LV_USE_DRAW_SW_MESH*/
