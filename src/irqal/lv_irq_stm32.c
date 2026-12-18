/**
 * @file lv_irq_stm32.c
 *
 */

/*********************
 *      INCLUDES
 *********************/
#include "../lvgl_public.h"

#if LV_IRQ_PROVIDER == LV_IRQ_PROVIDER_STM32

#include LV_IRQ_STM32_HAL_INCLUDE

#if LV_IRQ_PROVIDES_DMA2D || LV_IRQ_PROVIDES_NEMAGFX

/**********************
 *  STATIC PROTOTYPES
 **********************/

#if LV_IRQ_PROVIDES_DMA2D
    static void dma2d_hal_trampoline(DMA2D_HandleTypeDef * handle);
#endif
#if LV_IRQ_PROVIDES_NEMAGFX && (USE_HAL_GPU2D_REGISTER_CALLBACKS == 1)
    static void nemagfx_hal_trampoline(GPU2D_HandleTypeDef * hgpu2d, uint32_t CmdListID);
#endif

/**********************
 *  STATIC VARIABLES
 **********************/

/* The HAL owns the vectors: the generated <PERIPH>_IRQHandler calls
 * HAL_<PERIPH>_IRQHandler on these handles, which calls back here. Attach masks
 * the line while it changes the callback, and discards a request left pending
 * from before: it isn't the new owner's. The priority is the one the HAL init
 * (CubeMX) set. */

#if LV_IRQ_PROVIDES_DMA2D
    extern DMA2D_HandleTypeDef hdma2d;
    static volatile lv_irq_cb_t dma2d_cb;
    static void * volatile dma2d_user_data;
#endif

#if LV_IRQ_PROVIDES_NEMAGFX
    extern GPU2D_HandleTypeDef hgpu2d;
    static volatile lv_irq_nemagfx_cb_t nemagfx_cb;
    static void * volatile nemagfx_user_data;
#endif

/**********************
 *   GLOBAL FUNCTIONS
 **********************/

#if LV_IRQ_PROVIDES_DMA2D

lv_result_t lv_irq_attach_dma2d(lv_irq_cb_t cb, void * user_data)
{
    LV_CHECK_ARG(cb != NULL, return LV_RESULT_INVALID);
    /* The HAL IRQ handler dereferences the handle: it must be initialized. */
    if(hdma2d.Instance == NULL) return LV_RESULT_INVALID;
    NVIC_DisableIRQ(DMA2D_IRQn);
    dma2d_user_data = user_data;
    dma2d_cb = cb;
    hdma2d.XferCpltCallback = dma2d_hal_trampoline;
    NVIC_ClearPendingIRQ(DMA2D_IRQn);
    NVIC_EnableIRQ(DMA2D_IRQn);
    return LV_RESULT_OK;
}

lv_result_t lv_irq_detach_dma2d(void)
{
    NVIC_DisableIRQ(DMA2D_IRQn);
    hdma2d.XferCpltCallback = NULL;
    dma2d_cb = NULL;
    return LV_RESULT_OK;
}

#endif /*LV_IRQ_PROVIDES_DMA2D*/

#if LV_IRQ_PROVIDES_NEMAGFX

lv_result_t lv_irq_attach_nemagfx(lv_irq_nemagfx_cb_t cb, void * user_data)
{
    LV_CHECK_ARG(cb != NULL, return LV_RESULT_INVALID);
    if(hgpu2d.Instance == 0U) return LV_RESULT_INVALID;
    NVIC_DisableIRQ(GPU2D_IRQn);
    nemagfx_user_data = user_data;
    nemagfx_cb = cb;
#if (USE_HAL_GPU2D_REGISTER_CALLBACKS == 1)
    if(HAL_GPU2D_RegisterCommandListCpltCallback(&hgpu2d, nemagfx_hal_trampoline) != HAL_OK) {
        nemagfx_cb = NULL;
        return LV_RESULT_INVALID;
    }
#endif
    NVIC_ClearPendingIRQ(GPU2D_IRQn);
    NVIC_EnableIRQ(GPU2D_IRQn);
    return LV_RESULT_OK;
}

lv_result_t lv_irq_detach_nemagfx(void)
{
    /* With the line disabled and the callback cleared, no HAL unregister API
     * is needed. */
    NVIC_DisableIRQ(GPU2D_IRQn);
    nemagfx_cb = NULL;
    return LV_RESULT_OK;
}

#endif /*LV_IRQ_PROVIDES_NEMAGFX*/

/**********************
 *   STATIC FUNCTIONS
 **********************/

#if LV_IRQ_PROVIDES_DMA2D

static void dma2d_hal_trampoline(DMA2D_HandleTypeDef * handle)
{
    lv_irq_cb_t cb = dma2d_cb;
    void * user_data = dma2d_user_data;
    LV_UNUSED(handle);

    if(cb) cb(user_data);
}

#endif /*LV_IRQ_PROVIDES_DMA2D*/

#if LV_IRQ_PROVIDES_NEMAGFX

/* Registered at runtime when USE_HAL_GPU2D_REGISTER_CALLBACKS == 1; otherwise
 * it overrides the HAL's weak callback. */
#if (USE_HAL_GPU2D_REGISTER_CALLBACKS == 1)
    static void nemagfx_hal_trampoline(GPU2D_HandleTypeDef * hgpu2d, uint32_t CmdListID)
#else
    void HAL_GPU2D_CommandListCpltCallback(GPU2D_HandleTypeDef * hgpu2d, uint32_t CmdListID)
#endif
{
    lv_irq_nemagfx_cb_t cb = nemagfx_cb;
    void * user_data = nemagfx_user_data;
    LV_UNUSED(hgpu2d);

    if(cb) cb(user_data, CmdListID);
}

#endif /*LV_IRQ_PROVIDES_NEMAGFX*/

#endif /*LV_IRQ_PROVIDES_DMA2D || LV_IRQ_PROVIDES_NEMAGFX*/

#endif /*LV_IRQ_PROVIDER == LV_IRQ_PROVIDER_STM32*/
