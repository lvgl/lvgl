/**
 * @file lv_st_ltdc.h
 *
 */

#ifndef LV_ST_LTDC_H
#define LV_ST_LTDC_H

#ifdef __cplusplus
extern "C" {
#endif

/*********************
 *      INCLUDES
 *********************/

#include "../../config/lv_conf_internal.h"
#if LV_USE_ST_LTDC

#include "../../display/lv_display.h"

/*********************
 *      DEFINES
 *********************/

/**********************
 *      TYPEDEFS
 **********************/

/**********************
 * GLOBAL PROTOTYPES
 **********************/

/**
 * Create a direct render mode display bound to a LTDC layer.
 * @param fb_adr_1      The LTDC layer's framebuffer memory address.
 * @param fb_adr_2      An additional framebuffer-sized buffer to use for double buffering.
 *                      @nullable When NULL a single buffer is used.
 * @param layer_idx     The LTDC layer number to bind the display to. Typically 0 or 1.
 * @return              The display, or NULL if the LTDC layer's color format is not supported.
 */
lv_display_t * lv_st_ltdc_create_direct(void * fb_adr_1, void * fb_adr_2, uint32_t layer_idx);

/**
 * Create a partial render mode display bound to a LTDC layer. The layer's framebuffer is flushed to internally.
 * Enable `LV_ST_LTDC_USE_DMA2D_FLUSH` for parallel flushing.
 * @param render_buf_1  A render buffer.
 * @param render_buf_2  An additional render buffer for double-buffering. @nullable When
 *                      NULL a single buffer is used.
 * @param buf_size      The size of the buffer(s) in bytes.
 * @param layer_idx     The LTDC layer number to bind the display to. Typically 0 or 1.
 * @return              The display, or NULL if the LTDC layer's color format is not supported
 *                      (with `LV_ST_LTDC_USE_DMA2D_FLUSH`, L8 and AL88 are not supported either).
 */
lv_display_t * lv_st_ltdc_create_partial(void * render_buf_1, void * render_buf_2, uint32_t buf_size,
                                         uint32_t layer_idx);

#if LV_ST_LTDC_USE_MDMA_ROTATE

/**
 * Speed up the rotation of a partial render mode display: the CPU rotates each rendered area into `buf`,
 * and MDMA copies it from there to the framebuffer in parallel with rendering the next area.
 * It's not used while the rotation is `LV_ROTATION_0`, unless there is a second framebuffer.
 * One render buffer is enough for the display because LVGL can reuse it during the copy.
 * The copy of the last area can still be in progress when `lv_refr_now` returns.
 * @param disp      A display created with `lv_st_ltdc_create_partial`.
 * @param hmdma     Pointer to the `MDMA_HandleTypeDef` of a channel used only by this display.
 *                  Its `Instance` and `Init.Priority` must be set, the rest is set by the driver.
 *                  The MDMA interrupt must be enabled and call `HAL_MDMA_IRQHandler` with this handle.
 * @param buf       The rotation buffer. It must be in internal RAM to be fast, and not be used for anything
 *                  else until the display is deleted. It should be aligned to the cache lines (32 bytes).
 * @param buf_size  Size of `buf` in bytes. It's used in two halves: the CPU rotates into one while MDMA copies
 *                  the other. Each half is rounded down to a multiple of 32 bytes and must hold at least one row
 *                  of the layer, so the minimum is twice the size of a row rounded up to a multiple of 32 bytes.
 *                  Twice the size of a render buffer is the fastest.
 * @return          LV_RESULT_OK, or LV_RESULT_INVALID if an argument is invalid.
 */
lv_result_t lv_st_ltdc_set_rotation_mdma(lv_display_t * disp, void * hmdma, void * buf, uint32_t buf_size);

/**
 * Avoid tearing: draw into a framebuffer which is not shown, and swap the two framebuffers in the vertical blanking
 * when a frame is ready. The unchanged parts are copied from the other framebuffer with MDMA.
 * It's used with every rotation, including `LV_ROTATION_0`.
 * `lv_st_ltdc_set_rotation_mdma` must be called first, and the LTDC global interrupt must be enabled.
 * The first framebuffer is the one configured for the layer. Either can be shown after the display is deleted.
 * @param disp      A display created with `lv_st_ltdc_create_partial`.
 * @param fb        The second framebuffer, with the same size as the first one.
 * @return          LV_RESULT_OK, or LV_RESULT_INVALID if an argument is invalid.
 */
lv_result_t lv_st_ltdc_set_second_framebuffer(lv_display_t * disp, void * fb);

#endif /*LV_ST_LTDC_USE_MDMA_ROTATE*/

/**********************
 *      MACROS
 **********************/

#endif /*LV_USE_ST_LTDC*/

#ifdef __cplusplus
} /*extern "C"*/
#endif

#endif /*LV_ST_LTDC_H*/
