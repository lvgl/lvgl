/**
 * @file lv_draw_nanovg_vector.c
 *
 */

/*********************
 *      INCLUDES
 *********************/

#include "lv_draw_nanovg_private.h"

#if LV_USE_DRAW_NANOVG && LV_USE_VECTOR_GRAPHIC

#include "lv_nanovg_utils.h"
#include "lv_nanovg_image_cache.h"
#include "../lv_draw_vector_private.h"
#include "../../image/lv_image_decoder_private.h"
#include <float.h>
#include <math.h>

/*********************
*      DEFINES
*********************/

#define OPA_MIX(opa1, opa2) LV_UDIV255((opa1) * (opa2))

/**********************
*      TYPEDEFS
**********************/

/*The number of the segments a curve is split into to get the area of a contour*/
#define CURVE_AREA_STEPS 8

/*Tracks the signed area of the contour that is being appended to the NanoVG path*/
typedef struct {
    lv_fpoint_t first;
    lv_fpoint_t prev;
    float area;
    bool open;
} contour_tracker_t;

/**********************
*  STATIC PROTOTYPES
**********************/

static void task_draw_cb(void * ctx, const lv_vector_path_t * path, const lv_vector_path_ctx_t * dsc);
static void lv_path_to_nvg(NVGcontext * ctx, const lv_vector_path_t * src, lv_fpoint_t * offset, bool nonzero);
static float lv_path_main_area(const lv_vector_path_t * src);
static void tracker_begin(contour_tracker_t * t, const lv_fpoint_t * p);
static void tracker_add(contour_tracker_t * t, const lv_fpoint_t * p);
static void tracker_quad(contour_tracker_t * t, const lv_fpoint_t * c, const lv_fpoint_t * p);
static void tracker_cubic(contour_tracker_t * t, const lv_fpoint_t * c1, const lv_fpoint_t * c2, const lv_fpoint_t * p);
static float tracker_end(contour_tracker_t * t);
static void end_contour(NVGcontext * ctx, contour_tracker_t * t, float main_area);
static enum NVGcompositeOperation lv_blend_to_nvg(lv_vector_blend_t blend);
static enum NVGwinding lv_fill_to_nvg(lv_vector_fill_t fill_rule);

/**********************
*  STATIC VARIABLES
**********************/

/**********************
*      MACROS
**********************/

/**********************
*   GLOBAL FUNCTIONS
**********************/

void lv_draw_nanovg_vector(lv_draw_unit_t * draw_unit, lv_layer_t * layer, const lv_area_t * clip_area,
                           const lv_draw_vector_dsc_t * dsc)
{
    LV_PROFILER_DRAW_BEGIN;
    LV_UNUSED(layer);
    LV_UNUSED(clip_area);
    if(dsc->task_list == NULL) {
        LV_PROFILER_DRAW_END;
        return;
    }

    lv_layer_t * dsc_layer = dsc->base.layer;
    if(dsc_layer->draw_buf == NULL) {
        LV_PROFILER_DRAW_END;
        return;
    }

    lv_draw_nanovg_unit_t * u = (lv_draw_nanovg_unit_t *)draw_unit;

    nvgGlobalAlpha(u->vg, dsc->opa / (float)LV_OPA_COVER);

    lv_vector_for_each_task(dsc->task_list, task_draw_cb, u);
    LV_PROFILER_DRAW_END;
}

/**********************
*   STATIC FUNCTIONS
**********************/

static NVGcolor lv_color32_to_nvg(lv_color32_t color, lv_opa_t opa)
{
    uint8_t a = LV_UDIV255(color.alpha * opa);
    return nvgRGBA(color.red, color.green, color.blue, a);
}

static void draw_fill(lv_draw_nanovg_unit_t * u, const lv_vector_fill_dsc_t * fill_dsc, const lv_fpoint_t * offset,
                      enum NVGcompositeOperation comp_op)
{
    LV_PROFILER_DRAW_BEGIN;

    const enum NVGwinding winding = lv_fill_to_nvg(fill_dsc->fill_rule);

    /*The fill matrix is for the paint only: keep it out of the stroke*/
    nvgSave(u->vg);

    switch(fill_dsc->style) {
        case LV_VECTOR_DRAW_STYLE_SOLID: {
                lv_nanovg_fill(u->vg, winding, comp_op, lv_color32_to_nvg(fill_dsc->color, fill_dsc->opa));
            }
            break;
        case LV_VECTOR_DRAW_STYLE_PATTERN: {
                const lv_draw_image_dsc_t * img_dsc = &fill_dsc->img_dsc;
                lv_image_header_t header;
                int image_flags = NVG_IMAGE_CLAMP_TO_BORDER;
                int image_handle = lv_nanovg_image_cache_get_handle(u, img_dsc->src, &image_flags, &header);
                if(image_handle < 0) {
                    break;
                }

                /*The bounding box offset comes before the fill matrix, so it isn't scaled by it*/
                if(fill_dsc->fill_units == LV_VECTOR_FILL_UNITS_OBJECT_BOUNDING_BOX) {
                    nvgTranslate(u->vg, offset->x, offset->y);
                }
                lv_nanovg_transform(u->vg, &fill_dsc->matrix);

                NVGpaint paint = nvgImagePattern(u->vg, 0, 0, header.w, header.h, 0, image_handle,
                                                 img_dsc->opa / (float)LV_OPA_COVER);

                nvgFillPaint(u->vg, paint);
                nvgFill(u->vg);
            }
            break;
        case LV_VECTOR_DRAW_STYLE_GRADIENT: {
                lv_nanovg_transform(u->vg, &fill_dsc->matrix);
                lv_nanovg_draw_grad(u->vg, &fill_dsc->gradient, winding, comp_op);
            }
            break;
        default:
            LV_LOG_WARN("unsupported style: %d", fill_dsc->style);
            break;
    }

    nvgRestore(u->vg);

    LV_PROFILER_DRAW_END;
}

static void draw_stroke(lv_draw_nanovg_unit_t * u, const lv_vector_stroke_dsc_t * stroke_dsc)
{
    LV_PROFILER_DRAW_BEGIN;

    lv_nanovg_transform(u->vg, &stroke_dsc->matrix);

    nvgStrokeColor(u->vg, lv_color32_to_nvg(stroke_dsc->color, stroke_dsc->opa));
    nvgStrokeWidth(u->vg, stroke_dsc->width);

    switch(stroke_dsc->style) {
        case LV_VECTOR_DRAW_STYLE_SOLID:
            break;

        case LV_VECTOR_DRAW_STYLE_GRADIENT: {
                NVGpaint paint;
                if(!lv_nanovg_grad_to_paint(u->vg, &stroke_dsc->gradient, &paint)) {
                    LV_PROFILER_DRAW_END;
                    return;
                }
                nvgStrokePaint(u->vg, paint);
            }
            break;

        default:
            LV_LOG_WARN("unsupported style: %d", stroke_dsc->style);
            break;
    }

    nvgStroke(u->vg);

    LV_PROFILER_DRAW_END;
}

static void task_draw_cb(void * ctx, const lv_vector_path_t * path, const lv_vector_path_ctx_t * dsc)
{
    LV_PROFILER_DRAW_BEGIN;
    lv_draw_nanovg_unit_t * u = ctx;

    /* clear area */
    if(!path) {
        NVGcolor c = lv_color32_to_nvg(dsc->fill_dsc.color, dsc->fill_dsc.opa);
        nvgBeginPath(u->vg);
        lv_nanovg_path_append_area(u->vg, &dsc->scissor_area);
        lv_nanovg_fill(u->vg, NVG_CCW, NVG_COPY, c);
        LV_PROFILER_DRAW_END;
        return;
    }

    if(dsc->fill_dsc.opa == LV_OPA_TRANSP && dsc->stroke_dsc.opa == LV_OPA_TRANSP) {
        LV_LOG_TRACE("Full transparent, no need to draw");
        LV_PROFILER_DRAW_END;
        return;
    }

    nvgSave(u->vg);
    /*Set the scissor before the transform, nvgScissor() is transformed by the current matrix*/
    lv_nanovg_set_clip_area(u->vg, &dsc->scissor_area);
    lv_nanovg_transform(u->vg, &dsc->matrix);

    lv_fpoint_t offset = {0, 0};
    lv_path_to_nvg(u->vg, path, &offset, dsc->fill_dsc.fill_rule == LV_VECTOR_FILL_NONZERO);

    const enum NVGcompositeOperation comp_op = lv_blend_to_nvg(dsc->blend_mode);
    nvgGlobalCompositeOperation(u->vg, comp_op);

    if(dsc->fill_dsc.opa) {
        draw_fill(u, &dsc->fill_dsc, &offset, comp_op);
    }

    if(dsc->stroke_dsc.opa) {
        draw_stroke(u, &dsc->stroke_dsc);
    }

    nvgRestore(u->vg);

    LV_PROFILER_DRAW_END;
}

static void lv_path_to_nvg(NVGcontext * ctx, const lv_vector_path_t * src, lv_fpoint_t * offset, bool nonzero)
{
    LV_PROFILER_DRAW_BEGIN;

    float min_x = FLT_MAX;
    float min_y = FLT_MAX;
    float max_x = -FLT_MAX;
    float max_y = -FLT_MAX;

#define CMP_BOUNDS(point)                           \
    do {                                            \
        if((point)->x < min_x) min_x = (point)->x;  \
        if((point)->y < min_y) min_y = (point)->y;  \
        if((point)->x > max_x) max_x = (point)->x;  \
        if((point)->y > max_y) max_y = (point)->y;  \
    } while(0)

    const lv_vector_path_op_t * ops = lv_array_front(&src->ops);
    const lv_fpoint_t * point = lv_array_front(&src->points);
    const uint32_t op_size = lv_array_size(&src->ops);

    /* NanoVG forces every sub-path to the winding set with nvgPathWinding() (counter-clockwise by default)
     * before it fills. A contour that goes in the opposite direction, like the inside of an "O" in a glyph,
     * would be reversed and filled too, but with the non-zero rule it has to be a hole.
     * So set the winding of each contour: the same direction as the biggest contour is solid (counter-clockwise),
     * the opposite direction is a hole (clockwise).
     * The even-odd rule doesn't use it, it's set for the last sub-path by lv_fill_to_nvg(). */
    const float main_area = nonzero ? lv_path_main_area(src) : 0.0f;
    contour_tracker_t tracker;
    lv_memzero(&tracker, sizeof(tracker));

    nvgBeginPath(ctx);

    for(uint32_t i = 0; i < op_size; i++) {
        switch(ops[i]) {
            case LV_VECTOR_PATH_OP_MOVE_TO: {
                    if(nonzero) {
                        end_contour(ctx, &tracker, main_area);
                        tracker_begin(&tracker, point);
                    }
                    nvgMoveTo(ctx, point->x, point->y);
                    CMP_BOUNDS(point);
                    point++;
                }
                break;
            case LV_VECTOR_PATH_OP_LINE_TO: {
                    if(nonzero) tracker_add(&tracker, point);
                    nvgLineTo(ctx, point->x, point->y);
                    CMP_BOUNDS(point);
                    point++;
                }
                break;
            case LV_VECTOR_PATH_OP_QUAD_TO: {
                    if(nonzero) tracker_quad(&tracker, &point[0], &point[1]);
                    nvgQuadTo(ctx, point[0].x, point[0].y, point[1].x, point[1].y);
                    CMP_BOUNDS(&point[0]);
                    CMP_BOUNDS(&point[1]);
                    point += 2;
                }
                break;
            case LV_VECTOR_PATH_OP_CUBIC_TO: {
                    if(nonzero) tracker_cubic(&tracker, &point[0], &point[1], &point[2]);
                    nvgBezierTo(ctx, point[0].x, point[0].y, point[1].x, point[1].y, point[2].x, point[2].y);
                    CMP_BOUNDS(&point[0]);
                    CMP_BOUNDS(&point[1]);
                    CMP_BOUNDS(&point[2]);
                    point += 3;
                }
                break;
            case LV_VECTOR_PATH_OP_CLOSE: {
                    nvgClosePath(ctx);
                    if(nonzero) end_contour(ctx, &tracker, main_area);
                }
                break;
            default:
                LV_LOG_WARN("unknown op: %d", ops[i]);
                break;
        }
    }

    if(nonzero) end_contour(ctx, &tracker, main_area);

    offset->x = lroundf(min_x);
    offset->y = lroundf(min_y);
    LV_PROFILER_DRAW_END;
}

static void tracker_begin(contour_tracker_t * t, const lv_fpoint_t * p)
{
    t->first = *p;
    t->prev = *p;
    t->area = 0.0f;
    t->open = true;
}

static void tracker_add(contour_tracker_t * t, const lv_fpoint_t * p)
{
    if(!t->open) {
        tracker_begin(t, p);
        return;
    }

    t->area += (t->prev.x * p->y - p->x * t->prev.y) * 0.5f;
    t->prev = *p;
}

/*Add a quadratic curve, split into segments so that the area is the one of the curve and not of its control points*/
static void tracker_quad(contour_tracker_t * t, const lv_fpoint_t * c, const lv_fpoint_t * p)
{
    if(!t->open) {
        tracker_begin(t, p);
        return;
    }

    const lv_fpoint_t p0 = t->prev;
    for(int32_t i = 1; i <= CURVE_AREA_STEPS; i++) {
        const float s = (float)i / CURVE_AREA_STEPS;
        const float u = 1.0f - s;
        const lv_fpoint_t pt = {
            u * u * p0.x + 2.0f * u * s * c->x + s * s * p->x,
            u * u * p0.y + 2.0f * u * s * c->y + s * s * p->y,
        };
        tracker_add(t, &pt);
    }
}

/*Add a cubic curve, see tracker_quad()*/
static void tracker_cubic(contour_tracker_t * t, const lv_fpoint_t * c1, const lv_fpoint_t * c2, const lv_fpoint_t * p)
{
    if(!t->open) {
        tracker_begin(t, p);
        return;
    }

    const lv_fpoint_t p0 = t->prev;
    for(int32_t i = 1; i <= CURVE_AREA_STEPS; i++) {
        const float s = (float)i / CURVE_AREA_STEPS;
        const float u = 1.0f - s;
        const float w0 = u * u * u;
        const float w1 = 3.0f * u * u * s;
        const float w2 = 3.0f * u * s * s;
        const float w3 = s * s * s;
        const lv_fpoint_t pt = {
            w0 * p0.x + w1 * c1->x + w2 * c2->x + w3 * p->x,
            w0 * p0.y + w1 * c1->y + w2 * c2->y + w3 * p->y,
        };
        tracker_add(t, &pt);
    }
}

/*Close the contour and return its signed area*/
static float tracker_end(contour_tracker_t * t)
{
    t->area += (t->prev.x * t->first.y - t->first.x * t->prev.y) * 0.5f;
    t->open = false;
    return t->area;
}

/*Set the winding of the contour that was just appended, see lv_path_to_nvg()*/
static void end_contour(NVGcontext * ctx, contour_tracker_t * t, float main_area)
{
    if(!t->open) return;

    const float area = tracker_end(t);
    nvgPathWinding(ctx, area * main_area >= 0.0f ? NVG_CCW : NVG_CW);
}

/*Get the signed area of the contour with the biggest area*/
static float lv_path_main_area(const lv_vector_path_t * src)
{
    const lv_vector_path_op_t * ops = lv_array_front(&src->ops);
    const lv_fpoint_t * point = lv_array_front(&src->points);
    const uint32_t op_size = lv_array_size(&src->ops);

    float main_area = 0.0f;
    contour_tracker_t t;
    lv_memzero(&t, sizeof(t));

    for(uint32_t i = 0; i < op_size; i++) {
        uint32_t point_cnt = 0;
        switch(ops[i]) {
            case LV_VECTOR_PATH_OP_MOVE_TO:
                if(t.open) {
                    const float area = tracker_end(&t);
                    if(LV_ABS(area) > LV_ABS(main_area)) main_area = area;
                }
                tracker_begin(&t, point);
                point_cnt = 1;
                break;
            case LV_VECTOR_PATH_OP_LINE_TO:
                tracker_add(&t, point);
                point_cnt = 1;
                break;
            case LV_VECTOR_PATH_OP_QUAD_TO:
                tracker_quad(&t, &point[0], &point[1]);
                point_cnt = 2;
                break;
            case LV_VECTOR_PATH_OP_CUBIC_TO:
                tracker_cubic(&t, &point[0], &point[1], &point[2]);
                point_cnt = 3;
                break;
            case LV_VECTOR_PATH_OP_CLOSE:
                if(t.open) {
                    const float area = tracker_end(&t);
                    if(LV_ABS(area) > LV_ABS(main_area)) main_area = area;
                }
                break;
            default:
                break;
        }
        point += point_cnt;
    }

    if(t.open) {
        const float area = tracker_end(&t);
        if(LV_ABS(area) > LV_ABS(main_area)) main_area = area;
    }

    return main_area;
}

static enum NVGcompositeOperation lv_blend_to_nvg(lv_vector_blend_t blend)
{
    switch(blend) {
        case LV_VECTOR_BLEND_SRC_OVER:
            return NVG_SOURCE_OVER;
        case LV_VECTOR_BLEND_SRC_IN:
            return NVG_SOURCE_IN;
        case LV_VECTOR_BLEND_DST_OVER:
            return NVG_DESTINATION_OVER;
        case LV_VECTOR_BLEND_DST_IN:
            return NVG_DESTINATION_IN;
        case LV_VECTOR_BLEND_NONE:
            return NVG_COPY;
        default:
            LV_LOG_INFO("Unknown supported blend mode: %d", blend);
            return NVG_SOURCE_OVER;
    }
}

static enum NVGwinding lv_fill_to_nvg(lv_vector_fill_t fill_rule)
{
    switch(fill_rule) {
        case LV_VECTOR_FILL_NONZERO:
            /*The winding of each contour was set by lv_path_to_nvg(), don't override the last one*/
            return LV_NANOVG_WINDING_KEEP;
        case LV_VECTOR_FILL_EVENODD:
            return NVG_CW;
        default:
            LV_LOG_WARN("Unknown supported fill rule: %d", fill_rule);
            return LV_NANOVG_WINDING_KEEP;
    }
}

#endif /* LV_USE_DRAW_NANOVG */
