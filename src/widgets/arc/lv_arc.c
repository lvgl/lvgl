/**
 * @file lv_arc.c
 *
 */

/*********************
 *      INCLUDES
 *********************/

#include "lv_arc_private.h"

#if LV_USE_ARC

#include "../../misc/lv_area_private.h"
#include "../../core/lv_obj_private.h"
#include "../../core/lv_obj_event_private.h"
#include "../../core/lv_obj_class_private.h"
#include "../../lvgl_public.h"
#include "../../core/lv_observer_private.h"
#include "../../core/lv_obj_style_internal.h"

/*********************
 *      DEFINES
 *********************/
#define MY_CLASS (&lv_arc_class)

#define VALUE_UNSET INT16_MIN
#define CLICK_OUTSIDE_BG_ANGLES ((uint32_t) 0x00U)
#define CLICK_INSIDE_BG_ANGLES  ((uint32_t) 0x01U)
#define CLICK_CLOSER_TO_MAX_END ((uint32_t) 0x00U)
#define CLICK_CLOSER_TO_MIN_END ((uint32_t) 0x01U)

/**********************
 *      TYPEDEFS
 **********************/

/**********************
 *  STATIC PROTOTYPES
 **********************/

static void lv_arc_constructor(const lv_obj_class_t * class_p, lv_obj_t * obj);
static void lv_arc_draw(lv_event_t * e);
static void lv_arc_event(const lv_obj_class_t * class_p, lv_event_t * e);
static void inv_arc_area(lv_obj_t * arc, lv_value_precise_t start_angle, lv_value_precise_t end_angle, lv_part_t part);
static void inv_knob_area(lv_obj_t * obj);
static bool get_knob_inv_area(lv_obj_t * obj, lv_area_t * area);
static void get_center(const lv_obj_t * obj, lv_point_t * center, int32_t * arc_r);
static lv_value_precise_t get_angle_tolerance(int32_t r);
static lv_value_precise_t get_angle(const lv_obj_t * obj);
static void get_knob_area(lv_obj_t * arc, const lv_point_t * center, int32_t r, lv_area_t * knob_area);
static void value_update(lv_obj_t * arc);
static int32_t knob_get_extra_size(lv_obj_t * obj);
static bool lv_arc_angle_within_bg_bounds(lv_obj_t * obj, const lv_value_precise_t angle,
                                          const lv_value_precise_t tolerance_deg);
static int32_t get_indicator_max_pad(lv_obj_t * obj);
#if LV_USE_OBSERVER
    static void arc_value_changed_event_cb(lv_event_t * e);
    static void arc_value_observer_cb(lv_observer_t * observer, lv_subject_t * subject);
#endif /*LV_USE_OBSERVER*/

/**********************
 *  STATIC VARIABLES
 **********************/

#if LV_USE_OBJ_PROPERTY
static const lv_property_ops_t lv_arc_properties[] = {
    {
        .id = LV_PROPERTY_ARC_START_ANGLE,
        .setter = lv_arc_set_start_angle,
        .getter = lv_arc_get_angle_start,
    },
    {
        .id = LV_PROPERTY_ARC_END_ANGLE,
        .setter = lv_arc_set_end_angle,
        .getter = lv_arc_get_angle_end,
    },
    {
        .id = LV_PROPERTY_ARC_BG_START_ANGLE,
        .setter = lv_arc_set_bg_start_angle,
        .getter = lv_arc_get_bg_angle_start,
    },
    {
        .id = LV_PROPERTY_ARC_BG_END_ANGLE,
        .setter = lv_arc_set_bg_end_angle,
        .getter = lv_arc_get_bg_angle_end,
    },
    {
        .id = LV_PROPERTY_ARC_ROTATION,
        .setter = lv_arc_set_rotation,
        .getter = lv_arc_get_rotation,
    },
    {
        .id = LV_PROPERTY_ARC_MODE,
        .setter = lv_arc_set_mode,
        .getter = lv_arc_get_mode,
    },
    {
        .id = LV_PROPERTY_ARC_VALUE,
        .setter = lv_arc_set_value,
        .getter = lv_arc_get_value,
    },
    {
        .id = LV_PROPERTY_ARC_MIN_VALUE,
        .setter = lv_arc_set_min_value,
        .getter = lv_arc_get_min_value,
    },
    {
        .id = LV_PROPERTY_ARC_MAX_VALUE,
        .setter = lv_arc_set_max_value,
        .getter = lv_arc_get_max_value,
    },
    {
        .id = LV_PROPERTY_ARC_CHANGE_RATE,
        .setter = lv_arc_set_change_rate,
        .getter = lv_arc_get_change_rate,
    },
    {
        .id = LV_PROPERTY_ARC_KNOB_OFFSET,
        .setter = lv_arc_set_knob_offset,
        .getter = lv_arc_get_knob_offset,
    },
};
#endif

const lv_obj_class_t lv_arc_class  = {
    .constructor_cb = lv_arc_constructor,
    .event_cb = lv_arc_event,
    .instance_size = sizeof(lv_arc_t),
    .editable = LV_OBJ_CLASS_EDITABLE_TRUE,
    .base_class = &lv_obj_class,
    .name = "lv_arc",
    LV_PROPERTY_CLASS_FIELDS(arc, ARC)
};

/**********************
 *      MACROS
 **********************/

/**********************
 *   GLOBAL FUNCTIONS
 **********************/

lv_obj_t * lv_arc_create(lv_obj_t * parent)
{
    LV_LOG_INFO("begin");
    lv_obj_t * obj = lv_obj_class_create_obj(MY_CLASS, parent);
    lv_obj_class_init_obj(obj);
    return obj;
}

/*======================
 * Add/remove functions
 *=====================*/

/*
 * New object specific "add" or "remove" functions come here
 */

/*=====================
 * Setter functions
 *====================*/

void lv_arc_set_start_angle(lv_obj_t * obj, lv_value_precise_t start)
{
    LV_CHECK_OBJ(obj, MY_CLASS, return);
    lv_arc_t * arc = (lv_arc_t *)obj;

    lv_arc_set_angles(obj, start, arc->indic_angle_end);
}

void lv_arc_set_end_angle(lv_obj_t * obj, lv_value_precise_t end)
{
    LV_CHECK_OBJ(obj, MY_CLASS, return);
    lv_arc_t * arc = (lv_arc_t *)obj;

    lv_arc_set_angles(obj, arc->indic_angle_start, end);
}

void lv_arc_set_angles(lv_obj_t * obj, lv_value_precise_t start, lv_value_precise_t end)
{
    LV_CHECK_OBJ(obj, MY_CLASS, return);
    lv_arc_t * arc = (lv_arc_t *)obj;

    /* start=0, end=360 means full circle, so accept 360*/
    while(start > 360) start -= 360;
    while(end > 360) end -= 360;
    while(start < 0) start += 360;
    while(end < 0) end += 360;

    bool visible = lv_obj_is_visible(obj);

    /*Snapshot for invalidation*/
    lv_value_precise_t old_start = arc->indic_angle_start;
    lv_value_precise_t old_end = arc->indic_angle_end;
    lv_area_t old_knob_area;
    bool knob_visible = visible && get_knob_inv_area(obj, &old_knob_area);

    /*Apply the change*/
    arc->indic_angle_start = start;
    arc->indic_angle_end = end;

    /*Invalidation*/
    if(visible) {
        /*Area swept by the start angle*/
        lv_value_precise_t start_old_delta = end - old_start;
        lv_value_precise_t start_new_delta = end - start;
        if(start_old_delta < 0) start_old_delta = 360 + start_old_delta;
        if(start_new_delta < 0) start_new_delta = 360 + start_new_delta;
        if(LV_ABS(start_new_delta - start_old_delta) > 180) lv_obj_invalidate(obj);
        else if(start_new_delta < start_old_delta) inv_arc_area(obj, old_start, start, LV_PART_INDICATOR);
        else if(start_old_delta < start_new_delta) inv_arc_area(obj, start, old_start, LV_PART_INDICATOR);

        /*Area swept by the end angle*/
        lv_value_precise_t end_old_delta = old_end - old_start;
        lv_value_precise_t end_new_delta = end - old_start;
        if(end_old_delta < 0) end_old_delta = 360 + end_old_delta;
        if(end_new_delta < 0) end_new_delta = 360 + end_new_delta;
        if(LV_ABS(end_new_delta - end_old_delta) > 180) lv_obj_invalidate(obj);
        else if(end_new_delta < end_old_delta) inv_arc_area(obj, end, old_end, LV_PART_INDICATOR);
        else if(end_old_delta < end_new_delta) inv_arc_area(obj, old_end, end, LV_PART_INDICATOR);

        /*Knob*/
        if(knob_visible) {
            lv_obj_invalidate_area(obj, &old_knob_area);
            inv_knob_area(obj);
        }
    }
}

void lv_arc_set_bg_start_angle(lv_obj_t * obj, lv_value_precise_t start)
{
    LV_CHECK_OBJ(obj, MY_CLASS, return);
    lv_arc_t * arc = (lv_arc_t *)obj;

    lv_arc_set_bg_angles(obj, start, arc->bg_angle_end);
}

void lv_arc_set_bg_end_angle(lv_obj_t * obj, lv_value_precise_t end)
{
    LV_CHECK_OBJ(obj, MY_CLASS, return);
    lv_arc_t * arc = (lv_arc_t *)obj;

    lv_arc_set_bg_angles(obj, arc->bg_angle_start, end);
}

void lv_arc_set_bg_angles(lv_obj_t * obj, lv_value_precise_t start, lv_value_precise_t end)
{
    LV_CHECK_OBJ(obj, MY_CLASS, return);
    lv_arc_t * arc = (lv_arc_t *)obj;

    /* start=0, end=360 means full circle, so accept 360*/
    while(start > 360) start -= 360;
    while(end > 360) end -= 360;
    while(start < 0) start += 360;
    while(end < 0) end += 360;

    /*Snapshot for invalidation*/
    lv_value_precise_t old_start = arc->bg_angle_start;
    lv_value_precise_t old_end = arc->bg_angle_end;

    /*Apply the change*/
    arc->bg_angle_start = start;
    arc->bg_angle_end = end;
    value_update(obj);

    /*Invalidation*/
    if(lv_obj_is_visible(obj)) {
        /*Area swept by the start angle*/
        lv_value_precise_t start_old_delta = end - old_start;
        lv_value_precise_t start_new_delta = end - start;
        if(start_old_delta < 0) start_old_delta = 360 + start_old_delta;
        if(start_new_delta < 0) start_new_delta = 360 + start_new_delta;
        if(LV_ABS(start_new_delta - start_old_delta) > 180) lv_obj_invalidate(obj);
        else if(start_new_delta < start_old_delta) inv_arc_area(obj, old_start, start, LV_PART_MAIN);
        else if(start_old_delta < start_new_delta) inv_arc_area(obj, start, old_start, LV_PART_MAIN);

        /*Area swept by the end angle*/
        lv_value_precise_t end_old_delta = old_end - old_start;
        lv_value_precise_t end_new_delta = end - old_start;
        if(end_old_delta < 0) end_old_delta = 360 + end_old_delta;
        if(end_new_delta < 0) end_new_delta = 360 + end_new_delta;
        if(LV_ABS(end_new_delta - end_old_delta) > 180) lv_obj_invalidate(obj);
        else if(end_new_delta < end_old_delta) inv_arc_area(obj, end, old_end, LV_PART_MAIN);
        else if(end_old_delta < end_new_delta) inv_arc_area(obj, old_end, end, LV_PART_MAIN);
    }
}

void lv_arc_set_rotation(lv_obj_t * obj, int32_t rotation)
{
    LV_CHECK_OBJ(obj, MY_CLASS, return);
    lv_arc_t * arc = (lv_arc_t *)obj;

    /* ensure the angle is in the range [0, 360) */
    while(rotation < 0) rotation += 360;
    while(rotation >= 360) rotation -= 360;
    arc->rotation = rotation;

    lv_obj_invalidate(obj);
}

void lv_arc_set_mode(lv_obj_t * obj, lv_arc_mode_t type)
{
    LV_CHECK_OBJ(obj, MY_CLASS, return);
    lv_arc_t * arc = (lv_arc_t *)obj;

    int32_t val = arc->value;

    arc->type = type;
    arc->value = -1; /** Force set_value handling*/

    lv_value_precise_t bg_midpoint, bg_end = arc->bg_angle_end;
    if(arc->bg_angle_end < arc->bg_angle_start) bg_end = arc->bg_angle_end + 360;

    switch(arc->type) {
        case LV_ARC_MODE_SYMMETRICAL:
            bg_midpoint = (arc->bg_angle_start + bg_end) / 2;
            lv_arc_set_angles(obj, bg_midpoint, bg_midpoint);
            break;
        case LV_ARC_MODE_REVERSE:
            lv_arc_set_end_angle(obj, arc->bg_angle_end);
            break;
        default: /** LV_ARC_TYPE_NORMAL*/
            lv_arc_set_start_angle(obj, arc->bg_angle_start);
    }

    lv_arc_set_value(obj, val);
}

void lv_arc_set_value(lv_obj_t * obj, int32_t value)
{
    LV_CHECK_OBJ(obj, MY_CLASS, return);
    lv_arc_t * arc = (lv_arc_t *)obj;

    if(arc->value == value) return;

    int32_t new_value;
    new_value = value > arc->max_value ? arc->max_value : value;
    new_value = new_value < arc->min_value ? arc->min_value : new_value;

    if(arc->value == new_value) return;
    arc->value = new_value;

    value_update(obj);
}

void lv_arc_set_range(lv_obj_t * obj, int32_t min, int32_t max)
{
    LV_CHECK_OBJ(obj, MY_CLASS, return);
    lv_arc_t * arc = (lv_arc_t *)obj;

    if(arc->min_value == min && arc->max_value == max) return;

    arc->min_value = min;
    arc->max_value = max;

    if(arc->value < min) {
        arc->value = min;
    }
    if(arc->value > max) {
        arc->value = max;
    }

    value_update(obj); /*value has changed relative to the new range*/
}

void lv_arc_set_min_value(lv_obj_t * obj, int32_t min)
{
    LV_CHECK_OBJ(obj, MY_CLASS, return);

    lv_arc_set_range(obj, min, lv_arc_get_max_value(obj));
}

void lv_arc_set_max_value(lv_obj_t * obj, int32_t max)
{
    LV_CHECK_OBJ(obj, MY_CLASS, return);

    lv_arc_set_range(obj, lv_arc_get_min_value(obj), max);
}

void lv_arc_set_change_rate(lv_obj_t * obj, uint32_t rate)
{
    LV_CHECK_OBJ(obj, MY_CLASS, return);
    lv_arc_t * arc = (lv_arc_t *)obj;

    arc->chg_rate = rate;
}

void lv_arc_set_knob_offset(lv_obj_t * obj, int32_t offset)
{
    LV_CHECK_OBJ(obj, MY_CLASS, return);
    lv_arc_t * arc = (lv_arc_t *)obj;

    arc->knob_offset = offset;
}

/*=====================
 * Getter functions
 *====================*/

lv_value_precise_t lv_arc_get_angle_start(lv_obj_t * obj)
{
    LV_CHECK_OBJ(obj, MY_CLASS, return 0);
    return ((lv_arc_t *) obj)->indic_angle_start;
}

lv_value_precise_t lv_arc_get_angle_end(lv_obj_t * obj)
{
    LV_CHECK_OBJ(obj, MY_CLASS, return 0);
    return ((lv_arc_t *) obj)->indic_angle_end;
}

lv_value_precise_t lv_arc_get_bg_angle_start(lv_obj_t * obj)
{
    LV_CHECK_OBJ(obj, MY_CLASS, return 0);
    return ((lv_arc_t *) obj)->bg_angle_start;
}

lv_value_precise_t lv_arc_get_bg_angle_end(lv_obj_t * obj)
{
    LV_CHECK_OBJ(obj, MY_CLASS, return 0);
    return ((lv_arc_t *) obj)->bg_angle_end;
}

int32_t lv_arc_get_value(const lv_obj_t * obj)
{
    LV_CHECK_OBJ(obj, MY_CLASS, return 0);
    return ((lv_arc_t *) obj)->value;
}

int32_t lv_arc_get_min_value(const lv_obj_t * obj)
{
    LV_CHECK_OBJ(obj, MY_CLASS, return 0);
    return ((lv_arc_t *) obj)->min_value;
}

int32_t lv_arc_get_max_value(const lv_obj_t * obj)
{
    LV_CHECK_OBJ(obj, MY_CLASS, return 0);
    return ((lv_arc_t *) obj)->max_value;
}

lv_arc_mode_t lv_arc_get_mode(const lv_obj_t * obj)
{
    LV_CHECK_OBJ(obj, MY_CLASS, return 0);
    return ((lv_arc_t *) obj)->type;
}

int32_t lv_arc_get_rotation(const lv_obj_t * obj)
{
    LV_CHECK_OBJ(obj, MY_CLASS, return 0);
    return ((lv_arc_t *)obj)->rotation;
}

int32_t lv_arc_get_knob_offset(const lv_obj_t * obj)
{
    LV_CHECK_OBJ(obj, MY_CLASS, return 0);
    return ((lv_arc_t *)obj)->knob_offset;
}

uint32_t lv_arc_get_change_rate(lv_obj_t * obj)
{
    LV_CHECK_OBJ(obj, MY_CLASS, return 0);
    return ((lv_arc_t *)obj)->chg_rate;
}

/*=====================
 * Other functions
 *====================*/

#if LV_USE_OBSERVER
lv_observer_t * lv_arc_bind_value(lv_obj_t * obj, lv_subject_t * subject)
{
    LV_CHECK_OBJ(obj, MY_CLASS, return NULL);
    LV_CHECK_ARG(subject != NULL, return NULL);
    LV_CHECK_ARG_FORMAT_MSG(
        subject->type == LV_SUBJECT_TYPE_INT || subject->type == LV_SUBJECT_TYPE_FLOAT,
        return NULL,
        "Incompatible subject type: %d", subject->type);


    lv_obj_add_event_cb(obj, arc_value_changed_event_cb, LV_EVENT_VALUE_CHANGED, subject);

    lv_observer_t * observer = lv_subject_add_observer_obj(subject, arc_value_observer_cb, obj, NULL);
    return observer;
}
#endif /*LV_USE_OBSERVER*/


void lv_arc_align_obj_to_angle(const lv_obj_t * obj, lv_obj_t * obj_to_align, int32_t r_offset)
{
    LV_CHECK_OBJ(obj, MY_CLASS, return);
    LV_CHECK_OBJ(obj_to_align, &lv_obj_class, return);

    /*Fails inside a layout update, but the sizes are already final there*/
    lv_obj_update_layout(obj);

    lv_point_t center;
    int32_t arc_r;
    get_center(obj, &center, &arc_r);
    int32_t indic_width = lv_obj_get_style_arc_width_internal(obj, LV_PART_INDICATOR);
    int32_t indic_width_half = indic_width / 2;
    arc_r -= indic_width_half;
    arc_r += r_offset;

    int32_t angle = (int32_t)get_angle(obj);
    int32_t knob_x = (arc_r * lv_trigo_sin(angle + 90)) >> LV_TRIGO_SHIFT;
    int32_t knob_y = (arc_r * lv_trigo_sin(angle)) >> LV_TRIGO_SHIFT;
    lv_obj_align_to(obj_to_align, obj, LV_ALIGN_CENTER, knob_x, knob_y);
}

void lv_arc_rotate_obj_to_angle(const lv_obj_t * obj, lv_obj_t * obj_to_rotate, int32_t r_offset)
{
    LV_CHECK_OBJ(obj, MY_CLASS, return);
    LV_CHECK_OBJ(obj_to_rotate, &lv_obj_class, return);

    /*Fails inside a layout update, but the sizes are already final there*/
    lv_obj_update_layout(obj);

    lv_point_t center;
    int32_t arc_r;
    get_center(obj, &center, &arc_r);
    int32_t indic_width = lv_obj_get_style_arc_width_internal(obj, LV_PART_INDICATOR);
    int32_t indic_width_half = indic_width / 2;
    arc_r -= indic_width_half;

    arc_r += r_offset;
    lv_obj_align_to(obj_to_rotate, obj, LV_ALIGN_CENTER, 0, -arc_r);

    /*Fails inside a layout update, but the sizes are already final there*/
    lv_obj_update_layout(obj);

    int32_t angle = (int32_t)get_angle(obj);
    int32_t pivot_x = obj_to_rotate->coords.x1 - center.x;
    int32_t pivot_y = obj_to_rotate->coords.y1 - center.y;
    lv_obj_set_style_transform_pivot_x(obj_to_rotate, -pivot_x, 0);
    lv_obj_set_style_transform_pivot_y(obj_to_rotate, -pivot_y, 0);
    lv_obj_set_style_transform_rotation(obj_to_rotate, angle * 10 + 900, 0);
}

/**********************
 *   STATIC FUNCTIONS
 **********************/

static void lv_arc_constructor(const lv_obj_class_t * class_p, lv_obj_t * obj)
{
    LV_UNUSED(class_p);
    LV_TRACE_OBJ_CREATE("begin");
    LV_ASSERT(obj != NULL);

    lv_arc_t * arc = (lv_arc_t *)obj;

    /*Initialize the allocated 'ext'*/
    arc->rotation = 0;
    arc->bg_angle_start = 135;
    arc->bg_angle_end   = 45;
    arc->indic_angle_start = 135;
    arc->indic_angle_end   = 270;
    arc->type = LV_ARC_MODE_NORMAL;
    arc->value = VALUE_UNSET;
    arc->min_close = CLICK_CLOSER_TO_MIN_END;
    arc->min_value = 0;
    arc->max_value = 100;
    arc->dragging = false;
    arc->chg_rate = 720;
    arc->last_tick = lv_tick_get();
    arc->last_angle = arc->indic_angle_end;
    arc->in_out = CLICK_OUTSIDE_BG_ANGLES;

    lv_obj_set_clickable(obj, true);
    lv_obj_set_scroll_chain(obj, false);
    lv_obj_set_scrollable(obj, false);
    lv_obj_set_ext_click_area(obj, LV_DPI_DEF / 10);

    LV_TRACE_OBJ_CREATE("finished");
}

static void lv_arc_event(const lv_obj_class_t * class_p, lv_event_t * e)
{
    LV_UNUSED(class_p);
    LV_ASSERT(e != NULL);
    lv_result_t res;

    /*Call the ancestor's event handler*/
    res = lv_obj_event_base(MY_CLASS, e);
    if(res != LV_RESULT_OK) return;

    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t * obj = lv_event_get_current_target(e);
    lv_arc_t * arc = (lv_arc_t *)obj;

    LV_ASSERT(arc != NULL);
    if(code == LV_EVENT_PRESSING) {
        lv_indev_t * indev = lv_indev_active();
        if(indev == NULL) return;

        /*Handle only pointers here*/
        lv_indev_type_t indev_type = lv_indev_get_type(indev);
        if(indev_type != LV_INDEV_TYPE_POINTER) return;

        lv_point_t p;
        lv_indev_get_point(indev, &p);

        /*Make point relative to the arc's center*/
        lv_point_t center;
        int32_t r;
        get_center(obj, &center, &r);

        p.x -= center.x;
        p.y -= center.y;

        /*Enter dragging mode if pressed out of the knob*/
        if(arc->dragging == false) {
            int32_t indic_width = lv_obj_get_style_arc_width_internal(obj, LV_PART_INDICATOR);
            r -= indic_width;
            /*Add some more sensitive area if there is no advanced hit testing.
             * (Advanced hit testing is more precise)*/
            if(lv_obj_is_adv_hittest(obj)) {
                r -= indic_width;
            }
            else {
                r -= LV_MAX(r / 4, indic_width);
            }
            if(r < 1) r = 1;

            if(p.x * p.x + p.y * p.y > r * r) {
                arc->dragging = true;
                arc->last_tick = lv_tick_get(); /*Capture timestamp at dragging start*/
            }
        }

        /*It must be in "dragging" mode to turn the arc*/
        if(arc->dragging == false) return;

        /*No angle can be determined if exactly the middle of the arc is being pressed*/
        if(p.x == 0 && p.y == 0) return;

        /*Calculate the angle of the pressed point*/
        lv_value_precise_t angle;
        lv_value_precise_t bg_end = arc->bg_angle_end;
        if(arc->bg_angle_end < arc->bg_angle_start) {
            bg_end = arc->bg_angle_end + 360;
        }

        angle = lv_atan2(p.y, p.x);
        angle -= arc->rotation;
        angle -= arc->bg_angle_start;  /*Make the angle relative to the start angle*/


        /* ensure the angle is in the range [0, 360) */
        while(angle < 0) angle += 360;
        while(angle >= 360) angle -= 360;


        const lv_value_precise_t tolerance_deg = get_angle_tolerance(r);
        const uint32_t min_close_prev = (uint32_t) arc->min_close;

        const bool is_angle_within_bg_bounds = lv_arc_angle_within_bg_bounds(obj, angle, tolerance_deg);
        if(!is_angle_within_bg_bounds) {
            return;
        }

        lv_value_precise_t deg_range = bg_end - arc->bg_angle_start;
        lv_value_precise_t last_angle_rel = arc->last_angle - arc->bg_angle_start;
        lv_value_precise_t delta_angle = angle - last_angle_rel;

        /*Do not allow big jumps (jumps bigger than 280°).
         *It's mainly to avoid jumping to the opposite end if the "dead" range between min. and max. is crossed.
         *Check which end was closer on the last valid press (arc->min_close) and prefer that end*/
        if(LV_ABS(delta_angle) > 280) {
            if(arc->min_close == CLICK_CLOSER_TO_MIN_END) angle = 0;
            else angle = deg_range;
        }
        /* Check if click was outside the background arc start and end angles */
        else if(CLICK_OUTSIDE_BG_ANGLES == arc->in_out) {
            if(arc->min_close == CLICK_CLOSER_TO_MIN_END) angle = -deg_range;
            else angle = deg_range;
        }
        else { /* Keep the angle value */ }

        /* Prevent big jumps when the click goes from start to end angle in the invisible
         * part of the background arc without being released */
        if(((min_close_prev == CLICK_CLOSER_TO_MIN_END) && (arc->min_close == CLICK_CLOSER_TO_MAX_END))
           && ((CLICK_OUTSIDE_BG_ANGLES == arc->in_out) && (LV_ABS(delta_angle) > 280))) {
            angle = 0;
            arc->min_close = min_close_prev;
        }
        else if(((min_close_prev == CLICK_CLOSER_TO_MAX_END) && (arc->min_close == CLICK_CLOSER_TO_MIN_END))
                && (CLICK_OUTSIDE_BG_ANGLES == arc->in_out) && (360 - LV_ABS(delta_angle) > 280)) {
            angle = deg_range;
            arc->min_close = min_close_prev;
        }
        else { /* Keep the angle value */ }

        /*Calculate the slew rate limited angle based on change rate (degrees/sec)*/
        delta_angle = angle - last_angle_rel;

        uint32_t delta_tick = lv_tick_elaps(arc->last_tick);
        /* delta_angle_max can never be signed. delta_tick is always signed, same for ch_rate */
        const uint32_t max_change = (arc->chg_rate * delta_tick) / 1000;
        lv_value_precise_t delta_angle_max = max_change;

        /*A single value step in degs can exceed the rate limit. Don't limit below one step.*/
        int32_t value_steps = arc->max_value - arc->min_value;
        if(value_steps > 0) {
            lv_value_precise_t one_step = deg_range / value_steps;
            if(delta_angle_max < one_step) delta_angle_max = one_step;
        }

        if(delta_angle > delta_angle_max) {
            delta_angle = delta_angle_max;
        }
        else if(delta_angle < -delta_angle_max) {
            delta_angle = -delta_angle_max;
        }
        else { /* Nothing to do */ }

        angle = last_angle_rel + delta_angle; /*Apply the limited angle change*/

        /*Rounding for symmetry. There is nothing to round if the range has only a single value.*/
        if(value_steps != 0) {
            lv_value_precise_t round = (deg_range * 8) / value_steps;
            round = (round + 4) / 16;
            angle += round;
        }

        angle += arc->bg_angle_start;  /*Make the angle absolute again*/

        /*Set the new value*/
        int32_t old_value = arc->value;
        int32_t new_value = lv_map((int32_t)angle, (int32_t)arc->bg_angle_start, (int32_t)bg_end, arc->min_value,
                                   arc->max_value);
        if(arc->type == LV_ARC_MODE_REVERSE) {
            new_value = arc->max_value - new_value + arc->min_value;
        }

        if(new_value != lv_arc_get_value(obj)) {
            arc->last_tick = lv_tick_get(); /*Cache timestamp for the next iteration*/
            lv_arc_set_value(obj, new_value); /*set_value caches the last_angle for the next iteration*/
            if(new_value != old_value) {
                res = lv_obj_send_event(obj, LV_EVENT_VALUE_CHANGED, NULL);
                if(res != LV_RESULT_OK) return;
            }
        }

        /*Don't let the elapsed time become too big while sitting on an end point*/
        if(new_value == arc->min_value || new_value == arc->max_value) {
            arc->last_tick = lv_tick_get(); /*Cache timestamp for the next iteration*/
        }
    }
    else if(code == LV_EVENT_RELEASED || code == LV_EVENT_PRESS_LOST) {
        arc->dragging = false;

        /*Leave edit mode if released. (No need to wait for LONG_PRESS)*/
        lv_group_t * g             = lv_obj_get_group(obj);
        bool editing               = g != NULL && lv_group_get_editing(g);
        lv_indev_t * indev         = lv_event_get_indev(e);
        lv_indev_type_t indev_type = indev != NULL ? lv_indev_get_type(indev) : LV_INDEV_TYPE_NONE;
        if(indev_type == LV_INDEV_TYPE_ENCODER) {
            if(editing) lv_group_set_editing(g, false);
        }

    }
    else if(code == LV_EVENT_KEY) {
        uint32_t c = lv_event_get_key(e);

        int32_t old_value = arc->value;
        if(c == LV_KEY_RIGHT || c == LV_KEY_UP) {
            lv_arc_set_value(obj, lv_arc_get_value(obj) + 1);
        }
        else if(c == LV_KEY_LEFT || c == LV_KEY_DOWN) {
            lv_arc_set_value(obj, lv_arc_get_value(obj) - 1);
        }

        if(old_value != arc->value) {
            res = lv_obj_send_event(obj, LV_EVENT_VALUE_CHANGED, NULL);
            if(res != LV_RESULT_OK) return;
        }
    }
    else if(code == LV_EVENT_ROTARY) {
        int32_t r = lv_event_get_rotary_diff(e);

        int32_t old_value = arc->value;
        lv_arc_set_value(obj, lv_arc_get_value(obj) + r);
        if(old_value != arc->value) {
            res = lv_obj_send_event(obj, LV_EVENT_VALUE_CHANGED, NULL);
            if(res != LV_RESULT_OK) return;
        }
    }
    else if(code == LV_EVENT_HIT_TEST) {
        lv_hit_test_info_t * info = lv_event_get_param(e);

        lv_point_t p;
        int32_t r;
        get_center(obj, &p, &r);

        int32_t ext_click_area = 0;
        if(obj->spec_attr) ext_click_area = obj->spec_attr->ext_click_pad;

        int32_t w = lv_obj_get_style_arc_width_internal(obj, LV_PART_MAIN);
        r -= w + ext_click_area;

        lv_area_t a;
        /*Invalid if clicked inside*/
        lv_area_set(&a, p.x - r, p.y - r, p.x + r, p.y + r);
        if(lv_area_is_point_on(&a, info->point, LV_RADIUS_CIRCLE)) {
            info->res = false;
            return;
        }

        /*Calculate the angle of the pressed point*/
        lv_value_precise_t angle = lv_atan2(info->point->y - p.y, info->point->x - p.x);
        angle -= arc->rotation;
        angle -= arc->bg_angle_start;  /*Make the angle relative to the start angle*/

        /* ensure the angle is in the range [0, 360) */
        while(angle < 0) angle += 360;
        while(angle >= 360) angle -= 360;

        const lv_value_precise_t tolerance_deg = get_angle_tolerance(r);

        /* Check if the angle is outside the drawn background arc */
        const bool is_angle_within_bg_bounds = lv_arc_angle_within_bg_bounds(obj, angle, tolerance_deg);
        if(!is_angle_within_bg_bounds) {
            info->res = false;
            return;
        }

        /*Valid if no clicked outside*/
        lv_area_increase(&a, w + ext_click_area * 2, w + ext_click_area * 2);
        info->res = lv_area_is_point_on(&a, info->point, LV_RADIUS_CIRCLE);
    }
    else if(code == LV_EVENT_REFR_EXT_DRAW_SIZE) {
        int32_t bg_left = lv_obj_get_style_pad_left_internal(obj, LV_PART_MAIN);
        int32_t bg_right = lv_obj_get_style_pad_right_internal(obj, LV_PART_MAIN);
        int32_t bg_top = lv_obj_get_style_pad_top_internal(obj, LV_PART_MAIN);
        int32_t bg_bottom = lv_obj_get_style_pad_bottom_internal(obj, LV_PART_MAIN);
        int32_t bg_pad = LV_MAX4(bg_left, bg_right, bg_top, bg_bottom);

        int32_t knob_left = lv_obj_get_style_pad_left_internal(obj, LV_PART_KNOB);
        int32_t knob_right = lv_obj_get_style_pad_right_internal(obj, LV_PART_KNOB);
        int32_t knob_top = lv_obj_get_style_pad_top_internal(obj, LV_PART_KNOB);
        int32_t knob_bottom = lv_obj_get_style_pad_bottom_internal(obj, LV_PART_KNOB);
        int32_t knob_pad = LV_MAX4(knob_left, knob_right, knob_top, knob_bottom) + 2;

        int32_t knob_extra_size = knob_pad - bg_pad;
        knob_extra_size += knob_get_extra_size(obj);

        int32_t * s = lv_event_get_param(e);
        *s = LV_MAX(*s, knob_extra_size);
        *s = LV_MAX(*s, lv_obj_calculate_ext_draw_size(obj, LV_PART_INDICATOR));

    }
    else if(code == LV_EVENT_DRAW_MAIN) {
        lv_arc_draw(e);
    }
}

static void lv_arc_draw(lv_event_t * e)
{
    LV_ASSERT(e != NULL);
    lv_obj_t * obj = lv_event_get_current_target(e);
    lv_layer_t * layer = lv_event_get_layer(e);
    lv_arc_t * arc = (lv_arc_t *)obj;
    LV_ASSERT(obj != NULL);
    LV_ASSERT(layer != NULL);

    lv_point_t center;
    int32_t arc_r;
    get_center(obj, &center, &arc_r);

    /*Draw the background arc*/
    lv_draw_arc_dsc_t arc_dsc;
    if(arc_r > 0) {
        lv_draw_arc_dsc_init(&arc_dsc);
        arc_dsc.base.layer = layer;
        lv_obj_init_draw_arc_dsc(obj, LV_PART_MAIN, &arc_dsc);
        arc_dsc.center = center;
        arc_dsc.start_angle = arc->bg_angle_start + arc->rotation;
        arc_dsc.end_angle = arc->bg_angle_end + arc->rotation;
        arc_dsc.radius = arc_r;
        lv_draw_arc(layer, &arc_dsc);
    }

    /*Make the indicator arc smaller or larger according to its greatest padding value*/
    int32_t indic_r = arc_r - get_indicator_max_pad(obj);

    if(indic_r > 0) {
        lv_draw_arc_dsc_init(&arc_dsc);
        arc_dsc.base.layer = layer;
        lv_obj_init_draw_arc_dsc(obj, LV_PART_INDICATOR, &arc_dsc);
        arc_dsc.center = center;
        arc_dsc.start_angle = arc->indic_angle_start + arc->rotation;
        arc_dsc.end_angle = arc->indic_angle_end + arc->rotation;

        arc_dsc.radius = indic_r;

        lv_draw_arc(layer, &arc_dsc);
    }

    lv_area_t knob_area;
    get_knob_area(obj, &center, arc_r, &knob_area);

    lv_draw_rect_dsc_t knob_rect_dsc;
    lv_draw_rect_dsc_init(&knob_rect_dsc);
    knob_rect_dsc.base.layer = layer;
    lv_obj_init_draw_rect_dsc(obj, LV_PART_KNOB, &knob_rect_dsc);
    lv_draw_rect(layer, &knob_rect_dsc, &knob_area);
}

static void inv_arc_area(lv_obj_t * obj, lv_value_precise_t start_angle, lv_value_precise_t end_angle, lv_part_t part)
{
    LV_ASSERT(obj != NULL);
    lv_arc_t * arc = (lv_arc_t *)obj;

    if(start_angle == end_angle) return;

    start_angle += arc->rotation;
    end_angle += arc->rotation;

    while(start_angle < 0) start_angle += 360;
    while(start_angle >= 360) start_angle -= 360;
    while(end_angle < 0) end_angle += 360;
    while(end_angle >= 360) end_angle -= 360;

    int32_t r;
    lv_point_t c;
    get_center(obj, &c, &r);

    if(part == LV_PART_INDICATOR) {
        r -= get_indicator_max_pad(obj);
    }

    int32_t w = lv_obj_get_style_arc_width_internal(obj, part);
    bool rounded = lv_obj_get_style_arc_rounded_internal(obj, part);

    /*Guard: if radius is zero or negative after padding, invalidate full object (incl. ext-draw area)*/
    if(r <= 0) {
        lv_obj_invalidate(obj);
        return;
    }

    lv_area_t inv_area;
    lv_draw_arc_get_area(c.x, c.y, r, start_angle, end_angle, w, rounded, &inv_area);

    lv_obj_invalidate_area(obj, &inv_area);
}

static bool get_knob_inv_area(lv_obj_t * obj, lv_area_t * area)
{
    LV_ASSERT(obj != NULL);
    LV_ASSERT(area != NULL);
    if(lv_obj_get_style_bg_opa_internal(obj, LV_PART_KNOB) <= LV_OPA_MIN &&
       lv_obj_get_style_bg_image_src_internal(obj, LV_PART_KNOB) == NULL &&
       lv_obj_get_style_border_opa_internal(obj, LV_PART_KNOB) <= LV_OPA_MIN &&
       lv_obj_get_style_border_width_internal(obj, LV_PART_KNOB) <= 0 &&
       lv_obj_get_style_outline_opa_internal(obj, LV_PART_KNOB) <= LV_OPA_MIN &&
       lv_obj_get_style_outline_width_internal(obj, LV_PART_KNOB) <= 0 &&
       lv_obj_get_style_shadow_opa_internal(obj, LV_PART_KNOB) <= LV_OPA_MIN &&
       lv_obj_get_style_shadow_width_internal(obj, LV_PART_KNOB) <= 0) {
        return false;
    }

    lv_point_t c;
    int32_t r;
    get_center(obj, &c, &r);

    get_knob_area(obj, &c, r, area);

    int32_t knob_extra_size = knob_get_extra_size(obj);

    if(knob_extra_size > 0) {
        lv_area_increase(area, knob_extra_size, knob_extra_size);
    }

    return true;
}

static void inv_knob_area(lv_obj_t * obj)
{
    LV_ASSERT(obj != NULL);
    lv_area_t a;
    if(get_knob_inv_area(obj, &a)) lv_obj_invalidate_area(obj, &a);
}

static void get_center(const lv_obj_t * obj, lv_point_t * center, int32_t * arc_r)
{
    LV_ASSERT(obj != NULL);
    LV_ASSERT(center != NULL);
    LV_ASSERT(arc_r != NULL);

    int32_t left_bg = lv_obj_get_style_pad_left_internal(obj, LV_PART_MAIN);
    int32_t right_bg = lv_obj_get_style_pad_right_internal(obj, LV_PART_MAIN);
    int32_t top_bg = lv_obj_get_style_pad_top_internal(obj, LV_PART_MAIN);
    int32_t bottom_bg = lv_obj_get_style_pad_bottom_internal(obj, LV_PART_MAIN);

    int32_t content_w = lv_obj_get_width(obj) - left_bg - right_bg;
    int32_t content_h = lv_obj_get_height(obj) - top_bg - bottom_bg;
    int32_t r = LV_MIN(content_w, content_h) / 2;

    *arc_r = r;
    center->x = obj->coords.x1 + left_bg + content_w / 2;
    center->y = obj->coords.y1 + top_bg + content_h / 2;
}

/**
 * Get how many degrees a press can be outside of the background arc's ends.
 * It's 0 if there is no radius to measure it on.
 */
static lv_value_precise_t get_angle_tolerance(int32_t r)
{
    if(r <= 0) return 0;

    const uint32_t circumference = (uint32_t)((2U * r * 314U) / 100U);  /* Equivalent to: 2r * 3.14, avoiding floats */
    const uint32_t tolerance = (360 * lv_dpx(20U)) / circumference;
    return tolerance;
}

static lv_value_precise_t get_angle(const lv_obj_t * obj)
{
    LV_ASSERT(obj != NULL);
    lv_arc_t * arc = (lv_arc_t *)obj;
    lv_value_precise_t angle = arc->rotation;
    if(arc->type == LV_ARC_MODE_NORMAL) {
        angle += arc->indic_angle_end;
    }
    else if(arc->type == LV_ARC_MODE_REVERSE) {
        angle += arc->indic_angle_start;
    }
    else if(arc->type == LV_ARC_MODE_SYMMETRICAL) {
        lv_value_precise_t bg_end = arc->bg_angle_end;
        if(arc->bg_angle_end < arc->bg_angle_start) bg_end = arc->bg_angle_end + 360;
        lv_value_precise_t indic_end = arc->indic_angle_end;
        if(arc->indic_angle_end < arc->indic_angle_start) indic_end = arc->indic_angle_end + 360;

        const int32_t angle_midpoint = (int32_t)(arc->bg_angle_start + bg_end) / 2;
        if(arc->indic_angle_start < angle_midpoint) angle += arc->indic_angle_start;
        else if(indic_end > angle_midpoint) angle += arc->indic_angle_end;
        else angle += angle_midpoint;
    }

    return angle;
}

static void get_knob_area(lv_obj_t * obj, const lv_point_t * center, int32_t r, lv_area_t * knob_area)
{
    LV_ASSERT(obj != NULL);
    LV_ASSERT(center != NULL);
    LV_ASSERT(knob_area != NULL);

    int32_t indic_width = lv_obj_get_style_arc_width_internal(obj, LV_PART_INDICATOR);
    int32_t indic_width_half = indic_width / 2;
    r -= indic_width_half;

    r -= get_indicator_max_pad(obj);

    int32_t angle = (int32_t)get_angle(obj);
    int32_t knob_offset = lv_arc_get_knob_offset(obj);
    int32_t knob_x = (r * lv_trigo_sin(knob_offset + angle + 90)) >> LV_TRIGO_SHIFT;
    int32_t knob_y = (r * lv_trigo_sin(knob_offset + angle)) >> LV_TRIGO_SHIFT;

    int32_t left_knob = lv_obj_get_style_pad_left_internal(obj, LV_PART_KNOB);
    int32_t right_knob = lv_obj_get_style_pad_right_internal(obj, LV_PART_KNOB);
    int32_t top_knob = lv_obj_get_style_pad_top_internal(obj, LV_PART_KNOB);
    int32_t bottom_knob = lv_obj_get_style_pad_bottom_internal(obj, LV_PART_KNOB);

    knob_area->x1 = center->x + knob_x - left_knob - indic_width_half;
    knob_area->x2 = center->x + knob_x + right_knob + indic_width_half;
    knob_area->y1 = center->y + knob_y - top_knob - indic_width_half;
    knob_area->y2 = center->y + knob_y + bottom_knob + indic_width_half;
}

/**
 * Used internally to update arc angles after a value change
 * @param obj pointer to an arc object
 */
static void value_update(lv_obj_t * obj)
{
    LV_ASSERT(obj != NULL);
    lv_arc_t * arc = (lv_arc_t *)obj;

    /*If the value is still not set to any value do not update*/
    if(arc->value == VALUE_UNSET) return;

    lv_value_precise_t bg_midpoint, bg_end = arc->bg_angle_end;
    int32_t range_midpoint;
    if(arc->bg_angle_end < arc->bg_angle_start) bg_end = arc->bg_angle_end + 360;

    int32_t angle;
    switch(arc->type) {
        case LV_ARC_MODE_SYMMETRICAL:
            bg_midpoint = (arc->bg_angle_start + bg_end) / 2;
            range_midpoint = (int32_t)(arc->min_value + arc->max_value) / 2;

            if(arc->value < range_midpoint) {
                angle = lv_map(arc->value, arc->min_value, range_midpoint, (int32_t)arc->bg_angle_start, (int32_t)bg_midpoint);
                lv_arc_set_angles(obj, angle, bg_midpoint);
            }
            else {
                angle = lv_map(arc->value, range_midpoint, arc->max_value, (int32_t)bg_midpoint, (int32_t)bg_end);
                lv_arc_set_angles(obj, bg_midpoint, angle);
            }
            break;
        case LV_ARC_MODE_REVERSE:
            angle = lv_map(arc->value, arc->min_value, arc->max_value, (int32_t)bg_end, (int32_t)arc->bg_angle_start);
            lv_arc_set_angles(obj, angle, arc->bg_angle_end);
            break;
        case LV_ARC_MODE_NORMAL:
            angle = lv_map(arc->value, arc->min_value, arc->max_value, (int32_t)arc->bg_angle_start, (int32_t)bg_end);
            lv_arc_set_angles(obj, arc->bg_angle_start, angle);

            break;
        default:
            LV_LOG_WARN("Invalid mode: %d", arc->type);
            return;
    }
    arc->last_angle = angle; /*Cache angle for slew rate limiting*/
}

static int32_t knob_get_extra_size(lv_obj_t * obj)
{
    LV_ASSERT(obj != NULL);
    int32_t knob_shadow_size = 0;
    knob_shadow_size += lv_obj_get_style_shadow_width_internal(obj, LV_PART_KNOB);
    knob_shadow_size += lv_obj_get_style_shadow_spread_internal(obj, LV_PART_KNOB);
    knob_shadow_size += LV_ABS(lv_obj_get_style_shadow_offset_x_internal(obj, LV_PART_KNOB));
    knob_shadow_size += LV_ABS(lv_obj_get_style_shadow_offset_y_internal(obj, LV_PART_KNOB));

    int32_t knob_outline_size = 0;
    knob_outline_size += lv_obj_get_style_outline_width_internal(obj, LV_PART_KNOB);
    knob_outline_size += lv_obj_get_style_outline_pad_internal(obj, LV_PART_KNOB);

    return LV_MAX(knob_shadow_size, knob_outline_size);
}

/**
 * Check if angle is within arc background bounds
 *
 * In order to avoid unexpected value update of the arc value when the user clicks
 * outside of the arc background we need to check if the angle (of the clicked point)
 * is within the bounds of the background.
 *
 * A tolerance (extra room) also should be taken into consideration.
 *
 * E.g. Arc with start angle of 0° and end angle of 90°, the background is only visible in
 * that range, from 90° to 360° the background is invisible. Click in 150° should not update
 * the arc value, click within the arc angle range should.
 *
 * IMPORTANT NOTE: angle is always relative to bg_angle_start, e.g. if bg_angle_start is 30
 * and we click a bit to the left, angle is 10, not the expected 40.
 *
 * @param obj   Pointer to lv_arc
 * @param angle Angle to be checked. Is 0<=angle<=360 and relative to bg_angle_start
 * @param tolerance_deg Tolerance
 *
 * @return true if angle is within arc background bounds, false otherwise
 */
static bool lv_arc_angle_within_bg_bounds(lv_obj_t * obj, const lv_value_precise_t angle,
                                          const lv_value_precise_t tolerance_deg)
{
    LV_ASSERT(obj != NULL);
    lv_arc_t * arc = (lv_arc_t *)obj;

    lv_value_precise_t bounds_angle = arc->bg_angle_end - arc->bg_angle_start;
    if(arc->bg_angle_end == arc->bg_angle_start) return false; /*The arc has 0 deg span*/

    /* ensure the angle is in the range [0, 360) */
    while(bounds_angle < 0) bounds_angle += 360;
    while(bounds_angle >= 360) bounds_angle -= 360;

    /*Full circle*/
    if(bounds_angle == 0) bounds_angle = 360;

    /* Angle is in the bounds */
    if(angle <= bounds_angle) {
        if(angle < (bounds_angle / 2)) {
            arc->min_close = CLICK_CLOSER_TO_MIN_END;
        }
        else {
            arc->min_close = CLICK_CLOSER_TO_MAX_END;
        }
        arc->in_out = CLICK_INSIDE_BG_ANGLES;
        return true;
    }

    /* Distance between background start and end angles is less than tolerance,
     * consider the click inside the arc */
    if(360 - bounds_angle <= tolerance_deg) {
        arc->min_close = CLICK_CLOSER_TO_MIN_END;
        arc->in_out = CLICK_INSIDE_BG_ANGLES;
        return true;
    }

    /* angle is within the tolerance of the min end */
    if(360 - angle <= tolerance_deg) {
        arc->min_close = CLICK_CLOSER_TO_MIN_END;
        arc->in_out = CLICK_OUTSIDE_BG_ANGLES;
        return true;
    }

    /* angle is within the tolerance of the max end */
    if(angle <= bounds_angle + tolerance_deg) {
        arc->min_close = CLICK_CLOSER_TO_MAX_END;
        arc->in_out = CLICK_OUTSIDE_BG_ANGLES;
        return true;
    }

    return false;
}

static int32_t get_indicator_max_pad(lv_obj_t * obj)
{
    LV_ASSERT(obj != NULL);
    int32_t left_indic = lv_obj_get_style_pad_left_internal(obj, LV_PART_INDICATOR);
    int32_t right_indic = lv_obj_get_style_pad_right_internal(obj, LV_PART_INDICATOR);
    int32_t top_indic = lv_obj_get_style_pad_top_internal(obj, LV_PART_INDICATOR);
    int32_t bottom_indic = lv_obj_get_style_pad_bottom_internal(obj, LV_PART_INDICATOR);
    return LV_MAX4(left_indic, right_indic, top_indic, bottom_indic);
}

#if LV_USE_OBSERVER

static void arc_value_changed_event_cb(lv_event_t * e)
{
    LV_ASSERT(e != NULL);
    lv_obj_t * arc = lv_event_get_current_target(e);
    lv_subject_t * subject = lv_event_get_user_data(e);

    LV_ASSERT(arc != NULL);
    LV_ASSERT(subject != NULL);
    LV_ASSERT(subject->type == LV_SUBJECT_TYPE_INT || subject->type == LV_SUBJECT_TYPE_FLOAT);

    if(subject->type == LV_SUBJECT_TYPE_INT) {
        lv_subject_set_int(subject, lv_arc_get_value(arc));
    }
#if LV_USE_FLOAT
    else {
        lv_subject_set_float(subject, (float)lv_arc_get_value(arc));
    }
#endif
}

static void arc_value_observer_cb(lv_observer_t * observer, lv_subject_t * subject)
{
    LV_ASSERT(observer != NULL);
    LV_ASSERT(observer->target != NULL);
    LV_ASSERT(subject != NULL);
    LV_ASSERT(subject->type == LV_SUBJECT_TYPE_INT || subject->type == LV_SUBJECT_TYPE_FLOAT);
    if(subject->type == LV_SUBJECT_TYPE_INT) {
        lv_arc_set_value(observer->target, subject->value.num);
    }
#if LV_USE_FLOAT
    else {
        lv_arc_set_value(observer->target, (int32_t)subject->value.float_v);
    }
#endif
}

#endif /*LV_USE_OBSERVER*/

#endif
