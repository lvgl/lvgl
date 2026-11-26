/**
 * @file lv_draw.c
 *
 */

/*********************
 *      INCLUDES
 *********************/
#include "../lvgl_public.h"
#include "../misc/lv_area_private.h"
#include "../misc/lv_event_private.h"
#include "lv_draw_private.h"
#include "lv_draw_image_private.h"
#include "lv_draw_vector_private.h"
#include "../display/lv_display_private.h"
#include "../core/lv_global.h"
#include "../core/lv_refr_private.h"

/*********************
 *      DEFINES
 *********************/
#define _draw_info LV_GLOBAL_DEFAULT()->draw_info

/**********************
 *      TYPEDEFS
 **********************/

/**********************
 *  STATIC PROTOTYPES
 **********************/
static bool is_independent(lv_layer_t * layer, lv_draw_task_t * t_check, uint8_t draw_unit_id);
static inline size_t get_draw_dsc_size(lv_draw_dsc_type_t type);
static lv_area_t * get_dsc_coords(lv_draw_dsc_t * dsc);
static void send_draw_events(lv_layer_t * layer, lv_draw_task_t * t);
static void apply_coords_change(lv_draw_dsc_t * dsc, const lv_area_t * old_coords, const lv_area_t * new_coords);
static void apply_task_coords_change(lv_draw_task_t * t);
static lv_draw_task_t * get_first_available_task(lv_layer_t * layer);
static void route_task(lv_draw_task_t * t);
static bool unit_takes_task(lv_draw_unit_t * draw_unit, lv_draw_task_t * t);
static bool unit_can_draw(lv_draw_unit_t * draw_unit, lv_layer_t * layer, lv_draw_dsc_t * dsc);
static bool unit_can_draw_type(lv_draw_unit_t * draw_unit, lv_layer_t * layer, lv_draw_dsc_t * dsc);
static void unit_draw(lv_draw_unit_t * draw_unit, lv_layer_t * layer, const lv_area_t * clip_area,
                      lv_draw_dsc_t * dsc, const lv_area_t * coords);

#if LV_LOG_LEVEL <= LV_LOG_LEVEL_INFO
static inline uint32_t get_layer_size_kb(uint32_t size_byte)
{
    return (size_byte + 1023) >> 10;
}
#endif

/**********************
 *  STATIC VARIABLES
 **********************/

/**********************
 *      MACROS
 **********************/

/**********************
 *   GLOBAL FUNCTIONS
 **********************/

void lv_draw_init(void)
{
#if LV_USE_OS
    lv_thread_sync_init(&_draw_info.sync);
#endif
}

void lv_draw_deinit(void)
{
    lv_draw_unit_t * u = _draw_info.unit_head;
    while(u) {
        lv_draw_unit_t * cur_unit = u;
        u = u->next;

        if(cur_unit->delete_cb) cur_unit->delete_cb(cur_unit);
        lv_free(cur_unit);
    }
    _draw_info.unit_head = NULL;
#if LV_USE_OS
    lv_thread_sync_delete(&_draw_info.sync);
#endif
}

void * lv_draw_create_unit(size_t size)
{
    lv_draw_unit_t * new_unit = lv_malloc_zeroed(size);
    LV_ASSERT_MALLOC(new_unit);
    new_unit->next = _draw_info.unit_head;

    _draw_info.unit_head = new_unit;
    _draw_info.unit_cnt++;

    new_unit->idx = _draw_info.unit_cnt;

    return new_unit;
}

lv_draw_task_t * lv_draw_add_task(lv_layer_t * layer, const lv_area_t * coords, lv_draw_dsc_type_t type)
{
    LV_CHECK_ARG(layer != NULL, return NULL);
    LV_CHECK_ARG(coords != NULL, return NULL);

    LV_PROFILER_DRAW_BEGIN;
    size_t dsc_size = get_draw_dsc_size(type);
    LV_ASSERT_FORMAT_MSG(dsc_size > 0, "Draw task size is 0 for type %d", type);
    lv_draw_task_t * new_task = lv_malloc_zeroed(LV_ALIGN_UP(sizeof(lv_draw_task_t), 8) + dsc_size);
    LV_ASSERT_MALLOC(new_task);
    if(!new_task) {
        LV_PROFILER_DRAW_END;
        return NULL;
    }
    new_task->area = *coords;
    new_task->_real_area = *coords;
    new_task->target_layer = layer;
    new_task->clip_area = layer->_clip_area;
#if LV_DRAW_TRANSFORM_USE_MATRIX
    new_task->matrix = layer->matrix;
#endif
    new_task->opa = layer->opa;
    new_task->type = type;
    new_task->draw_dsc = (uint8_t *)new_task + LV_ALIGN_UP(sizeof(lv_draw_task_t), 8);
    new_task->state = LV_DRAW_TASK_STATE_WAITING;

    /*Find the tail*/
    if(layer->draw_task_head == NULL) {
        layer->draw_task_head = new_task;
    }
    else {
        lv_draw_task_t * tail = layer->draw_task_head;
        while(tail->next) tail = tail->next;

        tail->next = new_task;
    }
    LV_LOG_TRACE("Added task %p (type %d), layer (%p) layer head (%p)", (void *)new_task, new_task->type,
                 (void *) layer, (void *)layer->draw_task_head);

    LV_PROFILER_DRAW_END;
    return new_task;
}

void lv_draw_finalize_task_creation(lv_layer_t * layer, lv_draw_task_t * t)
{
    LV_LOG_TRACE("Finalize task %p (type %d)", (void *)t, t->type);
    LV_CHECK_ARG(layer != NULL, return);
    LV_CHECK_ARG(t != NULL, return);

    LV_PROFILER_DRAW_BEGIN;
    lv_draw_dsc_t * base_dsc = t->draw_dsc;
    base_dsc->layer = layer;
    base_dsc->type = t->type;
    lv_area_t * coords = get_dsc_coords(base_dsc);
    if(coords) {
        *coords = t->area;
    }

    lv_draw_global_info_t * info = &_draw_info;

    /*Send the draw events and dispatch only on the "main" draw_task
     *and not on the draw tasks added in the events.
     *Sending the draw events might cause recursive event sends and besides
     *dispatching might remove the "main" draw task while it's still being used in the events*/

    bool main_task = info->is_sending_event == false;
    if(main_task && base_dsc->obj && lv_obj_is_send_draw_dsc_events(base_dsc->obj)) {
        info->is_sending_event = true;
        send_draw_events(layer, t);
        info->is_sending_event = false;
    }

    route_task(t);

    if(t->preferred_draw_unit_id == LV_DRAW_UNIT_NONE) {
        LV_LOG_WARN("Draw task failed (%p, type %d): not taken by any unit", (void *)t, t->type);
        /* mark a non-taken layer task as BLOCKED so we don't try to release it
        * as one of its draw tasks might be in progress already */
        if(t->type == LV_DRAW_DSC_TYPE_LAYER) {
            t->state = LV_DRAW_TASK_STATE_BLOCKED;
        }
        else {
            /* Other tasks won't have anything depending on them so we can just mark them as FAILED*/
            t->state = LV_DRAW_TASK_STATE_FAILED;
        }
    }

    if(main_task) lv_draw_dispatch();
    LV_PROFILER_DRAW_END;
}

void lv_draw_wait_for_finish(void)
{
    LV_PROFILER_DRAW_BEGIN;
    lv_draw_unit_t * u = _draw_info.unit_head;
    while(u) {
        if(u->wait_for_finish_cb) {
            LV_PROFILER_DRAW_BEGIN_TAG("wait_for_finish_cb");
            LV_PROFILER_DRAW_BEGIN_TAG(u->name);
            u->wait_for_finish_cb(u);
            LV_PROFILER_DRAW_END_TAG(u->name);
            LV_PROFILER_DRAW_END_TAG("wait_for_finish_cb");
        }
        u = u->next;
    }
    LV_PROFILER_DRAW_END;
}

void lv_draw_dispatch(void)
{
    LV_PROFILER_DRAW_BEGIN;
    bool task_dispatched = false;
    lv_display_t * disp = lv_refr_get_disp_refreshing();
    if(disp != NULL) {
        lv_layer_t * layer = disp->layer_head;
        while(layer) {
            if(lv_draw_dispatch_layer(disp, layer))
                task_dispatched = true;
            layer = layer->next;
        }
    }
    if(!task_dispatched) {
        lv_draw_wait_for_finish();
        lv_draw_dispatch_request();
    }
    LV_PROFILER_DRAW_END;
}

bool lv_draw_dispatch_layer(lv_display_t * disp, lv_layer_t * layer)
{
    LV_UNUSED(disp);
    LV_CHECK_ARG(layer != NULL, return false);

    LV_PROFILER_DRAW_BEGIN;
    /*Remove the finished tasks first*/
    lv_draw_task_t * t_prev = NULL;
    lv_draw_task_t * t = layer->draw_task_head;
    lv_draw_task_t * t_next;
    bool remove_task = false;
    while(t) {
        t_next = t->next;
        if(t->state == LV_DRAW_TASK_STATE_FINISHED || t->state == LV_DRAW_TASK_STATE_FAILED) {
            if(t->state == LV_DRAW_TASK_STATE_FAILED) {
                LV_LOG_ERROR("draw task failed, type: %d", (int)t->type);
            }

            lv_draw_cleanup_task(t);
            remove_task = true;
            if(t_prev != NULL)
                t_prev->next = t_next;
            else
                layer->draw_task_head = t_next;
        }
        else {
            t_prev = t;
        }
        t = t_next;
    }

    bool task_dispatched = false;

    /*This layer is ready, enable blending its buffer*/
    if(layer->parent && layer->all_tasks_added && layer->draw_task_head == NULL) {
        /*Find a draw task with TYPE_LAYER in the layer where the src is this layer*/
        lv_draw_task_t * t_src = layer->parent->draw_task_head;
        while(t_src) {
            if(t_src->type == LV_DRAW_DSC_TYPE_LAYER && t_src->state == LV_DRAW_TASK_STATE_BLOCKED) {
                lv_draw_image_dsc_t * draw_dsc = t_src->draw_dsc;
                if(draw_dsc->src == layer) {
                    t_src->state = t_src->preferred_draw_unit_id == LV_DRAW_UNIT_NONE
                                   ? LV_DRAW_TASK_STATE_FAILED
                                   : LV_DRAW_TASK_STATE_WAITING;
                    lv_draw_dispatch_request();
                    break;
                }
            }
            t_src = t_src->next;
        }
    }
    /*Assign draw tasks to the draw_units*/
    else if(remove_task || layer->draw_task_head) {
        /*Find a draw unit which is not busy and can take at least one task*/
        /*Let all draw units to pick draw tasks*/
        lv_draw_unit_t * u = _draw_info.unit_head;
        while(u) {
            LV_PROFILER_DRAW_BEGIN_TAG("dispatch_cb");
            LV_PROFILER_DRAW_BEGIN_TAG(u->name);
            int32_t taken_cnt = u->dispatch_cb(u, layer);
            LV_PROFILER_DRAW_END_TAG(u->name);
            LV_PROFILER_DRAW_END_TAG("dispatch_cb");
            if(taken_cnt != LV_DRAW_UNIT_IDLE) task_dispatched = true;
            u = u->next;
        }
    }

    LV_PROFILER_DRAW_END;
    return task_dispatched;
}

void lv_draw_dispatch_wait_for_request(void)
{
    LV_PROFILER_DRAW_BEGIN;
#if LV_USE_OS
    lv_thread_sync_wait(&_draw_info.sync);
#else
    while(!_draw_info.dispatch_req);
    _draw_info.dispatch_req = 0;
#endif
    LV_PROFILER_DRAW_END;
}

void lv_draw_dispatch_request(void)
{
    LV_PROFILER_DRAW_BEGIN;
#if LV_USE_OS
    lv_thread_sync_signal(&_draw_info.sync);
#else
    _draw_info.dispatch_req = 1;
#endif
    LV_PROFILER_DRAW_END;
}

uint32_t lv_draw_get_unit_count(void)
{
    return _draw_info.unit_cnt;
}

lv_draw_task_t * lv_draw_get_available_task(lv_layer_t * layer, lv_draw_task_t * t_prev, uint8_t draw_unit_id)
{
    LV_CHECK_ARG(layer != NULL, return NULL);

    if(_draw_info.unit_cnt == 1) {
        return get_first_available_task(layer);
    }
    else {
        return lv_draw_get_next_available_task(layer, t_prev, draw_unit_id);
    }
}

void lv_draw_dsc_submit(lv_draw_dsc_t * dsc, lv_draw_dsc_type_t type, lv_layer_t * layer, const lv_area_t * coords)
{
    LV_ASSERT(dsc != NULL);
    LV_ASSERT(layer != NULL);
    LV_ASSERT(coords != NULL);
    dsc->type = type;
    dsc->layer = layer;
    const lv_area_t clip = layer->_clip_area;

    lv_area_t * dsc_coords = get_dsc_coords(dsc);
    if(dsc_coords) {
        *dsc_coords = *coords;
    }

    bool send_events = !_draw_info.is_sending_event && dsc->obj && lv_obj_is_send_draw_dsc_events(dsc->obj);
    if(send_events) {
        _draw_info.is_sending_event = true;
        lv_result_t res = lv_obj_send_event(dsc->obj, LV_EVENT_DRAW_DSC_BEGIN, dsc);
        _draw_info.is_sending_event = false;
        if(res != LV_RESULT_OK) {
            /* object deleted during event*/
            return;
        }
    }

    const lv_area_t * draw_coords = coords;
    if(dsc_coords) {
        apply_coords_change(dsc, coords, dsc_coords);
        draw_coords = dsc_coords;
    }

    lv_draw_unit_t * main = _draw_info.unit_head;
    if(!main) {
        LV_LOG_ERROR("No draw unit registered");
        return;
    }

    /* we try to render with the main draw unit*/
    if(unit_can_draw(main, layer, dsc)) {
        unit_draw(main, layer, &clip, dsc, draw_coords);
    }
    else if(main->fallback && unit_can_draw(main->fallback, layer, dsc)) {
        /* if we can't, check with its fallback */

        /* before sending the task to the fallback, ensure the pixels have been actually
         * written in case the main draw unit queues instead of drawing immediately */
        if(main->wait_for_finish_cb) {
            LV_PROFILER_DRAW_BEGIN_TAG("wait_for_finish_cb");
            LV_PROFILER_DRAW_BEGIN_TAG(main->name);
            main->wait_for_finish_cb(main);
            LV_PROFILER_DRAW_END_TAG(main->name);
            LV_PROFILER_DRAW_END_TAG("wait_for_finish_cb");
        }
        unit_draw(main->fallback, layer, &clip, dsc, draw_coords);
    }
    else {
        LV_LOG_WARN("Draw dropped (type %d): no draw unit can draw it", (int)type);
    }

    if(send_events) {
        _draw_info.is_sending_event = true;
        lv_obj_send_event(dsc->obj, LV_EVENT_DRAW_DSC_END, dsc);
        _draw_info.is_sending_event = false;
    }
}

lv_draw_task_t * lv_draw_get_next_available_task(lv_layer_t * layer, lv_draw_task_t * t_prev, uint8_t draw_unit_id)
{
    LV_CHECK_ARG(layer != NULL, return NULL);

    LV_PROFILER_DRAW_BEGIN;

    /*If the first task covers the whole layer, there cannot be independent areas.*/
    if(layer->draw_task_head) {
        lv_draw_task_t * t = layer->draw_task_head;
        if(t->state != LV_DRAW_TASK_STATE_WAITING &&
           t->area.x1 <= layer->buf_area.x1 && t->area.x2 >= layer->buf_area.x2 &&
           t->area.y1 <= layer->buf_area.y1 && t->area.y2 >= layer->buf_area.y2) {
            LV_PROFILER_DRAW_END;
            return NULL;
        }
    }

    lv_draw_task_t * t = t_prev ? t_prev->next : layer->draw_task_head;
    while(t) {
        /*Find a draw task for this draw unit which is waiting and independent?*/
        if((t->preferred_draw_unit_id == draw_unit_id || t->preferred_draw_unit_id == LV_DRAW_UNIT_NONE) &&
           t->state == LV_DRAW_TASK_STATE_WAITING &&
           is_independent(layer, t, draw_unit_id)) {
            LV_PROFILER_DRAW_END;
            return t;
        }

        t = t->next;
    }

    LV_PROFILER_DRAW_END;
    return NULL;
}

uint32_t lv_draw_get_dependent_count(lv_draw_task_t * t_check)
{
    if(t_check == NULL) return 0;
    if(t_check->next == NULL) return 0;

    LV_PROFILER_DRAW_BEGIN;
    uint32_t cnt = 0;

    lv_draw_task_t * t = t_check->next;
    while(t) {
        if((t->state == LV_DRAW_TASK_STATE_WAITING || t->state == LV_DRAW_TASK_STATE_BLOCKED) &&
           lv_area_is_on(&t_check->area, &t->area)) {
            cnt++;
        }

        t = t->next;
    }
    LV_PROFILER_DRAW_END;
    return cnt;
}

void lv_draw_unit_send_event(const char * name, lv_event_code_t code, void * param)
{
    LV_PROFILER_DRAW_BEGIN;

    lv_event_t event = { 0 };
    event.code = code;
    event.param = param;
    lv_draw_unit_t * u = _draw_info.unit_head;
    while(u) {
        if(u->event_cb && (!name || lv_strcmp(name, u->name) == 0)) {
            event.current_target = event.original_target = u;
            LV_PROFILER_DRAW_BEGIN_TAG("event_cb");
            LV_PROFILER_DRAW_BEGIN_TAG(u->name);
            u->event_cb(&event);
            LV_PROFILER_DRAW_END_TAG(u->name);
            LV_PROFILER_DRAW_END_TAG("event_cb");
        }
        u = u->next;
    }

    LV_PROFILER_DRAW_END;
}

void lv_draw_unit_draw_task(lv_draw_unit_t * draw_unit, lv_draw_task_t * t)
{
    LV_ASSERT(draw_unit != NULL);
    LV_ASSERT(t != NULL);

    const lv_draw_unit_draw_cbs_t * cbs = draw_unit->draw_cbs;
    LV_ASSERT(cbs != NULL);

    lv_layer_t * layer = t->target_layer;
    const lv_area_t * clip_area = &t->clip_area;
    const lv_area_t * coords = &t->area;

    switch(t->type) {
        case LV_DRAW_DSC_TYPE_NONE:
            break;
        case LV_DRAW_DSC_TYPE_FILL:
            if(cbs->draw_fill_cb) cbs->draw_fill_cb(draw_unit, layer, clip_area, t->draw_dsc, coords);
            break;
        case LV_DRAW_DSC_TYPE_BORDER:
            if(cbs->draw_border_cb) cbs->draw_border_cb(draw_unit, layer, clip_area, t->draw_dsc, coords);
            break;
        case LV_DRAW_DSC_TYPE_BOX_SHADOW:
            if(cbs->draw_box_shadow_cb) cbs->draw_box_shadow_cb(draw_unit, layer, clip_area, t->draw_dsc, coords);
            break;
        case LV_DRAW_DSC_TYPE_LETTER:
            if(cbs->draw_letter_cb) cbs->draw_letter_cb(draw_unit, layer, clip_area, t->draw_dsc, coords);
            break;
        case LV_DRAW_DSC_TYPE_LABEL:
            if(cbs->draw_label_cb) cbs->draw_label_cb(draw_unit, layer, clip_area, t->draw_dsc, coords);
            break;
        case LV_DRAW_DSC_TYPE_IMAGE:
            if(cbs->draw_image_cb) cbs->draw_image_cb(draw_unit, layer, clip_area, t->draw_dsc, coords);
            break;
        case LV_DRAW_DSC_TYPE_LAYER:
            if(cbs->draw_layer_cb) cbs->draw_layer_cb(draw_unit, layer, clip_area, t->draw_dsc, coords);
            break;
        case LV_DRAW_DSC_TYPE_LINE:
            if(cbs->draw_line_cb) cbs->draw_line_cb(draw_unit, layer, clip_area, t->draw_dsc);
            break;
        case LV_DRAW_DSC_TYPE_ARC:
            if(cbs->draw_arc_cb) cbs->draw_arc_cb(draw_unit, layer, clip_area, t->draw_dsc, coords);
            break;
        case LV_DRAW_DSC_TYPE_TRIANGLE:
            if(cbs->draw_triangle_cb) cbs->draw_triangle_cb(draw_unit, layer, clip_area, t->draw_dsc);
            break;
        case LV_DRAW_DSC_TYPE_MASK_RECTANGLE:
            if(cbs->draw_mask_rect_cb) cbs->draw_mask_rect_cb(draw_unit, layer, clip_area, t->draw_dsc);
            break;
        case LV_DRAW_DSC_TYPE_BLUR:
            if(cbs->draw_blur_cb) cbs->draw_blur_cb(draw_unit, layer, clip_area, t->draw_dsc, coords);
            break;
#if LV_USE_VECTOR_GRAPHIC
        case LV_DRAW_DSC_TYPE_VECTOR:
            if(cbs->draw_vector_cb) cbs->draw_vector_cb(draw_unit, layer, clip_area, t->draw_dsc);
            break;
#endif
#if LV_USE_3DTEXTURE
        case LV_DRAW_DSC_TYPE_3D:
            if(cbs->draw_3d_cb) cbs->draw_3d_cb(draw_unit, layer, clip_area, t->draw_dsc, coords);
            break;
#endif
    }
}

void lv_layer_init(lv_layer_t * layer)
{
    LV_CHECK_ARG(layer != NULL, return);
    lv_memzero(layer, sizeof(lv_layer_t));
    lv_layer_reset(layer);
}

void lv_layer_reset(lv_layer_t * layer)
{
    LV_CHECK_ARG(layer != NULL, return);
#if LV_DRAW_TRANSFORM_USE_MATRIX
    lv_matrix_identity(&layer->matrix);
#endif
    layer->opa = LV_OPA_COVER;
    layer->recolor = lv_color32_make(0, 0, 0, 0);
    layer->all_tasks_added = false;
}

lv_layer_t * lv_draw_layer_create(lv_layer_t * parent_layer, lv_color_format_t color_format, const lv_area_t * area)
{
    LV_CHECK_ARG(area != NULL, return NULL);

    LV_PROFILER_DRAW_BEGIN;
    lv_layer_t * new_layer = lv_malloc_zeroed(sizeof(lv_layer_t));
    LV_ASSERT_MALLOC(new_layer);
    if(new_layer == NULL) {
        LV_PROFILER_DRAW_END;
        return NULL;
    }

    lv_result_t res = lv_draw_layer_init(new_layer, parent_layer, color_format, area);
    if(res != LV_RESULT_OK) {
        lv_free(new_layer);
        LV_PROFILER_DRAW_END;
        return NULL;
    }

    /*Inherits transparency from parent*/
    if(parent_layer) {
        new_layer->opa = parent_layer->opa;
        new_layer->recolor = parent_layer->recolor;
    }

    LV_PROFILER_DRAW_END;
    return new_layer;
}

lv_result_t lv_draw_layer_init(lv_layer_t * layer, lv_layer_t * parent_layer, lv_color_format_t color_format,
                               const lv_area_t * area)
{
    LV_CHECK_ARG(layer != NULL, return LV_RESULT_INVALID);
    LV_CHECK_ARG(area != NULL, return LV_RESULT_INVALID);

    LV_PROFILER_DRAW_BEGIN;
    int32_t w = lv_area_get_width(area);
    int32_t h = lv_area_get_height(area);
    const uint32_t layer_size_byte = h * lv_draw_buf_width_to_stride(w, color_format);

#if LV_DRAW_LAYER_MAX_MEMORY > 0
    /* Do not allocate the layer if the sum of allocated layer sizes
     * would exceed `LV_DRAW_LAYER_MAX_MEMORY` */
    if((_draw_info.used_memory_for_layers + layer_size_byte) > LV_DRAW_LAYER_MAX_MEMORY) {
        LV_LOG_WARN("LV_DRAW_LAYER_MAX_MEMORY was reached when allocating the layer.");
        LV_PROFILER_DRAW_END;
        return LV_RESULT_INVALID;
    }
#endif

    lv_draw_buf_t * draw_buf = lv_draw_buf_create(w, h, color_format, LV_STRIDE_AUTO);
    if(draw_buf == NULL) {
        LV_LOG_WARN("Allocating the layer buffer failed");
        LV_PROFILER_DRAW_END;
        return LV_RESULT_INVALID;
    }

    if(lv_color_format_has_alpha(color_format)) {
        lv_draw_buf_clear(draw_buf, NULL);
    }

    lv_draw_layer_init_with_buf(layer, parent_layer, draw_buf, color_format, area);
    layer->buffer_owned = true;

    _draw_info.used_memory_for_layers += layer_size_byte;
    LV_LOG_INFO("Layer memory used: %" LV_PRIu32 " kB", get_layer_size_kb(_draw_info.used_memory_for_layers));

    LV_PROFILER_DRAW_END;
    return LV_RESULT_OK;
}

void lv_draw_layer_init_with_buf(lv_layer_t * layer, lv_layer_t * parent_layer, lv_draw_buf_t * draw_buf,
                                 lv_color_format_t color_format, const lv_area_t * area)
{
    LV_CHECK_ARG(layer != NULL, return);
    LV_CHECK_ARG(area != NULL, return);

    lv_layer_init(layer);
    lv_display_t * disp = parent_layer ? parent_layer->display : lv_refr_get_disp_refreshing();

    layer->parent = parent_layer;
    layer->_clip_area = *area;
    layer->buf_area = *area;
    layer->phy_clip_area = *area;
    layer->color_format = color_format;
    layer->display = disp;
    layer->draw_buf = draw_buf;
    layer->buffer_owned = false;

    lv_draw_unit_send_event(NULL, LV_EVENT_CHILD_CREATED, layer);

    if(disp->layer_head) {
        lv_layer_t * tail = disp->layer_head;
        while(tail->next) tail = tail->next;
        tail->next = layer;
    }
    else {
        disp->layer_head = layer;
    }
}

void * lv_draw_layer_alloc_buf(lv_layer_t * layer)
{
    LV_CHECK_ARG(layer != NULL, return NULL);

    /*The buffer is allocated when the layer is created*/
    if(layer->draw_buf == NULL) return NULL;
    return layer->draw_buf->data;
}

void * lv_draw_layer_go_to_xy(lv_layer_t * layer, int32_t x, int32_t y)
{
    LV_CHECK_ARG(layer != NULL, return NULL);

    return lv_draw_buf_goto_xy(layer->draw_buf, x, y);
}

lv_draw_dsc_type_t lv_draw_task_get_type(const lv_draw_task_t * t)
{
    LV_CHECK_ARG(t != NULL, return LV_DRAW_DSC_TYPE_NONE);

    return t->type;
}

void * lv_draw_task_get_draw_dsc(const lv_draw_task_t * t)
{
    LV_CHECK_ARG(t != NULL, return NULL);

    return t->draw_dsc;
}

void lv_draw_task_get_area(const lv_draw_task_t * t, lv_area_t * area)
{
    LV_CHECK_ARG(t != NULL, return);
    LV_CHECK_ARG(area != NULL, return);

    *area = t->area;
}

lv_draw_dsc_type_t lv_draw_dsc_get_type(const lv_draw_dsc_t * dsc)
{
    LV_CHECK_ARG(dsc != NULL, return LV_DRAW_DSC_TYPE_NONE);

    return dsc->type;
}


lv_layer_t * lv_draw_layer_create_drop_shadow(lv_layer_t * parent_layer, const lv_draw_dsc_t * base,
                                              const lv_area_t * area)
{
    LV_CHECK_ARG(parent_layer != NULL, return NULL);
    LV_CHECK_ARG(base != NULL, return NULL);
    LV_CHECK_ARG(area != NULL, return NULL);

    lv_area_t drop_shadow_area = *area;
    int32_t blur_radius = base->drop_shadow_blur_radius;

    /* x2 to have some extra space for cleaner blurring */
    lv_area_increase(&drop_shadow_area, blur_radius * 2, blur_radius * 2);

    lv_layer_t * ds_layer = lv_draw_layer_create(parent_layer, LV_COLOR_FORMAT_A8, &drop_shadow_area);
    if(ds_layer == NULL) {
        LV_LOG_WARN("Failed to create a layer for the drop shadow");
    }
    return ds_layer;
}

void lv_draw_layer_finish_drop_shadow(lv_layer_t * drop_shadow_layer, const lv_draw_dsc_t * base)
{
    LV_CHECK_ARG(drop_shadow_layer != NULL, return);
    LV_CHECK_ARG(base != NULL, return);

    lv_area_t drop_shadow_area = drop_shadow_layer->buf_area;
    lv_draw_blur_dsc_t blur_dsc;
    lv_draw_blur_dsc_init(&blur_dsc);
    blur_dsc.blur_radius = base->drop_shadow_blur_radius;
    blur_dsc.quality = base->drop_shadow_quality;
    /* Forward the shadow color so backends that bake the recolor into the
     * blur pass (e.g. NanoVG, where the subsequent layer composite cannot
     * easily apply recolor to a pre-existing FBO image) can pick it up. */
    blur_dsc.base.drop_shadow_color = base->drop_shadow_color;
    blur_dsc.base.drop_shadow_opa   = base->drop_shadow_opa;
    lv_draw_blur(drop_shadow_layer, &blur_dsc, &drop_shadow_layer->buf_area);

    lv_area_move(&drop_shadow_area, base->drop_shadow_ofs_x, base->drop_shadow_ofs_y);

    lv_draw_image_dsc_t layer_draw_dsc;
    lv_draw_image_dsc_init(&layer_draw_dsc);
    layer_draw_dsc.src = drop_shadow_layer;
    layer_draw_dsc.recolor = base->drop_shadow_color;
    layer_draw_dsc.opa = base->drop_shadow_opa;
    lv_draw_layer(drop_shadow_layer->parent, &layer_draw_dsc, &drop_shadow_area);
}

void lv_draw_layer_deinit(lv_layer_t * layer)
{
    if(!layer) {
        return;
    }

    lv_draw_task_t * t = layer->draw_task_head;
    while(t) {
        if(t->state == LV_DRAW_TASK_STATE_IN_PROGRESS) {
            LV_LOG_WARN("Deiniting a layer with a task in progress, waiting for the draw units");
            lv_draw_wait_for_finish();
            break;
        }
        t = t->next;
    }

    t = layer->draw_task_head;
    while(t) {
        lv_draw_task_t * next = t->next;
        lv_draw_cleanup_task(t);
        t = next;
    }
    layer->draw_task_head = NULL;

    if(layer->display) {
        lv_layer_t * l = layer->display->layer_head;
        while(l) {
            if(l->next == layer) {
                l->next = layer->next;
                break;
            }
            l = l->next;
        }
    }

    lv_draw_unit_send_event(NULL, LV_EVENT_CHILD_DELETED, layer);

    lv_draw_layer_dealloc_buf(layer);
}

void lv_draw_layer_delete(lv_layer_t * layer)
{
    if(!layer) {
        return;
    }
    lv_draw_layer_deinit(layer);
    lv_free(layer);
}

void lv_draw_layer_dealloc_buf(lv_layer_t * layer)
{
    LV_CHECK_ARG(layer != NULL, return);
    if(layer->draw_buf == NULL || !layer->buffer_owned) return;

    /* Ensure no one is using this buffer */
    lv_draw_wait_for_finish();

    uint32_t layer_size_byte = lv_area_get_height(&layer->buf_area) * layer->draw_buf->header.stride;
    if(_draw_info.used_memory_for_layers >= layer_size_byte) {
        _draw_info.used_memory_for_layers -= layer_size_byte;
    }
    else {
        _draw_info.used_memory_for_layers = 0;
        LV_LOG_WARN("More layers were freed than allocated");
    }
    LV_LOG_INFO("Layer memory used: %" LV_PRIu32 " kB", get_layer_size_kb(_draw_info.used_memory_for_layers));

    lv_draw_buf_destroy(layer->draw_buf);
    layer->draw_buf = NULL;
    layer->buffer_owned = false;
}

/**********************
 *   STATIC FUNCTIONS
 **********************/

/**
 * Check if there are older draw task overlapping the area of `t_check`
 * @param layer         the draw ctx to search in
 * @param t_check       check this task if it overlaps with the older ones
 * @param draw_unit_id  draw unit ID for which the independence check is called
 * @return              true: `t_check` is not overlapping with older tasks so it's independent
 */
static bool is_independent(lv_layer_t * layer, lv_draw_task_t * t_check, uint8_t draw_unit_id)
{
    LV_PROFILER_DRAW_BEGIN;
    lv_draw_task_t * t = layer->draw_task_head;

    /*If t_check is outside of the older tasks then it's independent*/
    while(t && t != t_check) {
        /*It's independent of finished draw tasks, and queued draw tasks of the same draw unit,
         *so no need to check it*/
        if(t->state == LV_DRAW_TASK_STATE_FINISHED ||
           (t->state == LV_DRAW_TASK_STATE_QUEUED && t->preferred_draw_unit_id == draw_unit_id)) {
            t = t->next;
            continue;
        }

        lv_area_t a;
        if(lv_area_intersect(&a, &t->_real_area, &t_check->_real_area)) {
            LV_PROFILER_DRAW_END;
            return false;
        }
        t = t->next;
    }
    LV_PROFILER_DRAW_END;

    return true;
}

/**
 * Send the draw events of a new draw task
 * @param layer     the layer of the draw task
 * @param t         the new draw task
 */
static void send_draw_events(lv_layer_t * layer, lv_draw_task_t * t)
{
    lv_draw_dsc_t * base_dsc = t->draw_dsc;

    /*Remove the task while sending LV_EVENT_DRAW_DSC_BEGIN, so the tasks added in the event go before it*/
    lv_draw_task_t * prev = NULL;
    lv_draw_task_t * cur = layer->draw_task_head;
    while(cur && cur != t) {
        prev = cur;
        cur = cur->next;
    }
    LV_ASSERT_NULL(cur);

    if(prev) prev->next = NULL;
    else layer->draw_task_head = NULL;

    lv_obj_send_event(base_dsc->obj, LV_EVENT_DRAW_DSC_BEGIN, base_dsc);

    /* The event might have changed the coordinates of the descriptor
     * so make sure the draw task is in sync
     * TODO: this can be removed when draw tasks are removed from dispatching */
    apply_task_coords_change(t);

    /*Put the task back at the end*/
    if(layer->draw_task_head == NULL) {
        layer->draw_task_head = t;
    }
    else {
        lv_draw_task_t * tail = layer->draw_task_head;
        while(tail->next) tail = tail->next;
        tail->next = t;
    }

    lv_obj_send_event(base_dsc->obj, LV_EVENT_DRAW_DSC_END, base_dsc);
}

/**
 * Keep the image area in line with the coords when they're changed (e.g. in `LV_EVENT_DRAW_DSC_BEGIN`):
 * if it was the same as the old coords, it becomes the new coords.
 */
static void apply_coords_change(lv_draw_dsc_t * dsc, const lv_area_t * old_coords, const lv_area_t * new_coords)
{
    if(lv_area_is_equal(old_coords, new_coords)) return;

    if(dsc->type == LV_DRAW_DSC_TYPE_IMAGE || dsc->type == LV_DRAW_DSC_TYPE_LAYER) {
        lv_draw_image_dsc_t * image_dsc = (lv_draw_image_dsc_t *)dsc;
        if(lv_area_is_equal(&image_dsc->image_area, old_coords)) {
            image_dsc->image_area = *new_coords;
        }
    }
}

static void apply_task_coords_change(lv_draw_task_t * t)
{
    LV_ASSERT(t != NULL);
    const lv_area_t * old_coords = &t->area;
    const lv_area_t * coords = get_dsc_coords(t->draw_dsc);
    if(coords == NULL || lv_area_is_equal(coords, old_coords)) return;

    apply_coords_change(t->draw_dsc, old_coords, coords);

    if(t->type == LV_DRAW_DSC_TYPE_IMAGE || t->type == LV_DRAW_DSC_TYPE_LAYER) {
        /*The transformed area depends on the size, so compute it again*/
        lv_draw_image_get_transformed_area(&t->_real_area, t->draw_dsc, coords);
        t->area = *coords;
        return;
    }

    /* move _real_area by the same delta as coords */
    t->_real_area.x1 += coords->x1 - old_coords->x1;
    t->_real_area.y1 += coords->y1 - old_coords->y1;
    t->_real_area.x2 += coords->x2 - old_coords->x2;
    t->_real_area.y2 += coords->y2 - old_coords->y2;
    t->area = *coords;
}

/**
 * Get the area of a draw descriptor, for the types that are drawn to an area.
 * @param dsc       the draw descriptor, with its `type` set
 * @return          the `coords` of the draw descriptor, or NULL if its geometry is in other fields (e.g. lines)
 */
static lv_area_t * get_dsc_coords(lv_draw_dsc_t * dsc)
{
    LV_ASSERT(dsc != NULL);
    switch(dsc->type) {
        case LV_DRAW_DSC_TYPE_FILL:
            return &((lv_draw_fill_dsc_t *)dsc)->coords;
        case LV_DRAW_DSC_TYPE_BORDER:
            return &((lv_draw_border_dsc_t *)dsc)->coords;
        case LV_DRAW_DSC_TYPE_BOX_SHADOW:
            return &((lv_draw_box_shadow_dsc_t *)dsc)->coords;
        case LV_DRAW_DSC_TYPE_LETTER:
            return &((lv_draw_letter_dsc_t *)dsc)->coords;
        case LV_DRAW_DSC_TYPE_LABEL:
            return &((lv_draw_label_dsc_t *)dsc)->coords;
        case LV_DRAW_DSC_TYPE_IMAGE:
        case LV_DRAW_DSC_TYPE_LAYER:
            return &((lv_draw_image_dsc_t *)dsc)->coords;
        case LV_DRAW_DSC_TYPE_BLUR:
            return &((lv_draw_blur_dsc_t *)dsc)->coords;
#if LV_USE_3DTEXTURE
        case LV_DRAW_DSC_TYPE_3D:
            return &((lv_draw_3d_dsc_t *)dsc)->coords;
#endif
        case LV_DRAW_DSC_TYPE_NONE:
        case LV_DRAW_DSC_TYPE_LINE:
        case LV_DRAW_DSC_TYPE_ARC:
        case LV_DRAW_DSC_TYPE_TRIANGLE:
        case LV_DRAW_DSC_TYPE_MASK_RECTANGLE:
#if LV_USE_VECTOR_GRAPHIC
        case LV_DRAW_DSC_TYPE_VECTOR:
#endif
            return NULL;
    }
    return NULL;
}

/**
 * Get the size of the draw descriptor of a draw task
 * @param type      type of the draw task
 * @return          size of the draw descriptor in bytes
 */
static inline size_t get_draw_dsc_size(lv_draw_dsc_type_t type)
{
    switch(type) {
        case LV_DRAW_DSC_TYPE_NONE:
            return 0;
        case LV_DRAW_DSC_TYPE_FILL:
            return sizeof(lv_draw_fill_dsc_t);
        case LV_DRAW_DSC_TYPE_BORDER:
            return sizeof(lv_draw_border_dsc_t);
        case LV_DRAW_DSC_TYPE_BOX_SHADOW:
            return sizeof(lv_draw_box_shadow_dsc_t);
        case LV_DRAW_DSC_TYPE_LETTER:
            return sizeof(lv_draw_letter_dsc_t);
        case LV_DRAW_DSC_TYPE_LABEL:
            return sizeof(lv_draw_label_dsc_t);
        case LV_DRAW_DSC_TYPE_IMAGE:
            return sizeof(lv_draw_image_dsc_t);
        case LV_DRAW_DSC_TYPE_LAYER:
            return sizeof(lv_draw_image_dsc_t);
        case LV_DRAW_DSC_TYPE_LINE:
            return sizeof(lv_draw_line_dsc_t);
        case LV_DRAW_DSC_TYPE_ARC:
            return sizeof(lv_draw_arc_dsc_t);
        case LV_DRAW_DSC_TYPE_TRIANGLE:
            return sizeof(lv_draw_triangle_dsc_t);
        case LV_DRAW_DSC_TYPE_BLUR:
            return sizeof(lv_draw_blur_dsc_t);
        case LV_DRAW_DSC_TYPE_MASK_RECTANGLE:
            return sizeof(lv_draw_mask_rect_dsc_t);

#if LV_USE_VECTOR_GRAPHIC
        case LV_DRAW_DSC_TYPE_VECTOR:
            return sizeof(lv_draw_vector_dsc_t);
#endif
#if LV_USE_3DTEXTURE
        case LV_DRAW_DSC_TYPE_3D:
            return sizeof(lv_draw_3d_dsc_t);
#endif
            /* Note that default is not added here because when adding new draw task type,
             * if forget to add case, the compiler will automatically report a warning.
             */
    }

    return 0;
}

void lv_draw_cleanup_task(lv_draw_task_t * t)
{
    LV_PROFILER_DRAW_BEGIN;
    LV_LOG_TRACE("Cleanup task %p (type %d)", (void *)t, t->type);

    LV_ASSERT_FORMAT_MSG(t->state != LV_DRAW_TASK_STATE_IN_PROGRESS, "task %p (type %d) is still used by a draw unit",
                         (void *)t, t->type);
    if(t->type == LV_DRAW_DSC_TYPE_LINE) {
        lv_draw_line_dsc_t * draw_line_dsc = t->draw_dsc;
        if(draw_line_dsc->points) {
            lv_free(draw_line_dsc->points);
            draw_line_dsc->points = NULL;
        }
    }
    /*If it was layer drawing free the layer too*/
    else if(t->type == LV_DRAW_DSC_TYPE_LAYER) {
        lv_draw_image_dsc_t * draw_image_dsc = t->draw_dsc;
        lv_layer_t * layer_drawn = (lv_layer_t *)draw_image_dsc->src;
        lv_draw_layer_delete(layer_drawn);
    }
    lv_draw_label_dsc_t * draw_label_dsc = t->type == LV_DRAW_DSC_TYPE_LABEL ? t->draw_dsc : NULL;
    if(draw_label_dsc && draw_label_dsc->text_local) {
        lv_free((void *)draw_label_dsc->text);
        draw_label_dsc->text = NULL;
    }

    lv_free(t);
    LV_PROFILER_DRAW_END;
}

static lv_draw_task_t * get_first_available_task(lv_layer_t * layer)
{
    LV_PROFILER_DRAW_BEGIN;
    /* If there is only 1 draw unit the task can be consumed linearly as
     * they are added in the correct order. However, it can happen that
     * there is a `LV_DRAW_DSC_TYPE_LAYER` which can be blended only when
     * all its tasks are ready. As other areas might be on top of that
     * layer-to-blend don't skip it. Instead stop there, so that the
     * draw tasks of that layer can be consumed and can be finished.
     * After that this layer-to-blenf will have `LV_DRAW_TASK_STATE_WAITING`
     * so it can be blended normally.*/
    lv_draw_task_t * t = layer->draw_task_head;
    while(t) {
        /*Not waiting to be rendered, leave this layer while the first task is ready (i.e. not blocked)*/
        if(t->state != LV_DRAW_TASK_STATE_WAITING) {
            t = NULL;
            break;
        }
        /*Waiting to be rendered, use it*/
        else {
            break;
        }
        t = t->next;
    }

    LV_PROFILER_DRAW_END;
    return t;
}

/**
 * Give the task to the default draw unit, or to its fallback if the default can't draw it.
 */
static void route_task(lv_draw_task_t * t)
{
    t->preferred_draw_unit_id = LV_DRAW_UNIT_NONE;

    lv_draw_unit_t * main_unit = _draw_info.unit_head;
    if(main_unit == NULL || unit_takes_task(main_unit, t)) return;

    lv_draw_unit_t * fallback = main_unit->fallback;
    if(fallback == NULL) return;

    unit_takes_task(fallback, t);
}

static bool unit_takes_task(lv_draw_unit_t * draw_unit, lv_draw_task_t * t)
{
    bool can_draw = unit_can_draw(draw_unit, t->target_layer, t->draw_dsc);

    if(can_draw) t->preferred_draw_unit_id = draw_unit->id;
    return can_draw;
}

static bool unit_can_draw(lv_draw_unit_t * draw_unit, lv_layer_t * layer, lv_draw_dsc_t * dsc)
{
    LV_PROFILER_DRAW_BEGIN_TAG("can_draw");
    LV_PROFILER_DRAW_BEGIN_TAG(draw_unit->name);
    bool can_draw = unit_can_draw_type(draw_unit, layer, dsc);
    LV_PROFILER_DRAW_END_TAG(draw_unit->name);
    LV_PROFILER_DRAW_END_TAG("can_draw");
    return can_draw;
}

static bool unit_can_draw_type(lv_draw_unit_t * draw_unit, lv_layer_t * layer, lv_draw_dsc_t * dsc)
{
    const lv_draw_unit_draw_cbs_t * cbs = draw_unit->draw_cbs;
    if(cbs == NULL) return false;

    switch(dsc->type) {
        case LV_DRAW_DSC_TYPE_NONE:
            return false;
        case LV_DRAW_DSC_TYPE_FILL:
            if(cbs->can_draw_fill_cb) return cbs->can_draw_fill_cb(draw_unit, layer, (lv_draw_fill_dsc_t *)dsc);
            return cbs->draw_fill_cb != NULL;
        case LV_DRAW_DSC_TYPE_BORDER:
            if(cbs->can_draw_border_cb) return cbs->can_draw_border_cb(draw_unit, layer, (lv_draw_border_dsc_t *)dsc);
            return cbs->draw_border_cb != NULL;
        case LV_DRAW_DSC_TYPE_BOX_SHADOW:
            if(cbs->can_draw_box_shadow_cb) return cbs->can_draw_box_shadow_cb(draw_unit, layer, (lv_draw_box_shadow_dsc_t *)dsc);
            return cbs->draw_box_shadow_cb != NULL;
        case LV_DRAW_DSC_TYPE_LETTER:
            if(cbs->can_draw_letter_cb) return cbs->can_draw_letter_cb(draw_unit, layer, (lv_draw_letter_dsc_t *)dsc);
            return cbs->draw_letter_cb != NULL;
        case LV_DRAW_DSC_TYPE_LABEL:
            if(cbs->can_draw_label_cb) return cbs->can_draw_label_cb(draw_unit, layer, (lv_draw_label_dsc_t *)dsc);
            return cbs->draw_label_cb != NULL;
        case LV_DRAW_DSC_TYPE_IMAGE:
            if(cbs->can_draw_image_cb) return cbs->can_draw_image_cb(draw_unit, layer, (lv_draw_image_dsc_t *)dsc);
            return cbs->draw_image_cb != NULL;
        case LV_DRAW_DSC_TYPE_LAYER:
            if(cbs->can_draw_layer_cb) return cbs->can_draw_layer_cb(draw_unit, layer, (lv_draw_image_dsc_t *)dsc);
            return cbs->draw_layer_cb != NULL;
        case LV_DRAW_DSC_TYPE_LINE:
            if(cbs->can_draw_line_cb) return cbs->can_draw_line_cb(draw_unit, layer, (lv_draw_line_dsc_t *)dsc);
            return cbs->draw_line_cb != NULL;
        case LV_DRAW_DSC_TYPE_ARC:
            if(cbs->can_draw_arc_cb) return cbs->can_draw_arc_cb(draw_unit, layer, (lv_draw_arc_dsc_t *)dsc);
            return cbs->draw_arc_cb != NULL;
        case LV_DRAW_DSC_TYPE_TRIANGLE:
            if(cbs->can_draw_triangle_cb) return cbs->can_draw_triangle_cb(draw_unit, layer, (lv_draw_triangle_dsc_t *)dsc);
            return cbs->draw_triangle_cb != NULL;
        case LV_DRAW_DSC_TYPE_MASK_RECTANGLE:
            if(cbs->can_draw_mask_rect_cb) return cbs->can_draw_mask_rect_cb(draw_unit, layer, (lv_draw_mask_rect_dsc_t *)dsc);
            return cbs->draw_mask_rect_cb != NULL;
        case LV_DRAW_DSC_TYPE_BLUR:
            if(cbs->can_draw_blur_cb) return cbs->can_draw_blur_cb(draw_unit, layer, (lv_draw_blur_dsc_t *)dsc);
            return cbs->draw_blur_cb != NULL;
#if LV_USE_VECTOR_GRAPHIC
        case LV_DRAW_DSC_TYPE_VECTOR:
            if(cbs->can_draw_vector_cb) return cbs->can_draw_vector_cb(draw_unit, layer, (lv_draw_vector_dsc_t *)dsc);
            return cbs->draw_vector_cb != NULL;
#endif
#if LV_USE_3DTEXTURE
        case LV_DRAW_DSC_TYPE_3D:
            if(cbs->can_draw_3d_cb) return cbs->can_draw_3d_cb(draw_unit, layer, (lv_draw_3d_dsc_t *) dsc);
            return cbs->draw_3d_cb != NULL;
#endif
    }

    return false;
}


static void unit_draw(lv_draw_unit_t * draw_unit, lv_layer_t * layer, const lv_area_t * clip_area,
                      lv_draw_dsc_t * dsc, const lv_area_t * coords)
{
    LV_ASSERT(draw_unit != NULL);
    const lv_draw_unit_draw_cbs_t * cbs = draw_unit->draw_cbs;
    LV_ASSERT(cbs != NULL);

    LV_PROFILER_DRAW_BEGIN_TAG(draw_unit->name);
    switch(dsc->type) {
        case LV_DRAW_DSC_TYPE_NONE:
            break;
        case LV_DRAW_DSC_TYPE_FILL:
            LV_ASSERT(cbs->draw_fill_cb != NULL);
            cbs->draw_fill_cb(draw_unit, layer, clip_area, (lv_draw_fill_dsc_t *)dsc, coords);
            break;
        case LV_DRAW_DSC_TYPE_BORDER:
            LV_ASSERT(cbs->draw_border_cb != NULL);
            cbs->draw_border_cb(draw_unit, layer, clip_area, (lv_draw_border_dsc_t *)dsc, coords);
            break;
        case LV_DRAW_DSC_TYPE_BOX_SHADOW:
            LV_ASSERT(cbs->draw_box_shadow_cb != NULL);
            cbs->draw_box_shadow_cb(draw_unit, layer, clip_area, (lv_draw_box_shadow_dsc_t *)dsc,
                                    coords);
            break;
        case LV_DRAW_DSC_TYPE_LETTER:
            LV_ASSERT(cbs->draw_letter_cb != NULL);
            cbs->draw_letter_cb(draw_unit, layer, clip_area, (lv_draw_letter_dsc_t *)dsc, coords);
            break;
        case LV_DRAW_DSC_TYPE_LABEL:
            LV_ASSERT(cbs->draw_label_cb != NULL);
            cbs->draw_label_cb(draw_unit, layer, clip_area, (lv_draw_label_dsc_t *)dsc, coords);
            break;
        case LV_DRAW_DSC_TYPE_IMAGE:
            LV_ASSERT(cbs->draw_image_cb != NULL);
            cbs->draw_image_cb(draw_unit, layer, clip_area, (lv_draw_image_dsc_t *)dsc, coords);
            break;
        case LV_DRAW_DSC_TYPE_LAYER:
            LV_ASSERT(cbs->draw_layer_cb != NULL);
            cbs->draw_layer_cb(draw_unit, layer, clip_area, (lv_draw_image_dsc_t *)dsc, coords);
            break;
        case LV_DRAW_DSC_TYPE_LINE:
            LV_ASSERT(cbs->draw_line_cb != NULL);
            cbs->draw_line_cb(draw_unit, layer, clip_area, (lv_draw_line_dsc_t *)dsc);
            break;
        case LV_DRAW_DSC_TYPE_ARC:
            LV_ASSERT(cbs->draw_arc_cb != NULL);
            cbs->draw_arc_cb(draw_unit, layer, clip_area, (lv_draw_arc_dsc_t *)dsc, coords);
            break;
        case LV_DRAW_DSC_TYPE_TRIANGLE:
            LV_ASSERT(cbs->draw_triangle_cb != NULL);
            cbs->draw_triangle_cb(draw_unit, layer, clip_area, (lv_draw_triangle_dsc_t *)dsc);
            break;
        case LV_DRAW_DSC_TYPE_MASK_RECTANGLE:
            LV_ASSERT(cbs->draw_mask_rect_cb != NULL);
            cbs->draw_mask_rect_cb(draw_unit, layer, clip_area, (lv_draw_mask_rect_dsc_t *)dsc);
            break;
        case LV_DRAW_DSC_TYPE_BLUR:
            LV_ASSERT(cbs->draw_blur_cb != NULL);
            cbs->draw_blur_cb(draw_unit, layer, clip_area, (lv_draw_blur_dsc_t *)dsc, coords);
            break;
#if LV_USE_VECTOR_GRAPHIC
        case LV_DRAW_DSC_TYPE_VECTOR:
            LV_ASSERT(cbs->draw_vector_cb != NULL);
            cbs->draw_vector_cb(draw_unit, layer, clip_area, (lv_draw_vector_dsc_t *)dsc);
            break;
#endif
#if LV_USE_3DTEXTURE
        case LV_DRAW_DSC_TYPE_3D:
            LV_ASSERT(cbs->draw_3d_cb != NULL);
            cbs->draw_3d_cb(draw_unit, layer, clip_area, (lv_draw_3d_dsc_t *)dsc, coords);
            break;
#endif
    }
    LV_PROFILER_DRAW_END_TAG(draw_unit->name);
}
