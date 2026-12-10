/**
 * @file lv_draw_dave2d.h
 *
 */

#ifndef LV_DRAW_DAVE2D_H
#define LV_DRAW_DAVE2D_H

#ifdef __cplusplus
extern "C" {
#endif

/*********************
 *      INCLUDES
 *********************/
#include "../../../lvgl_public.h"
#if LV_USE_DRAW_DAVE2D
#include "../../lv_draw_private.h"
#include "../../lv_draw_buf_private.h"
#include <bsp_api.h>
#include <dave_driver.h>

#if LV_USE_FLOAT

/* We need to redefine some of D2 fixed point math macros to deal with lv_precise_t being float now */
#undef D2_FIX4
#undef D2_INT4
#undef D2_FLOOR4
#undef D2_CEIL4
#undef D2_FRAC4
#undef D2_FIX16
#undef D2_INT16
#undef D2_FLOOR16
#undef D2_CEIL16
#undef D2_FRAC16

#define D2_FIX4(x)      (((int32_t)(x)) << 4)
#define D2_INT4(x)      (((int32_t)(x))(x) >> 4)
#define D2_FLOOR4(x)    (((int32_t)(x))((d2_u32)(x)) & ~15u)
#define D2_CEIL4(x)     ((((d2_u32)(x)) + 15u) & ~15u)
#define D2_FRAC4(x)     (((d2_u32)(x)) & 15u)
#define D2_FIX16(x)     (((int32_t)(x)) << 16)
#define D2_INT16(x)     (((int32_t)(x)) >> 16)
#define D2_FLOOR16(x)   (((d2_u32)(x)) & ~65535u)
#define D2_CEIL16(x)    ((((d2_u32)(x)) + 65535u) & ~65535u)
#define D2_FRAC16(x)    (((d2_u32)(x)) & 65535u)

/* It also should be included here before the other LVGL Dave2D files */
#endif

#include "lv_draw_dave2d_utils.h"


/*********************
 *      DEFINES
 *********************/

/**********************
 *      TYPEDEFS
 **********************/

typedef struct {
    lv_draw_unit_t base_unit;
    lv_draw_buf_interface_t buf_ifc;    /**< The unit's buffer interface; `base_unit.buf_ifc` points here */
    d2_device * d2_handle;
    d2_renderbuffer * renderbuffer;
    d2_renderbuffer * label_renderbuffer;

#if LV_USE_OS
    lv_mutex_t * pd2Mutex;
#endif
} lv_draw_dave2d_unit_t;

/**********************
 * GLOBAL PROTOTYPES
 **********************/

void lv_draw_dave2d_init(void);

void lv_draw_dave2d_image(lv_draw_unit_t * draw_unit, lv_layer_t * layer, const lv_area_t * clip_area,
                          const lv_draw_image_dsc_t * draw_dsc, const lv_area_t * coords);

void lv_draw_dave2d_fill(lv_draw_unit_t * draw_unit, lv_layer_t * layer, const lv_area_t * clip_area,
                         const lv_draw_fill_dsc_t * dsc, const lv_area_t * coords);

void lv_draw_dave2d_border(lv_draw_unit_t * draw_unit, lv_layer_t * layer, const lv_area_t * clip_area,
                           const lv_draw_border_dsc_t * dsc, const lv_area_t * coords);

void lv_draw_dave2d_box_shadow(lv_draw_unit_t * draw_unit, lv_layer_t * layer, const lv_area_t * clip_area,
                               const lv_draw_box_shadow_dsc_t * dsc, const lv_area_t * coords);

void lv_draw_dave2d_label(lv_draw_unit_t * draw_unit, lv_layer_t * layer, const lv_area_t * clip_area,
                          const lv_draw_label_dsc_t * dsc, const lv_area_t * coords);

void lv_draw_dave2d_arc(lv_draw_unit_t * draw_unit, lv_layer_t * layer, const lv_area_t * clip_area,
                        const lv_draw_arc_dsc_t * dsc, const lv_area_t * coords);

void lv_draw_dave2d_line(lv_layer_t * layer, const lv_area_t * clip_area,
                         const lv_draw_line_dsc_t * dsc, void * user_data);

void lv_draw_dave2d_layer(lv_draw_unit_t * draw_unit, lv_layer_t * layer, const lv_area_t * clip_area,
                          const lv_draw_image_dsc_t * draw_dsc, const lv_area_t * coords);

void lv_draw_dave2d_triangle(lv_draw_unit_t * draw_unit, lv_layer_t * layer, const lv_area_t * clip_area,
                             const lv_draw_triangle_dsc_t * dsc);

void lv_draw_dave2d_mask_rect(lv_draw_unit_t * draw_unit, lv_layer_t * layer, const lv_area_t * clip_area,
                              const lv_draw_mask_rect_dsc_t * dsc);

/*Draw the 4 rounded corners, solid if ring_w is 0, else rings of ring_w width*/
void lv_draw_dave2d_render_corners(d2_device * d2, const lv_area_t * area, int32_t r, int32_t ring_w,
                                   const lv_area_t * clip);

void lv_draw_dave2d_render_rounded_box(d2_device * d2, const lv_area_t * area, int32_t r, const lv_area_t * clip);

void lv_draw_dave2d_transform(lv_draw_unit_t * draw_unit, const lv_area_t * dest_area, const void * src_buf,
                              int32_t src_w, int32_t src_h, int32_t src_stride,
                              const lv_draw_image_dsc_t * draw_dsc, const lv_draw_image_sup_t * sup, lv_color_format_t cf, void * dest_buf);

/***********************
 * GLOBAL VARIABLES
 ***********************/

/**
 * Set up the draw buffer interface of the Dave2D draw unit.
 * @param u     the Dave2D draw unit
 */
void lv_draw_buf_dave2d_init_interface(lv_draw_dave2d_unit_t * u);

/**********************
 *      MACROS
 **********************/

#endif /*LV_USE_DRAW_DAVE2D*/

#ifdef __cplusplus
} /*extern "C"*/
#endif

#endif /*LV_DRAW_DAVE2D_H*/
