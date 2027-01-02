/**
 * @file lv_mesh.c
 *
 */

/*********************
 *      INCLUDES
 *********************/

#include "../lvgl_public.h"

#if LV_USE_DRAW_SW_MESH

#include "../draw/lv_draw_mesh_private.h"
#include <math.h>

/*********************
 *      DEFINES
 *********************/

/**********************
 *  STATIC PROTOTYPES
 **********************/

static lv_value_precise_t sample_depth(const lv_draw_buf_t * map, lv_value_precise_t u, lv_value_precise_t v);
static bool camera_valid(const lv_mesh_camera_t * camera);
static bool project_vertex(const lv_mesh_camera_t * camera, const lv_mesh_vertex_t * src, lv_mesh_vertex_t * dst);

/**********************
 *   GLOBAL FUNCTIONS
 **********************/

lv_result_t lv_mesh_init_grid(lv_draw_mesh_dsc_t * dsc, lv_mesh_vertex_t * vertices, uint32_t vertex_capacity,
                              uint16_t * indices, uint32_t index_capacity, uint16_t cols, uint16_t rows,
                              const lv_area_t * area)
{
    LV_CHECK_ARG(dsc != NULL, return LV_RESULT_INVALID);
    LV_CHECK_ARG(vertices != NULL, return LV_RESULT_INVALID);
    LV_CHECK_ARG(indices != NULL, return LV_RESULT_INVALID);
    LV_CHECK_ARG(area != NULL, return LV_RESULT_INVALID);
    LV_CHECK_ARG(cols != 0 && rows != 0, return LV_RESULT_INVALID);

    uint32_t stride = (uint32_t)cols + 1;
    uint64_t count = (uint64_t)stride * (rows + 1U);
    if(count > 65536 || count > vertex_capacity) return LV_RESULT_INVALID;
    uint32_t index_count = (uint32_t)cols * rows * 6U;
    if(index_count > index_capacity) return LV_RESULT_INVALID;
    if(area->x1 > area->x2 || area->y1 > area->y2) return LV_RESULT_INVALID;
    if(area->x1 < -LV_MESH_LIMIT || area->x2 >= LV_MESH_LIMIT ||
       area->y1 < -LV_MESH_LIMIT || area->y2 >= LV_MESH_LIMIT) return LV_RESULT_INVALID;

    /*The last row lies exactly on the outer boundary. A pixel at x2 must
     *be covered, so the last column is at x2 + 1, not x2. */
    lv_value_precise_t width = (lv_value_precise_t)lv_area_get_width(area);
    lv_value_precise_t height = (lv_value_precise_t)lv_area_get_height(area);
    lv_color32_t white = lv_color32_make(255, 255, 255, 255);
    uint16_t * out = indices;
    for(uint32_t y = 0; y <= rows; y++) {
        lv_value_precise_t v = (lv_value_precise_t)y / rows;
        for(uint32_t x = 0; x <= cols; x++) {
            lv_value_precise_t u = (lv_value_precise_t)x / cols;
            uint32_t i = y * stride + x;
            lv_mesh_vertex_t * vertex = &vertices[i];
            vertex->x = area->x1 + u * width;
            vertex->y = area->y1 + v * height;
            vertex->z = 0.0f;
            vertex->u = u;
            vertex->v = v;
            vertex->inv_w = 1.0f;
            vertex->color = white;
            if(x == cols || y == rows) continue;

            *out++ = (uint16_t)i;
            *out++ = (uint16_t)(i + 1);
            *out++ = (uint16_t)(i + stride + 1);
            *out++ = (uint16_t)i;
            *out++ = (uint16_t)(i + stride + 1);
            *out++ = (uint16_t)(i + stride);
        }
    }
    dsc->vertices = vertices;
    dsc->vertex_count = (uint32_t)count;
    dsc->indices = indices;
    dsc->index_count = index_count;
    return LV_RESULT_OK;
}

lv_result_t lv_mesh_apply_depth_map(lv_mesh_vertex_t * vertices, uint32_t count, const lv_draw_buf_t * map,
                                    lv_value_precise_t black_z, lv_value_precise_t white_z)
{
    LV_CHECK_ARG(vertices != NULL, return LV_RESULT_INVALID);
    LV_CHECK_ARG(map != NULL, return LV_RESULT_INVALID);
    LV_CHECK_ARG(count > 0, return LV_RESULT_INVALID);
    if(map->header.cf != LV_COLOR_FORMAT_L8 || !map->data) return LV_RESULT_INVALID;
    if(map->header.flags & LV_IMAGE_FLAGS_COMPRESSED) return LV_RESULT_INVALID;
    if(!map->header.w || !map->header.h || map->header.stride < map->header.w) return LV_RESULT_INVALID;
    uint64_t end = (uint64_t)(map->header.h - 1) * map->header.stride + map->header.w;
    if(end > map->data_size || !isfinite(black_z) || !isfinite(white_z)) return LV_RESULT_INVALID;

    for(uint32_t i = 0; i < count; i++) {
        if(!isfinite(vertices[i].u) || !isfinite(vertices[i].v)) return LV_RESULT_INVALID;
    }
    for(uint32_t i = 0; i < count; i++) {
        lv_value_precise_t t = sample_depth(map, vertices[i].u, vertices[i].v);
        vertices[i].z = black_z * (1.0f - t) + white_z * t;
    }
    return LV_RESULT_OK;
}

lv_result_t lv_mesh_project(const lv_mesh_camera_t * camera, const lv_mesh_vertex_t * src,
                            lv_mesh_vertex_t * dst, uint32_t count)
{
    LV_CHECK_ARG(camera != NULL, return LV_RESULT_INVALID);
    LV_CHECK_ARG(src != NULL, return LV_RESULT_INVALID);
    LV_CHECK_ARG(dst != NULL, return LV_RESULT_INVALID);
    LV_CHECK_ARG(count > 0, return LV_RESULT_INVALID);
    if(!camera_valid(camera)) return LV_RESULT_INVALID;

    /*Check the entire projection first. A near-plane crossing must not leave
     *part of an in-place mesh in model space and the rest in screen space. */
    lv_mesh_vertex_t tmp;
    for(uint32_t i = 0; i < count; i++) {
        if(!project_vertex(camera, &src[i], &tmp)) return LV_RESULT_INVALID;
    }
    for(uint32_t i = 0; i < count; i++) {
        project_vertex(camera, &src[i], &dst[i]);
    }
    return LV_RESULT_OK;
}

/**********************
 *   STATIC FUNCTIONS
 **********************/

static lv_value_precise_t sample_depth(const lv_draw_buf_t * map, lv_value_precise_t u, lv_value_precise_t v)
{
    uint32_t last_x = map->header.w - 1;
    uint32_t last_y = map->header.h - 1;
    lv_value_precise_t x = LV_CLAMP(0.0f, u * map->header.w - 0.5f, (lv_value_precise_t)last_x);
    lv_value_precise_t y = LV_CLAMP(0.0f, v * map->header.h - 0.5f, (lv_value_precise_t)last_y);
    uint32_t x0 = (uint32_t)x;
    uint32_t y0 = (uint32_t)y;
    uint32_t x1 = LV_MIN(x0 + 1, last_x);
    uint32_t y1 = LV_MIN(y0 + 1, last_y);
    lv_value_precise_t tx = x - x0;
    lv_value_precise_t ty = y - y0;
    const uint8_t * top = map->data + y0 * map->header.stride;
    const uint8_t * bottom = map->data + y1 * map->header.stride;
    lv_value_precise_t a = top[x0] + tx * (top[x1] - top[x0]);
    lv_value_precise_t b = bottom[x0] + tx * (bottom[x1] - bottom[x0]);
    return (a + (b - a) * ty) / 255.0f;
}

static bool camera_valid(const lv_mesh_camera_t * camera)
{
    return camera->near_plane > 0.0f && camera->far_plane > camera->near_plane &&
           camera->focal_length > 0.0f && isfinite(camera->far_plane) && isfinite(camera->focal_length) &&
           isfinite(camera->center_x) && isfinite(camera->center_y);
}

static bool project_vertex(const lv_mesh_camera_t * camera, const lv_mesh_vertex_t * src, lv_mesh_vertex_t * dst)
{
    lv_value_precise_t distance = camera->focal_length + src->z;
    if(!(distance >= camera->near_plane && distance <= camera->far_plane)) return false;
    lv_value_precise_t scale = camera->focal_length / distance;
    if(scale < 1.0f / 65536.0f || scale > 65536.0f) return false;
    lv_value_precise_t x = camera->center_x + (src->x - camera->center_x) * scale;
    lv_value_precise_t y = camera->center_y + (src->y - camera->center_y) * scale;
    if(!(x >= -LV_MESH_LIMIT && x <= LV_MESH_LIMIT && y >= -LV_MESH_LIMIT && y <= LV_MESH_LIMIT)) return false;
    lv_value_precise_t z = ((distance - camera->near_plane) / distance) *
                           (camera->far_plane / (camera->far_plane - camera->near_plane));

    *dst = *src;
    dst->x = x;
    dst->y = y;
    dst->z = LV_CLAMP(0.0f, z, 1.0f);
    dst->inv_w = scale;
    return true;
}

#endif /*LV_USE_DRAW_SW_MESH*/
