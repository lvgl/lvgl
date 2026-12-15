/**
 * @file lv_ffmpeg_private.h
 *
 */

#ifndef LV_FFMPEG_PRIVATE_H
#define LV_FFMPEG_PRIVATE_H

#ifdef __cplusplus
extern "C" {
#endif

/*********************
 *      INCLUDES
 *********************/

#include "../../lvgl_public.h"
#if LV_USE_FFMPEG
#include "../image/lv_image_private.h"

/*********************
 *      DEFINES
 *********************/

/**********************
 *      TYPEDEFS
 **********************/

struct _lv_ffmpeg_player_t {
    lv_image_t img;
    lv_timer_t * timer;
    lv_draw_buf_t * draw_buf;   /**< The frame the context converts into */
    bool auto_restart;
    struct ffmpeg_context_s * ffmpeg_ctx;
    const char * decoder_name;
};

/**********************
 * GLOBAL PROTOTYPES
 **********************/

/**********************
 *      MACROS
 **********************/

#endif /*LV_USE_FFMPEG*/

#ifdef __cplusplus
} /*extern "C"*/
#endif

#endif /*LV_FFMPEG_PRIVATE_H*/
