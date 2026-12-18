/**
 * @file lv_draw_nanovg_private.h
 *
 */

#ifndef LV_DRAW_NANOVG_PRIVATE_H
#define LV_DRAW_NANOVG_PRIVATE_H

#ifdef __cplusplus
extern "C" {
#endif

/*********************
 *      INCLUDES
 *********************/

#include "../../lvgl_public.h"

#if LV_USE_DRAW_NANOVG

#include "../lv_draw_private.h"
#include "../lv_draw_buf_private.h"
#include "../../misc/lv_area_private.h"
#include "lv_nanovg_fbo_cache.h"

#if !LV_USE_NANOVG
#error "Require LV_USE_NANOVG = 1"
#endif

#if !LV_USE_MATRIX
#error "Require LV_USE_MATRIX = 1"
#endif

#include "../../libs/nanovg/nanovg.h"

/*********************
 *      DEFINES
 *********************/

/* Select NanoVG OpenGL backend based on LV_NANOVG_BACKEND */
#if LV_NANOVG_BACKEND == LV_NANOVG_BACKEND_GL2
#define NANOVG_GL2_IMPLEMENTATION
#elif LV_NANOVG_BACKEND == LV_NANOVG_BACKEND_GL3
#define NANOVG_GL3_IMPLEMENTATION
#elif LV_NANOVG_BACKEND == LV_NANOVG_BACKEND_GLES2
#define NANOVG_GLES2_IMPLEMENTATION
#elif LV_NANOVG_BACKEND == LV_NANOVG_BACKEND_GLES3
#define NANOVG_GLES3_IMPLEMENTATION
#else
#error "Invalid LV_NANOVG_BACKEND value"
#endif

/**********************
 *      TYPEDEFS
 **********************/

struct _lv_pending_t;
struct NVGLUframebuffer;
struct NVGLUblurState;

typedef struct _lv_draw_nanovg_unit_t {
    lv_draw_unit_t base_unit;
    lv_draw_buf_interface_t buf_ifc;    /**< The unit's buffer interface; `base_unit.buf_ifc` points here */
    lv_nanovg_fbo_t * current_fbo;      /**< The FBO NanoVG draws into, NULL for the default framebuffer */
    bool fbo_bound;                     /**< `current_fbo` is bound: false makes the next draw bind it again */
    NVGcontext * vg;
    bool is_started;
    lv_draw_buf_t * image_buf;

    lv_cache_t * image_cache;
    struct _lv_pending_t * image_pending;
    struct _lv_pending_t * decoded_dsc_pending;
    struct _lv_pending_t *
        image_uncached_pending; /* GL handles of non-cached (modifiable) images, deleted at end of frame */
    lv_ll_t image_drop_ll;
    const void * image_drop_src;

    lv_cache_t * letter_cache;
    struct _lv_pending_t * letter_pending;

    lv_ll_t fbo_pool;

    struct NVGLUblurState * blur_state;
    uint32_t frame_id;
} lv_draw_nanovg_unit_t;

/** A buffer drawn into on the GPU: an FBO. Buffers in CPU memory are plain `lv_draw_buf_cpu_t` */
typedef struct  {
    lv_draw_buf_t base;
    lv_nanovg_fbo_t * fbo;
    uint32_t fbo_px_capacity; /** pixels of the shape the buffer was created with: reshaping never grows it */
    uint8_t * mirror; /** writeable imported memory the FBO is mirrored to, NULL if none */
    uint32_t mirror_stride; /** stride of `mirror` */
    uint32_t frame_id; /** last frame this buffer was used */
    int image_handles[4]; /** Images on the FBO's texture by flags (see lv_draw_nanovg_buf_get_image): index 0 unused, 0 = not created */
    bool pending_premultiplication; /** true when the CPU writes straight pixels to this buffer. */
    bool mirror_stale; /** true when `mirror` is set and the draw buffer has been written to by the GPU */
} lv_draw_nanovg_buf_t;

/**********************
 * GLOBAL PROTOTYPES
 **********************/

/** The NanoVG unit's draw callbacks */
extern const lv_draw_unit_draw_cbs_t lv_draw_nanovg_draw_cbs;

/**
 * Set up the draw buffer interface of the NanoVG draw unit.
 * Layers, displays and images get an FBO; glyphs, and formats that have no FBO, get CPU memory.
 * @param u     the NanoVG draw unit
 */
void lv_draw_nanovg_init_buf_interface(lv_draw_nanovg_unit_t * u);

#if LV_USE_3DTEXTURE
/**
 * Draw 3D texture on a NanoVG context
 * @param draw_unit the draw unit
 * @param layer the target layer
 * @param clip_area the clip area
 * @param dsc pointer to a 3D draw descriptor
 * @param coords the coordinates of the 3D texture
 */
void lv_draw_nanovg_3d(lv_draw_unit_t * draw_unit, lv_layer_t * layer, const lv_area_t * clip_area,
                       const lv_draw_3d_dsc_t * dsc, const lv_area_t * coords);
#endif

/**
 * Draw arc on a NanoVG context
 * @param draw_unit the draw unit
 * @param layer the target layer
 * @param clip_area the clip area
 * @param dsc pointer to an arc descriptor
 * @param coords the coordinates of the arc
 */
void lv_draw_nanovg_arc(lv_draw_unit_t * draw_unit, lv_layer_t * layer, const lv_area_t * clip_area,
                        const lv_draw_arc_dsc_t * dsc, const lv_area_t * coords);

/**
 * Draw border on a NanoVG context
 * @param draw_unit the draw unit
 * @param layer the target layer
 * @param clip_area the clip area
 * @param dsc pointer to a border descriptor
 * @param coords the coordinates of the border
 */
void lv_draw_nanovg_border(lv_draw_unit_t * draw_unit, lv_layer_t * layer, const lv_area_t * clip_area,
                           const lv_draw_border_dsc_t * dsc, const lv_area_t * coords);

/**
 * Draw box on a NanoVG context
 * @param draw_unit the draw unit
 * @param layer the target layer
 * @param clip_area the clip area
 * @param dsc pointer to a box descriptor
 * @param coords the coordinates of the box
 */
void lv_draw_nanovg_box_shadow(lv_draw_unit_t * draw_unit, lv_layer_t * layer, const lv_area_t * clip_area,
                               const lv_draw_box_shadow_dsc_t * dsc, const lv_area_t * coords);

/**
 * Fill a rectangle on a NanoVG context
 * @param draw_unit the draw unit
 * @param layer the target layer
 * @param clip_area the clip area
 * @param dsc pointer to a fill descriptor
 * @param coords the coordinates of the rectangle
 */
void lv_draw_nanovg_fill(lv_draw_unit_t * draw_unit, lv_layer_t * layer, const lv_area_t * clip_area,
                         const lv_draw_fill_dsc_t * dsc, const lv_area_t * coords);

/**
 * Draw image on a NanoVG context
 * @param draw_unit the draw unit
 * @param layer the target layer
 * @param clip_area the clip area
 * @param dsc pointer to an image descriptor
 * @param coords the coordinates of the image
 * @param image_handle the handle of the image to draw
 */
void lv_draw_nanovg_image(lv_draw_unit_t * draw_unit, lv_layer_t * layer, const lv_area_t * clip_area,
                          const lv_draw_image_dsc_t * dsc, const lv_area_t * coords, int image_handle);

/**
 * Initialize draw label on a NanoVG context
 * @param u pointer to a NanoVG unit
 */
void lv_draw_nanovg_label_init(lv_draw_nanovg_unit_t * u);

/**
 * Deinitialize draw label on a NanoVG context
 * @param u pointer to a NanoVG unit
 */
void lv_draw_nanovg_label_deinit(lv_draw_nanovg_unit_t * u);

/**
 * Draw letter on a NanoVG context
 * @param draw_unit the draw unit
 * @param layer the target layer
 * @param clip_area the clip area
 * @param dsc pointer to a letter descriptor
 * @param coords the coordinates of the letter
 */
void lv_draw_nanovg_letter(lv_draw_unit_t * draw_unit, lv_layer_t * layer, const lv_area_t * clip_area,
                           const lv_draw_letter_dsc_t * dsc, const lv_area_t * coords);

/**
 * Draw label on a NanoVG context
 * @param draw_unit the draw unit
 * @param layer the target layer
 * @param clip_area the clip area
 * @param dsc pointer to a label descriptor
 * @param coords the coordinates of the label
 */
void lv_draw_nanovg_label(lv_draw_unit_t * draw_unit, lv_layer_t * layer, const lv_area_t * clip_area,
                          const lv_draw_label_dsc_t * dsc, const lv_area_t * coords);

/**
 * Draw layer on a NanoVG context
 * @param draw_unit the draw unit
 * @param layer the target layer
 * @param clip_area the clip area
 * @param dsc pointer to an image descriptor
 * @param coords the coordinates of the layer
 */
void lv_draw_nanovg_layer(lv_draw_unit_t * draw_unit, lv_layer_t * layer, const lv_area_t * clip_area,
                          const lv_draw_image_dsc_t * dsc, const lv_area_t * coords);

/**
 * Draw line on a NanoVG context
 * @param layer the target layer
 * @param clip_area the clip area
 * @param dsc pointer to a line descriptor
 * @param user_data pointer to the NanoVG draw unit
 */
void lv_draw_nanovg_line(lv_layer_t * layer, const lv_area_t * clip_area,
                         const lv_draw_line_dsc_t * dsc, void * user_data);

/**
 * Draw triangle on a NanoVG context
 * @param draw_unit the draw unit
 * @param layer the target layer
 * @param clip_area the clip area
 * @param dsc pointer to a triangle descriptor
 */
void lv_draw_nanovg_triangle(lv_draw_unit_t * draw_unit, lv_layer_t * layer, const lv_area_t * clip_area,
                             const lv_draw_triangle_dsc_t * dsc);

/**
 * Draw mask rectangles on a NanoVG context
 * @param draw_unit the draw unit
 * @param layer the target layer
 * @param clip_area the clip area
 * @param dsc pointer to a mask descriptor
 */
void lv_draw_nanovg_mask_rect(lv_draw_unit_t * draw_unit, lv_layer_t * layer, const lv_area_t * clip_area,
                              const lv_draw_mask_rect_dsc_t * dsc);

/**
 * Get image handle from framebuffer
 * @param fb the framebuffer to get the image handle from
 * @return the image handle
 */
int lv_nanovg_fb_get_image_handle(struct NVGLUframebuffer * fb);

unsigned int lv_nanovg_fb_get_texture(struct NVGLUframebuffer * fb);

int lv_draw_nanovg_buf_get_image(const lv_draw_buf_t * buf, int flags);

/**
 * Initialize the blur draw unit state on the given nanovg unit
 * @param u pointer to the nanovg unit
 */
void lv_draw_nanovg_blur_init(lv_draw_nanovg_unit_t * u);

/**
 * Deinitialize the blur draw unit state on the given nanovg unit
 * @param u pointer to the nanovg unit
 */
void lv_draw_nanovg_blur_deinit(lv_draw_nanovg_unit_t * u);

/**
 * Apply a separable gaussian blur to the current layer using a fragment shader
 * @param draw_unit the draw unit
 * @param layer the target layer
 * @param clip_area the clip area
 * @param dsc pointer to a blur descriptor
 * @param coords the coordinates of the area to blur
 */
void lv_draw_nanovg_blur(lv_draw_unit_t * draw_unit, lv_layer_t * layer, const lv_area_t * clip_area,
                         const lv_draw_blur_dsc_t * dsc, const lv_area_t * coords);

/**
 * Get the FBO of a NanoVG draw buffer
 * @param buf   a draw buffer
 * @return      the buffer's FBO, or NULL if the buffer has none or isn't a NanoVG buffer
 */
lv_nanovg_fbo_t * lv_draw_nanovg_buf_get_fbo(const lv_draw_buf_t * buf);

/**
 * Bind the framebuffer NanoVG draws into
 * @param fbo   the FBO, or NULL for the default framebuffer (the display)
 */
void lv_draw_nanovg_bind_framebuffer(lv_nanovg_fbo_t * fbo);

void lv_draw_nanovg_buf_begin_target(lv_draw_nanovg_unit_t * u, lv_draw_buf_t * draw_buf);
void lv_draw_nanovg_buf_begin_source(lv_draw_nanovg_unit_t * u, lv_draw_buf_t * draw_buf);

int lv_nanovg_fb_create_image(NVGcontext * vg, struct NVGLUframebuffer * fb, int w, int h, int flags);

#if LV_USE_VECTOR_GRAPHIC
/**
 * Draw vector graphics on a NanoVG context
 * @param draw_unit the draw unit
 * @param layer the target layer
 * @param clip_area the clip area
 * @param dsc pointer to a vector descriptor
 */
void lv_draw_nanovg_vector(lv_draw_unit_t * draw_unit, lv_layer_t * layer, const lv_area_t * clip_area,
                           const lv_draw_vector_dsc_t * dsc);

/**
 * @brief Convert a gradient to a paint
 * @param ctx the nanovg context
 * @param grad the gradient descriptor
 * @param paint the paint to store the result
 */
bool lv_nanovg_grad_to_paint(NVGcontext * ctx, const lv_vector_gradient_t * grad, NVGpaint * paint);

/**
 * @brief Draw a gradient
 * @param ctx the nanovg context
 * @param grad the gradient descriptor
 * @param winding the fill rule, or LV_NANOVG_WINDING_KEEP to leave the winding of the path as it is
 * @param composite_operation the blend mode
 */
void lv_nanovg_draw_grad(
    NVGcontext * ctx,
    const lv_vector_gradient_t * grad,
    enum NVGwinding winding,
    enum NVGcompositeOperation composite_operation);

/**
 * @brief Draw a gradient with helper
 * @param ctx the nanovg context
 * @param area the area to draw the gradient on
 * @param grad_dsc the gradient descriptor
 * @param winding the fill rule
 * @param composite_operation the blend mode
 */
void lv_nanovg_draw_grad_helper(
    NVGcontext * ctx,
    const lv_area_t * area,
    const lv_grad_dsc_t * grad_dsc,
    enum NVGwinding winding,
    enum NVGcompositeOperation composite_operation);

#endif /*LV_USE_VECTOR_GRAPHIC*/

/**********************
 *      MACROS
 **********************/

#endif /*LV_USE_DRAW_NANOVG*/

#ifdef __cplusplus
} /*extern "C"*/
#endif

#endif /*LV_DRAW_NANOVG_PRIVATE_H*/
