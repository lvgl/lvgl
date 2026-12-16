#include "lv_draw_dave2d.h"
#if LV_USE_DRAW_DAVE2D

#include "../../../misc/lv_area_private.h"

/*D/AVE 2D coordinates are pixel centers. Ring 1/2 px wider, middle 1/8 px out: closest to the SW renderer*/
#define ARC_POS(v)                      ((d2_point)(D2_FIX4(v) - D2_FIX4(1) / 2))
#define ARC_RING_WIDTH(w)               ((d2_width)(D2_FIX4(w) + D2_FIX4(1) / 2))
#define ARC_RING_RADIUS(r, w)           ((d2_width)(D2_FIX4(r) - D2_FIX4(w) / 2 + D2_FIX4(1) / 8))

/*Half a disc outside the arc's straight end. Radius 1/16 px larger: closest to the SW renderer*/
static void render_round_end(d2_device * d2, const lv_point_t * centre, int32_t sin_a, int32_t cos_a,
                             d2_width ring_r, d2_width ring_w, d2_s32 outer_x, d2_s32 outer_y)
{
    d2_point x = (d2_point)(ARC_POS(centre->x) + ((ring_r * cos_a) >> LV_TRIGO_SHIFT));
    d2_point y = (d2_point)(ARC_POS(centre->y) + ((ring_r * sin_a) >> LV_TRIGO_SHIFT));

    d2_s32 result = d2_renderwedge(d2, x, y, (d2_width)(ring_w / 2 + 1), 0, outer_x, outer_y, outer_x, outer_y,
                                   d2_edge0_shared | d2_edge1_shared);
    LV_ASSERT(D2_OK == result);
    LV_UNUSED(result);
}

void lv_draw_dave2d_arc(lv_draw_unit_t * draw_unit, lv_layer_t * layer, const lv_area_t * clip_area,
                        const lv_draw_arc_dsc_t * dsc, const lv_area_t * coords)
{

    uint32_t                flags = 0;
    int32_t sin_start;
    int32_t cos_start;
    int32_t sin_end;
    int32_t cos_end;
    d2_s32 result;
    lv_area_t clipped_area;
    lv_area_t buffer_area;
    lv_point_t arc_centre;
    int32_t x;
    int32_t y;
    lv_draw_dave2d_unit_t * u = (lv_draw_dave2d_unit_t *)draw_unit;
    int32_t width = LV_MIN(dsc->width, dsc->radius);

    if(!lv_area_intersect(&clipped_area, coords, clip_area)) return;

    x = 0 - layer->buf_area.x1;
    y = 0 - layer->buf_area.y1;

    buffer_area = layer->buf_area;

    arc_centre = dsc->center;
    arc_centre.x = arc_centre.x - buffer_area.x1;
    arc_centre.y = arc_centre.y - buffer_area.y1;

    lv_area_move(&clipped_area, x, y);
    lv_area_move(&buffer_area, x, y);

    //
    // If both angles are equal (e.g. 0 and 0 or 180 and 180) nothing has to be done
    //
    if(dsc->start_angle == dsc->end_angle) {
        return;                      // Nothing to do, no angle - no arc
    }

#if LV_USE_OS
    lv_result_t  status;
    status = lv_mutex_lock(u->pd2Mutex);
    LV_ASSERT(LV_RESULT_OK == status);
#endif

    //
    // Generate render operations
    //
    d2_framebuffer_from_layer(u->d2_handle, layer);

    d2_u8 current_alpha = d2_getalpha(u->d2_handle);
    d2_setalpha(u->d2_handle, dsc->opa);

    d2_setcolor(u->d2_handle, 0, lv_draw_dave2d_lv_colour_to_d2_colour(dsc->color));

    result = d2_cliprect(u->d2_handle, (d2_border)clipped_area.x1, (d2_border)clipped_area.y1, (d2_border)clipped_area.x2,
                         (d2_border)clipped_area.y2);
    LV_ASSERT(D2_OK == result);

    if(360 <= LV_ABS(dsc->start_angle - dsc->end_angle)) {
        d2_rendercircle(u->d2_handle,
                        ARC_POS(arc_centre.x),
                        ARC_POS(arc_centre.y),
                        ARC_RING_RADIUS(dsc->radius, width),
                        ARC_RING_WIDTH(width));
    }
    else { //An ARC, not a full circle
        //
        // If the difference between both is larger than 180 degrees we must use the concave flag
        //
        /** Set d2_wf_concave flag if the pie object to draw is concave shape. */
        if((LV_ABS(dsc->start_angle - dsc->end_angle) > 180) || ((dsc->end_angle < dsc->start_angle) &&
                                                                 (LV_ABS(dsc->start_angle - (dsc->end_angle + 360)) > 180))) {
            flags = d2_wf_concave;
        }
        else {
            flags = 0;
        }

        sin_start = lv_trigo_sin((int16_t)dsc->start_angle);
        cos_start = lv_trigo_cos((int16_t)dsc->start_angle);

        sin_end   = lv_trigo_sin((int16_t)dsc->end_angle);
        cos_end   = lv_trigo_cos((int16_t)dsc->end_angle);

        bool draw_arc;
        lv_area_t arc_area;
        lv_area_t clip_arc;
        lv_point_t start_point;
        lv_point_t end_point;

        start_point.x = arc_centre.x + (int16_t)(((dsc->radius) * cos_start) >> LV_TRIGO_SHIFT);
        start_point.y = arc_centre.y + (int16_t)(((dsc->radius) * sin_start) >> LV_TRIGO_SHIFT);

        end_point.x = arc_centre.x + (int16_t)(((dsc->radius) * cos_end) >> LV_TRIGO_SHIFT);
        end_point.y = arc_centre.y + (int16_t)(((dsc->radius) * sin_end) >> LV_TRIGO_SHIFT);

        arc_area.x1 = LV_MIN3(start_point.x, end_point.x, arc_centre.x);
        arc_area.y1 = LV_MIN3(start_point.y, end_point.y, arc_centre.y);

        arc_area.x2 = LV_MAX3(start_point.x, end_point.x, arc_centre.x);
        arc_area.y2 = LV_MAX3(start_point.y, end_point.y, arc_centre.y);

        /* 0 degrees */
        if((dsc->end_angle < dsc->start_angle) || ((dsc->start_angle < 360) && (dsc->end_angle > 360))) {
            arc_area.x2 = arc_centre.x + dsc->radius;
        }

        /* 90 degrees */
        if(((dsc->end_angle > 90) && (dsc->start_angle < 90)) || ((dsc->start_angle < 90) &&
                                                                  (dsc->end_angle < dsc->start_angle))) {
            arc_area.y2 = arc_centre.y + dsc->radius;
        }

        /* 180 degrees */
        if(((dsc->end_angle > 180) && (dsc->start_angle < 180)) || ((dsc->start_angle < 180) &&
                                                                    (dsc->end_angle < dsc->start_angle))) {
            arc_area.x1 = arc_centre.x - dsc->radius;
        }

        /* 270 degrees */
        if(((dsc->end_angle > 270) && (dsc->start_angle < 270)) || ((dsc->start_angle < 270) &&
                                                                    (dsc->end_angle < dsc->start_angle))) {
            arc_area.y1 = arc_centre.y - dsc->radius;
        }

        draw_arc = lv_area_intersect(&clip_arc, &arc_area, &clipped_area);

        if(draw_arc) {
            d2_width ring_r = ARC_RING_RADIUS(dsc->radius, width);
            d2_width ring_w = ARC_RING_WIDTH(width);

            /*A rounded arc's straight ends are shared with its round ends*/
            if(dsc->rounded) {
                flags |= d2_edge0_shared | d2_edge1_shared;
            }

            result = d2_renderwedge(u->d2_handle,
                                    ARC_POS(arc_centre.x),
                                    ARC_POS(arc_centre.y),
                                    ring_r,
                                    ring_w,
                                    -(d2_s32)(sin_start << 1),
                                    (d2_s32)(cos_start << 1),
                                    (d2_s32)(sin_end << 1),
                                    -(d2_s32)(cos_end << 1),
                                    flags);
            LV_ASSERT(D2_OK == result);

            if(dsc->rounded) {
                /*The wedge's normals point into the arc, the round ends' out of it*/
                render_round_end(u->d2_handle, &arc_centre, sin_start, cos_start, ring_r, ring_w,
                                 (d2_s32)(sin_start << 1), -(d2_s32)(cos_start << 1));
                render_round_end(u->d2_handle, &arc_centre, sin_end, cos_end, ring_r, ring_w,
                                 -(d2_s32)(sin_end << 1), (d2_s32)(cos_end << 1));
            }
        }
    }

    d2_setalpha(u->d2_handle, current_alpha);

#if LV_USE_OS
    status = lv_mutex_unlock(u->pd2Mutex);
    LV_ASSERT(LV_RESULT_OK == status);
#endif
}

#endif /*LV_USE_DRAW_DAVE2D*/
