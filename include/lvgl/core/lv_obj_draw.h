/**
 * @file lv_obj_draw.h
 *
 */

#ifndef LV_OBJ_DRAW_H
#define LV_OBJ_DRAW_H

#ifdef __cplusplus
extern "C" {
#endif

/*********************
 *      INCLUDES
 *********************/
#include "../lv_types.h"
#include "../draw/lv_draw_rect.h"
#include "../draw/lv_draw_label.h"
#include "../draw/lv_draw_image.h"
#include "../draw/lv_draw_line.h"
#include "../draw/lv_draw_arc.h"
#include "../draw/lv_draw_triangle.h"
#include "../draw/lv_draw_mesh.h"
#include "lv_anim_mesh.h"
#include "../draw/lv_draw_blur.h"
#include "lv_obj_style.h"

/*********************
 *      DEFINES
 *********************/

/**********************
 *      TYPEDEFS
 **********************/

/** Store the type of layer required to render a widget.*/
typedef enum {
    /**No layer is needed. */
    LV_LAYER_TYPE_NONE,

    /**Simple layer means that the layer can be rendered in chunks.
     * For example with opa_layered = 140 it's possible to render only 10 lines
     * from the layer. When it's ready go to the next 10 lines.
     * It avoids large memory allocations for the layer buffer.
     * The buffer size for a chunk can be set by `LV_DRAW_LAYER_SIMPLE_BUF_SIZE` in lv_conf.h.*/
    LV_LAYER_TYPE_SIMPLE,

    /**The widget is transformed and cannot be rendered in chunks.
     * It's because - due to the transformations -  pixel outside of
     * a given area will also contribute to the final image.
     * In this case there is no limitation on the buffer size.
     * LVGL will allocate as large buffer as needed to render the transformed area.*/
    LV_LAYER_TYPE_TRANSFORM,
} lv_layer_type_t;

/**********************
 * GLOBAL PROTOTYPES
 **********************/

/**
 * Initialize a rectangle draw descriptor from an object's styles in its current state
 * @param obj       pointer to an object
 * @param part      part of the object, e.g. `LV_PART_MAIN`, `LV_PART_SCROLLBAR`, `LV_PART_KNOB`, etc
 * @param draw_dsc  the descriptor to initialize.
 *                  If an `..._opa` field is set to `LV_OPA_TRANSP` the related properties won't be initialized.
 *                  Should be initialized with `lv_draw_rect_dsc_init(draw_dsc)`.
 * @note Only the relevant fields will be set.
 *       E.g. if `border width == 0` the other border properties won't be evaluated.
 */
void lv_obj_init_draw_rect_dsc(lv_obj_t * obj, lv_part_t part, lv_draw_rect_dsc_t * draw_dsc);

/**
 * Initialize a label draw descriptor from an object's styles in its current state
 * @param obj       pointer to an object
 * @param part      part of the object, e.g. `LV_PART_MAIN`, `LV_PART_SCROLLBAR`, `LV_PART_KNOB`, etc
 * @param draw_dsc  the descriptor to initialize.
 *                  If the `opa` field is set to or the property is equal to `LV_OPA_TRANSP` the rest won't be initialized.
 *                  Should be initialized with `lv_draw_label_dsc_init(draw_dsc)`.
 */
void lv_obj_init_draw_label_dsc(lv_obj_t * obj, lv_part_t part, lv_draw_label_dsc_t * draw_dsc);

/**
 * Initialize an image draw descriptor from an object's styles in its current state
 * @param obj       pointer to an object
 * @param part      part of the object, e.g. `LV_PART_MAIN`, `LV_PART_SCROLLBAR`, `LV_PART_KNOB`, etc
 * @param draw_dsc  the descriptor to initialize.
 *                  Should be initialized with `lv_draw_image_dsc_init(draw_dsc)`.
 */
void lv_obj_init_draw_image_dsc(lv_obj_t * obj, lv_part_t part, lv_draw_image_dsc_t * draw_dsc);

#if LV_USE_DRAW_SW_MESH
/**
 * Apply image opacity, recolor, blend mode and drawing events to a texture mesh.
 * @param obj       widget that owns the surface
 * @param part      widget part to query
 * @param draw_dsc  mesh descriptor initialized with lv_draw_mesh_dsc_init()
 */
void lv_obj_init_draw_mesh_dsc(lv_obj_t * obj, lv_part_t part, lv_draw_mesh_dsc_t * draw_dsc);

/**
 * Attach a surface drawn inside the widget's content box, after its background.
 * The descriptor and optional clip are copied. Keep their arrays, texture and
 * depth buffer alive until the surface is detached and drawing has finished.
 * Coordinates and offset are relative to the top left of the content box.
 * Writable depth storage is in layer coordinates and cleared for each redraw.
 * Replacing or removing a surface stops its object animation.
 * @param obj       widget that owns the surface
 * @param dsc       mesh descriptor, NULL to remove the surface @nullable
 * @param clip      animation with matching vertex count, NULL for a static surface @nullable
 * @return          LV_RESULT_OK on success
 */
lv_result_t lv_obj_set_mesh(lv_obj_t * obj, const lv_draw_mesh_dsc_t * dsc, const lv_anim_mesh_t * clip);

/**
 * Seek the widget's mesh clip and invalidate the old and new surface bounds.
 * If a projection fails, the surface is hidden until the next successful seek.
 * @param obj       widget with a mesh clip
 * @param time      playback time in milliseconds, clamped to the final key
 * @return          LV_RESULT_OK if the surface was updated
 */
lv_result_t lv_obj_set_mesh_time(lv_obj_t * obj, uint32_t time);

/**
 * Get the current time in the widget's mesh clip.
 * @param obj       widget to query
 * @return          elapsed milliseconds, or zero without a clip
 */
uint32_t lv_obj_get_mesh_time(const lv_obj_t * obj);

/**
 * Prepare an animation targeting the widget so deletion stops playback.
 * Use lv_anim_start() to play it or add it to an animation timeline.
 * @param obj       widget with a mesh clip
 * @param a         animation to initialize
 * @return          LV_RESULT_OK for an attached clip with positive duration
 */
lv_result_t lv_obj_init_mesh_anim(lv_obj_t * obj, lv_anim_t * a);

/**
 * Get the surface bounds after applying the widget position, padding and clipping.
 * @param obj       widget to query
 * @param bounds    destination rectangle in layer coordinates
 * @return          true when the surface intersects the content box
 */
bool lv_obj_get_mesh_bounds(const lv_obj_t * obj, lv_area_t * bounds);

/**
 * Pick a mesh triangle at a pixel inside the widget's content box.
 * As with lv_draw_mesh_hit_test(), this uses geometry independently of opacity.
 * @param obj       widget to query
 * @param point     position in the widget's layer, before any widget transform
 * @param hit       destination for triangle number, UV and depth
 * @return          true if the point hits a triangle
 */
bool lv_obj_mesh_hit_test(const lv_obj_t * obj, const lv_point_t * point, lv_mesh_hit_t * hit);
#endif

/**
 * Initialize a line draw descriptor from an object's styles in its current state
 * @param obj pointer to an object
 * @param part      part of the object, e.g. `LV_PART_MAIN`, `LV_PART_SCROLLBAR`, `LV_PART_KNOB`, etc
 * @param draw_dsc  the descriptor to initialize.
 *                  Should be initialized with `lv_draw_line_dsc_init(draw_dsc)`.
 */
void lv_obj_init_draw_line_dsc(lv_obj_t * obj, lv_part_t part, lv_draw_line_dsc_t * draw_dsc);

/**
 * Initialize an arc draw descriptor from an object's styles in its current state
 * @param obj       pointer to an object
 * @param part      part of the object, e.g. `LV_PART_MAIN`, `LV_PART_SCROLLBAR`, `LV_PART_KNOB`, etc
 * @param draw_dsc  the descriptor to initialize.
 *                  Should be initialized with `lv_draw_arc_dsc_init(draw_dsc)`.
 */
void lv_obj_init_draw_arc_dsc(lv_obj_t * obj, lv_part_t part, lv_draw_arc_dsc_t * draw_dsc);


/**
 * Initialize a blur draw descriptor from an object's styles in its current state.
 * draw_dsc->radius will only be calculated if it's 0 initially. Radius can be set before calling this function
 * to avoid getting it twice.
 * @param obj       pointer to an object
 * @param part      part of the object, e.g. `LV_PART_MAIN`, `LV_PART_SCROLLBAR`, `LV_PART_KNOB`, etc
 * @param draw_dsc  the descriptor to initialize.
 *                  Should be initialized with `lv_draw_blur_dsc_init(draw_dsc)`.
 */
void lv_obj_init_draw_blur_dsc(lv_obj_t * obj, lv_part_t part, lv_draw_blur_dsc_t * draw_dsc);

/**
 * Set a custom extra draw area (around the widget) to draw shadow, outline, or children etc.
 * @param obj       pointer to an object
 * @param size      the extra size to allow around the object
 * @note            `LV_OBJ_FLAG_OVERFLOW_VISIBLE` should be set on `obj` to allow the
 *                  children overflowing the parent.
 */
void lv_obj_set_ext_draw_size(lv_obj_t * obj, int32_t size);

/**
 * Get the required extra size (around the object's part) to draw shadow, outline, value etc.
 * @param obj       pointer to an object
 * @param part      part of the object
 * @return          the extra size required around the object
 */
int32_t lv_obj_calculate_ext_draw_size(lv_obj_t * obj, lv_part_t part);

/**
 * Send a 'LV_EVENT_REFR_EXT_DRAW_SIZE' Call the ancestor's event handler to the object to refresh the value of the extended draw size.
 * The result will be saved in `obj`.
 * @param obj       pointer to an object
 */
void lv_obj_refresh_ext_draw_size(lv_obj_t * obj);

/**********************
 *      MACROS
 **********************/

#ifdef __cplusplus
} /*extern "C"*/
#endif

#endif /*LV_OBJ_DRAW_H*/
