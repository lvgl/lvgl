/**
 * @file lv_vg_lite_decoder.h
 *
 */

#ifndef LV_VG_LITE_DECODER_H
#define LV_VG_LITE_DECODER_H

#ifdef __cplusplus
extern "C" {
#endif

/*********************
 *      INCLUDES
 *********************/

#include "../../lvgl_public.h"

#if LV_USE_DRAW_VG_LITE

/*********************
 *      DEFINES
 *********************/

/**********************
 *      TYPEDEFS
 **********************/

struct _lv_draw_vg_lite_unit_t;

/**********************
 * GLOBAL PROTOTYPES
 **********************/

void lv_vg_lite_decoder_init(struct _lv_draw_vg_lite_unit_t * unit);

void lv_vg_lite_decoder_deinit(void);

/**********************
 *      MACROS
 **********************/

#endif /*LV_USE_DRAW_VG_LITE*/

#ifdef __cplusplus
} /*extern "C"*/
#endif

#endif /*LV_VG_LITE_DECODER_H*/
