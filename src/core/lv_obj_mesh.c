/**
 * @file lv_obj_mesh.c
 *
 */

/*********************
 *      INCLUDES
 *********************/

#include "lv_obj_draw_private.h"

#if LV_USE_DRAW_SW_MESH

#include "lv_obj_private.h"
#include "../draw/lv_draw_mesh_private.h"
#include "../misc/lv_area_private.h"

/*********************
 *      DEFINES
 *********************/

#define MY_CLASS (&lv_obj_class)

/**********************
 *      TYPEDEFS
 **********************/

typedef struct _lv_obj_mesh_t {
    lv_draw_mesh_dsc_t dsc;
    lv_anim_mesh_t clip;
    uint32_t time;
    bool hidden;
} lv_obj_mesh_t;

/**********************
 *  STATIC PROTOTYPES
 **********************/

static void set_time(void * var, int32_t time);
static bool position_mesh(const lv_obj_t * obj, lv_draw_mesh_dsc_t * dsc, lv_area_t * clip);

/**********************
 *   GLOBAL FUNCTIONS
 **********************/

lv_result_t lv_obj_set_mesh(lv_obj_t * obj, const lv_draw_mesh_dsc_t * dsc, const lv_anim_mesh_t * clip)
{
    LV_CHECK_OBJ(obj, MY_CLASS, return LV_RESULT_INVALID);

    lv_obj_mesh_t * old = obj->spec_attr ? obj->spec_attr->mesh : NULL;
    if(!dsc) {
        if(clip) return LV_RESULT_INVALID;
        if(!old) return LV_RESULT_OK;
        obj->spec_attr->mesh = NULL;
        lv_free(old);
        lv_obj_invalidate(obj);
        lv_anim_delete(obj, set_time);
        return LV_RESULT_OK;
    }

    if(!dsc->indices || !dsc->index_count || dsc->index_count % 3) return LV_RESULT_INVALID;
    if(dsc->vertex_count < 3 || dsc->vertex_count > 65536) return LV_RESULT_INVALID;
    if(dsc->depth && !lv_draw_mesh_depth_valid(dsc->depth)) return LV_RESULT_INVALID;
    lv_obj_mesh_t next = {0};
    next.dsc = *dsc;
    if(clip) {
        if(clip->vertex_count != dsc->vertex_count || lv_anim_mesh_validate(clip) != LV_RESULT_OK) {
            return LV_RESULT_INVALID;
        }
        next.clip = *clip;
        /*The widget invalidates only the changed bounds after a seek.*/
        next.clip.obj = NULL;
        next.dsc.vertices = clip->output;
        if(lv_anim_mesh_set_time(&next.clip, 0) != LV_RESULT_OK) return LV_RESULT_INVALID;
    }
    else if(!dsc->vertices) {
        return LV_RESULT_INVALID;
    }

    if(!old) {
        lv_obj_spec_attr_t * attr = lv_obj_allocate_spec_attr(obj);
        if(!attr) return LV_RESULT_INVALID;
        attr->mesh = lv_malloc(sizeof(*attr->mesh));
        if(!attr->mesh) return LV_RESULT_INVALID;
    }
    *obj->spec_attr->mesh = next;
    lv_obj_invalidate(obj);
    if(old) lv_anim_delete(obj, set_time);
    return LV_RESULT_OK;
}

lv_result_t lv_obj_set_mesh_time(lv_obj_t * obj, uint32_t time)
{
    LV_CHECK_OBJ(obj, MY_CLASS, return LV_RESULT_INVALID);
    lv_obj_mesh_t * mesh = obj->spec_attr ? obj->spec_attr->mesh : NULL;
    if(!mesh || !mesh->clip.frames) return LV_RESULT_INVALID;

    lv_area_t before;
    bool was_visible = lv_obj_get_mesh_bounds(obj, &before);
    mesh->time = LV_MIN(time, mesh->clip.frames[mesh->clip.frame_count - 1].time);
    lv_result_t res = lv_anim_mesh_set_time(&mesh->clip, mesh->time);
    mesh->hidden = res != LV_RESULT_OK;

    /*A joint can move the entire mesh between two disjoint rectangles.
     *Let the invalidation code decide whether joining them costs less.*/
    lv_area_t after;
    bool visible = lv_obj_get_mesh_bounds(obj, &after);
    if(was_visible) lv_obj_invalidate_area(obj, &before);
    if(visible && (!was_visible || !lv_area_is_equal(&before, &after))) lv_obj_invalidate_area(obj, &after);
    return res;
}

uint32_t lv_obj_get_mesh_time(const lv_obj_t * obj)
{
    LV_CHECK_OBJ(obj, MY_CLASS, return 0);
    return obj->spec_attr && obj->spec_attr->mesh ? obj->spec_attr->mesh->time : 0;
}

lv_result_t lv_obj_init_mesh_anim(lv_obj_t * obj, lv_anim_t * a)
{
    LV_CHECK_OBJ(obj, MY_CLASS, return LV_RESULT_INVALID);
    LV_CHECK_ARG(a != NULL, return LV_RESULT_INVALID);
    lv_obj_mesh_t * mesh = obj->spec_attr ? obj->spec_attr->mesh : NULL;
    if(!mesh || lv_anim_mesh_init(a, &mesh->clip) != LV_RESULT_OK) return LV_RESULT_INVALID;

    /*Target the widget, so the ordinary object destructor stops the animation
     *before releasing the binding. Other animations keep their own callbacks.*/
    lv_anim_set_var(a, obj);
    lv_anim_set_exec_cb(a, set_time);
    return LV_RESULT_OK;
}

bool lv_obj_get_mesh_bounds(const lv_obj_t * obj, lv_area_t * bounds)
{
    LV_CHECK_OBJ(obj, MY_CLASS, return false);
    LV_CHECK_ARG(bounds != NULL, return false);
    lv_draw_mesh_dsc_t dsc;
    lv_area_t clip;
    if(!position_mesh(obj, &dsc, &clip)) return false;
    lv_area_t area;
    if(!lv_draw_mesh_get_bounds(&dsc, &area)) return false;
    if(dsc.depth && !lv_area_intersect(&area, &area, &dsc.depth->area)) return false;
    return lv_area_intersect(bounds, &area, &clip);
}

bool lv_obj_mesh_hit_test(const lv_obj_t * obj, const lv_point_t * point, lv_mesh_hit_t * hit)
{
    LV_CHECK_OBJ(obj, MY_CLASS, return false);
    LV_CHECK_ARG(point != NULL, return false);
    LV_CHECK_ARG(hit != NULL, return false);

    lv_draw_mesh_dsc_t dsc;
    lv_area_t clip;
    if(!position_mesh(obj, &dsc, &clip)) return false;
    if(!lv_area_is_point_on(&clip, point, 0)) return false;
    return lv_draw_mesh_hit_test(&dsc, point, hit);
}

void lv_obj_draw_mesh(lv_obj_t * obj, lv_layer_t * layer)
{
    lv_draw_mesh_dsc_t dsc;
    lv_area_t content;
    if(!position_mesh(obj, &dsc, &content)) return;
    lv_area_t saved = layer->_clip_area;
    if(!lv_area_intersect(&content, &content, &saved)) return;

    dsc.base.layer = layer;
    lv_opa_t opa = dsc.opa;
    lv_color_t recolor = dsc.recolor;
    lv_opa_t recolor_opa = dsc.recolor_opa;
    lv_obj_init_draw_mesh_dsc(obj, LV_PART_MAIN, &dsc);
    if(opa < LV_OPA_MAX) dsc.opa = LV_OPA_MIX2(dsc.opa, opa);
    if(dsc.opa <= LV_OPA_MIN) return;
    if(dsc.recolor_opa == LV_OPA_TRANSP) {
        dsc.recolor = recolor;
        dsc.recolor_opa = recolor_opa;
    }

    /*Partial refreshes must not compare the new pose against the old pose.*/
    if(dsc.depth && !dsc.depth_read_only) lv_mesh_depth_clear(dsc.depth, &content);
    layer->_clip_area = content;
    lv_draw_mesh(layer, &dsc);
    layer->_clip_area = saved;
}

/**********************
 *   STATIC FUNCTIONS
 **********************/

static void set_time(void * var, int32_t time)
{
    lv_obj_set_mesh_time(var, (uint32_t)LV_MAX(0, time));
}

static bool position_mesh(const lv_obj_t * obj, lv_draw_mesh_dsc_t * dsc, lv_area_t * clip)
{
    const lv_obj_mesh_t * mesh = obj->spec_attr ? obj->spec_attr->mesh : NULL;
    if(!mesh || mesh->hidden) return false;
    lv_obj_get_content_coords(obj, clip);
    if(clip->x1 > clip->x2 || clip->y1 > clip->y2) return false;
    *dsc = mesh->dsc;
    int64_t x = (int64_t)dsc->offset.x + clip->x1;
    int64_t y = (int64_t)dsc->offset.y + clip->y1;
    if(x < -LV_MESH_LIMIT || x > LV_MESH_LIMIT || y < -LV_MESH_LIMIT || y > LV_MESH_LIMIT) return false;
    dsc->offset.x = (int32_t)x;
    dsc->offset.y = (int32_t)y;
    return true;
}

#endif /*LV_USE_DRAW_SW_MESH*/
