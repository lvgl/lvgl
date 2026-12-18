/**
 * @file lv_irq_cmsis.c
 *
 */

/*********************
 *      INCLUDES
 *********************/
#include "../lvgl_public.h"

#if LV_IRQ_PROVIDER == LV_IRQ_PROVIDER_CMSIS

#if LV_IRQ_CMSIS_USE_INCLUDE
    #include LV_IRQ_CMSIS_INCLUDE
#endif

#ifndef __NVIC_PRIO_BITS
    #error "The CMSIS IRQ provider needs the device header: set LV_IRQ_CMSIS_INCLUDE"
#endif

#if (LV_IRQ_PROVIDES_DMA2D || LV_IRQ_PROVIDES_PXP) && LV_USE_OS == LV_OS_FREERTOS
    #if !LV_IRQ_CMSIS_SET_NVIC_PRIORITY
        #warning "LV_IRQ_CMSIS_SET_NVIC_PRIORITY is off, so the interrupts keep their reset priority 0, which FreeRTOS can't mask: a handler calling a FreeRTOS API needs at least configLIBRARY_MAX_SYSCALL_INTERRUPT_PRIORITY"
    #elif LV_IRQ_CMSIS_NVIC_PRIORITY == 0
        #warning "LV_IRQ_CMSIS_NVIC_PRIORITY is 0, which FreeRTOS can't mask: a handler calling a FreeRTOS API needs at least configLIBRARY_MAX_SYSCALL_INTERRUPT_PRIORITY"
    #endif
#endif

#if LV_IRQ_PROVIDES_DMA2D || LV_IRQ_PROVIDES_PXP

/**********************
 *  STATIC PROTOTYPES
 **********************/

static void cmsis_enable_irq(IRQn_Type irqn);

/**********************
 *  STATIC VARIABLES
 **********************/

/* Written from thread context (attach/detach), read in the vector: volatile,
 * read once into locals there. Attach and detach mask the line while they
 * change the pair, so the vector never sees a half-updated one. Attach
 * discards a request left pending from before: it isn't the new owner's. */
#if LV_IRQ_PROVIDES_DMA2D
    static volatile lv_irq_cb_t dma2d_cb;
    static void * volatile dma2d_user_data;
#endif
#if LV_IRQ_PROVIDES_PXP
    static volatile lv_irq_cb_t pxp_cb;
    static void * volatile pxp_user_data;
#endif

/**********************
 *   GLOBAL FUNCTIONS
 **********************/

/* A static-vector Cortex-M target cannot register a handler at runtime, so this
 * provider defines the named vectors (overriding the startup code's weak
 * defaults at link time); attach only stores the callback and enables the line. */

#if LV_IRQ_PROVIDES_DMA2D

lv_result_t lv_irq_attach_dma2d(lv_irq_cb_t cb, void * user_data)
{
    LV_CHECK_ARG(cb != NULL, return LV_RESULT_INVALID);
    NVIC_DisableIRQ(DMA2D_IRQn);
    dma2d_user_data = user_data;
    dma2d_cb = cb;
    cmsis_enable_irq(DMA2D_IRQn);
    return LV_RESULT_OK;
}

lv_result_t lv_irq_detach_dma2d(void)
{
    NVIC_DisableIRQ(DMA2D_IRQn);
    dma2d_cb = NULL;
    return LV_RESULT_OK;
}

void DMA2D_IRQHandler(void);
void DMA2D_IRQHandler(void)
{
    lv_irq_cb_t cb = dma2d_cb;
    void * user_data = dma2d_user_data;
    if(cb) cb(user_data);
}

#endif /*LV_IRQ_PROVIDES_DMA2D*/

#if LV_IRQ_PROVIDES_PXP

lv_result_t lv_irq_attach_pxp(lv_irq_cb_t cb, void * user_data)
{
    LV_CHECK_ARG(cb != NULL, return LV_RESULT_INVALID);
    NVIC_DisableIRQ(PXP_IRQn);
    pxp_user_data = user_data;
    pxp_cb = cb;
    cmsis_enable_irq(PXP_IRQn);
    return LV_RESULT_OK;
}

lv_result_t lv_irq_detach_pxp(void)
{
    NVIC_DisableIRQ(PXP_IRQn);
    pxp_cb = NULL;
    return LV_RESULT_OK;
}

void PXP_IRQHandler(void);
void PXP_IRQHandler(void)
{
    lv_irq_cb_t cb = pxp_cb;
    void * user_data = pxp_user_data;
    if(cb) cb(user_data);
}

#endif /*LV_IRQ_PROVIDES_PXP*/

/**********************
 *   STATIC FUNCTIONS
 **********************/

/* The ISR calls a ...FromISR API under an RTOS, which needs the priority at or
 * below the kernel's syscall ceiling. That value is OS-specific, so it comes
 * from config instead of an RTOS header. */
static void cmsis_enable_irq(IRQn_Type irqn)
{
#if LV_IRQ_CMSIS_SET_NVIC_PRIORITY
    NVIC_SetPriority(irqn, LV_IRQ_CMSIS_NVIC_PRIORITY);
#endif
    NVIC_ClearPendingIRQ(irqn);
    NVIC_EnableIRQ(irqn);
}

#endif /*LV_IRQ_PROVIDES_DMA2D || LV_IRQ_PROVIDES_PXP*/

#endif /*LV_IRQ_PROVIDER == LV_IRQ_PROVIDER_CMSIS*/
