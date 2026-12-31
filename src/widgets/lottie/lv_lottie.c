/**
 * @file lv_lottie.c
 *
 */

/*********************
 *      INCLUDES
 *********************/

#include "lv_lottie_private.h"

#if LV_USE_LOTTIE

/*Check dependencies*/
#if LV_USE_CANVAS == 0
    #error "lv_lottie: lv_canvas is required. Enable it in lv_conf.h (LV_USE_CANVAS 1)"
#endif

#if LV_USE_THORVG == 0
    #error "lv_lottie: ThorVG is required. Enable it in lv_conf.h (LV_USE_THORVG_INTERNAL/EXTERNAL 1)"
#endif

#if LV_USE_THORVG_INTERNAL
    #include "../../libs/thorvg/thorvg_capi.h"
#else
    #include <thorvg_capi.h>
#endif

#include "../../core/lv_obj_class_private.h"
#include "../../misc/cache/lv_cache.h"
#include "../../draw/lv_draw_buf_private.h"

/*********************
 *      DEFINES
 *********************/
#define MY_CLASS (&lv_lottie_class)

/**********************
 *      TYPEDEFS
 **********************/

/**********************
 *  STATIC PROTOTYPES
 **********************/
static void lv_lottie_constructor(const lv_obj_class_t * class_p, lv_obj_t * obj);
static void lv_lottie_destructor(const lv_obj_class_t * class_p, lv_obj_t * obj);
static void anim_exec_cb(void * var, int32_t v);
static lv_anim_t * lottie_anim_create(lv_obj_t * obj);
static void lottie_restart(lv_obj_t * obj);
static void lottie_update(lv_lottie_t * lottie, int32_t v);
static void set_target(lv_lottie_t * lottie, const lv_draw_buf_mapping_t * mapping);

/**********************
 *  STATIC VARIABLES
 **********************/
const lv_obj_class_t lv_lottie_class = {
    .constructor_cb = lv_lottie_constructor,
    .destructor_cb = lv_lottie_destructor,
    .width_def = LV_DPI_DEF,
    .height_def = LV_DPI_DEF,
    .instance_size = sizeof(lv_lottie_t),
    .base_class = &lv_canvas_class,
    .name = "lv_lottie",
};

/**********************
 *  GLOBAL VARIABLES
 **********************/

/**********************
 *      MACROS
 **********************/

/**********************
 *   GLOBAL FUNCTIONS
 **********************/

lv_obj_t * lv_lottie_create(lv_obj_t * parent)
{
    LV_LOG_INFO("begin");
    lv_obj_t * obj = lv_obj_class_create_obj(MY_CLASS, parent);
    lv_obj_class_init_obj(obj);
    return obj;
}

lv_result_t lv_lottie_set_buffer(lv_obj_t * obj, void * buf, uint32_t buf_size, int32_t w, int32_t h)
{
    LV_CHECK_OBJ(obj, MY_CLASS, return LV_RESULT_INVALID);
    LV_CHECK_ARG(buf != NULL, return LV_RESULT_INVALID);

    lv_lottie_t * lottie = (lv_lottie_t *)obj;
    /*Keep rendering into the previous buffer if the canvas can't use this one*/
    if(lv_canvas_set_buffer(obj, buf, buf_size, w, h, LV_COLOR_FORMAT_ARGB8888_PREMULTIPLIED) != LV_RESULT_OK) {
        return LV_RESULT_INVALID;
    }
    lv_draw_buf_t * draw_buf = lv_canvas_get_draw_buf(obj);
    tvg_picture_set_size(lottie->tvg_paint, w, h);

    /* Rendered output images are premultiplied */
    lv_draw_buf_set_flag(draw_buf, LV_IMAGE_FLAGS_PREMULTIPLIED);

    /*Force updating when the buffer changes*/
    float f_current;
    tvg_animation_get_frame(lottie->tvg_anim, &f_current);
    anim_exec_cb(obj, (int32_t) f_current);
    return LV_RESULT_OK;
}

lv_draw_buf_t * lv_lottie_create_draw_buf(lv_obj_t * obj, uint32_t w, uint32_t h)
{
    LV_CHECK_OBJ(obj, MY_CLASS, return NULL);
    lv_display_t * display = lv_obj_get_display(obj);
    LV_ASSERT(display != NULL);
    const lv_draw_buf_interface_t * ifc = lv_display_get_draw_buf_interface(display);
    lv_draw_buf_t * draw_buf = lv_draw_buf_create_image(ifc, w, h, LV_COLOR_FORMAT_ARGB8888_PREMULTIPLIED);
    if(!draw_buf) {
        return NULL;
    }
    lv_lottie_set_draw_buf(obj, draw_buf);
    lv_lottie_t * lottie = (lv_lottie_t *)obj;
    lottie->canvas.draw_buf_owned = true;
    return draw_buf;
}

void lv_lottie_set_draw_buf(lv_obj_t * obj, lv_draw_buf_t * draw_buf)
{
    LV_CHECK_OBJ(obj, MY_CLASS, return);
    LV_CHECK_ARG(draw_buf != NULL, return);

    if(draw_buf->header.cf != LV_COLOR_FORMAT_ARGB8888 && draw_buf->header.cf != LV_COLOR_FORMAT_ARGB8888_PREMULTIPLIED) {
        LV_LOG_WARN("The draw buf needs to have ARGB8888 or ARGB8888_PREMULTIPLIED color format");
        return;
    }

    lv_lottie_t * lottie = (lv_lottie_t *)obj;
    lv_canvas_set_draw_buf(obj, draw_buf);
    tvg_picture_set_size(lottie->tvg_paint, draw_buf->header.w, draw_buf->header.h);

    /* Rendered output images are premultiplied */
    lv_draw_buf_set_flag(draw_buf, LV_IMAGE_FLAGS_PREMULTIPLIED);

    /*Force updating when the buffer changes*/
    float f_current;
    tvg_animation_get_frame(lottie->tvg_anim, &f_current);
    anim_exec_cb(obj, (int32_t) f_current);
}

void lv_lottie_set_src_data(lv_obj_t * obj, const void * src, size_t src_size)
{
    LV_CHECK_OBJ(obj, MY_CLASS, return);
    LV_CHECK_ARG(src != NULL, return);

    lv_lottie_t * lottie = (lv_lottie_t *)obj;
    tvg_picture_load_data(lottie->tvg_paint, src, src_size, "lottie", true);
    lottie_restart(obj);
}

void lv_lottie_set_src_file(lv_obj_t * obj, const char * src)
{
    LV_CHECK_OBJ(obj, MY_CLASS, return);
    LV_CHECK_ARG(src != NULL, return);

    lv_lottie_t * lottie = (lv_lottie_t *)obj;
    tvg_picture_load(lottie->tvg_paint, src);
    lottie_restart(obj);
}


lv_anim_t * lv_lottie_get_anim(lv_obj_t * obj)
{
    LV_CHECK_OBJ(obj, MY_CLASS, return NULL);
    return lv_anim_get(obj, anim_exec_cb);
}

/**********************
 *   STATIC FUNCTIONS
 **********************/

static void lv_lottie_constructor(const lv_obj_class_t * class_p, lv_obj_t * obj)
{
    LV_UNUSED(class_p);
    LV_TRACE_OBJ_CREATE("begin");

    lv_obj_set_size(obj, LV_SIZE_CONTENT, LV_SIZE_CONTENT);

    lv_lottie_t * lottie = (lv_lottie_t *)obj;
    lottie->tvg_anim = tvg_animation_new();

    lottie->tvg_paint = tvg_animation_get_picture(lottie->tvg_anim);

    lottie->tvg_canvas = tvg_swcanvas_create();

    lottie_anim_create(obj);

    LV_TRACE_OBJ_CREATE("finished");
}

static void lv_lottie_destructor(const lv_obj_class_t * class_p, lv_obj_t * obj)
{
    LV_UNUSED(class_p);
    lv_lottie_t * lottie = (lv_lottie_t *)obj;

    /*Drop the cached image so a later widget reusing the same draw_buf address
     *doesn't hit a stale entry (e.g. NanoVG's GPU texture keyed by the buffer).*/
    const void * src = lv_image_get_src(obj);
    if(src) {
        lv_image_cache_drop(src);
    }

    tvg_animation_del(lottie->tvg_anim);
    tvg_canvas_destroy(lottie->tvg_canvas);
}

static void anim_exec_cb(void * var, int32_t v)
{
    lv_lottie_t * lottie = var;
    lv_anim_t * anim = lv_anim_get(var, anim_exec_cb);

    /*Do not render not visible animations.*/
    if(lv_obj_is_visible(var)) {
        lottie_update(lottie, v);
        if(anim) {
            lottie->last_rendered_time = anim->act_time;
        }
    }
    else {
        /*Artificially keep the animation on the last rendered frame's time
         *To avoid a jump when the widget becomes visible*/
        if(anim) {
            anim->act_time = lottie->last_rendered_time;
        }
    }
}

static lv_anim_t * lottie_anim_create(lv_obj_t * obj)
{
    lv_anim_t a;
    lv_anim_init(&a);
    lv_anim_set_exec_cb(&a, anim_exec_cb);
    lv_anim_set_var(&a, obj);
    lv_anim_set_repeat_count(&a, LV_ANIM_REPEAT_INFINITE);
    return lv_anim_start(&a);
}

static void lottie_restart(lv_obj_t * obj)
{
    lv_lottie_t * lottie = (lv_lottie_t *)obj;
    lv_draw_buf_t * canvas_draw_buf = lv_canvas_get_draw_buf(obj);
    if(canvas_draw_buf) {
        tvg_picture_set_size(lottie->tvg_paint, canvas_draw_buf->header.w, canvas_draw_buf->header.h);
    }

    float f_total;
    float duration;
    tvg_animation_get_total_frame(lottie->tvg_anim, &f_total);
    tvg_animation_get_duration(lottie->tvg_anim, &duration);
    lv_anim_t * anim = lv_anim_get(obj, anim_exec_cb);
    if(anim == NULL) anim = lottie_anim_create(obj);
    if(anim) {
        lv_anim_set_duration(anim, (uint32_t)(duration * 1000.0f + 0.5f)); /*0.5f rounds to the nearest ms*/
        anim->act_time = 0;
        anim->end_value = (int32_t)f_total;
        anim->reverse_play_in_progress = false;
    }
    lottie->last_rendered_time = 0;
    lottie_update(lottie, 0);   /*Render immediately*/
}

static void lottie_update(lv_lottie_t * lottie, int32_t v)
{
    lv_obj_t * obj = (lv_obj_t *) lottie;

    lv_draw_buf_t * draw_buf = lv_canvas_get_draw_buf(obj);
    lv_draw_buf_mapping_t mapping = {0};
    if(draw_buf) {
        lv_draw_buf_clear(draw_buf, NULL);

        /*Drop old cached image*/
        lv_image_cache_drop(lv_image_get_src(obj));

        if(lv_draw_buf_map(draw_buf, NULL, LV_DRAW_BUF_ACCESS_RW, &mapping) != LV_RESULT_OK) {
            return;
        }
        set_target(lottie, &mapping);
    }

    tvg_animation_set_frame(lottie->tvg_anim, v);
    tvg_canvas_update(lottie->tvg_canvas);
    tvg_canvas_draw(lottie->tvg_canvas);
    tvg_canvas_sync(lottie->tvg_canvas);
    lv_draw_buf_unmap(&mapping);

    lv_obj_invalidate(obj);
}

static void set_target(lv_lottie_t * lottie, const lv_draw_buf_mapping_t * mapping)
{
    int32_t w = lv_area_get_width(&mapping->area);
    int32_t h = lv_area_get_height(&mapping->area);
    if(lottie->tvg_target == mapping->data && lottie->tvg_target_stride == mapping->stride &&
       lottie->tvg_target_w == w && lottie->tvg_target_h == h) {
        return;
    }

    Tvg_Result res = tvg_swcanvas_set_target(lottie->tvg_canvas, (uint32_t *)mapping->data, mapping->stride / 4, w, h,
                                             TVG_COLORSPACE_ARGB8888);
    if(res != TVG_RESULT_SUCCESS) {
        LV_LOG_WARN("ThorVG refused the %" LV_PRId32 "x%" LV_PRId32 " target (stride %" LV_PRIu32 "): %d", w, h,
                    mapping->stride, (int)res);
        return;
    }

    if(lottie->tvg_target == NULL) {
        tvg_canvas_push(lottie->tvg_canvas, lottie->tvg_paint);
    }
    lottie->tvg_target = mapping->data;
    lottie->tvg_target_stride = mapping->stride;
    lottie->tvg_target_w = w;
    lottie->tvg_target_h = h;
}

#endif /*LV_USE_LOTTIE*/
