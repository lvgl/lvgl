/**
 * @file lv_st_ltdc.c
 *
 */

/*********************
 *      INCLUDES
 *********************/

#include "../../../lvgl_public.h"
#if LV_USE_ST_LTDC

#include "../../../display/lv_display_private.h"
#include "../../../draw/sw/lv_draw_sw.h"
#include "../../../misc/lv_area_private.h"
#include "../../../osal/lv_os_private.h"
#include <main.h>

#if USE_HAL_LTDC_REGISTER_CALLBACKS != 1
    #error LV_USE_ST_LTDC requires USE_HAL_LTDC_REGISTER_CALLBACKS to be 1 in the STM32 HAL configuration
#endif /*USE_HAL_LTDC_REGISTER_CALLBACKS != 1*/

#if LV_ST_LTDC_USE_DMA2D_FLUSH
    #if LV_USE_DRAW_DMA2D
        #error cannot use LV_ST_LTDC_USE_DMA2D_FLUSH with LV_USE_DRAW_DMA2D
    #endif /*LV_USE_DRAW_DMA2D*/

    extern DMA2D_HandleTypeDef hdma2d;
#endif /*LV_ST_LTDC_USE_DMA2D_FLUSH*/

extern LTDC_HandleTypeDef hltdc;

/*********************
 *      DEFINES
 *********************/

#if LV_ST_LTDC_USE_MDMA_ROTATE
    #define MDMA_BUFFER_SIZE    128U    /*Size of the MDMA's internal buffer*/
    #define MDMA_MAX_BLOCK_SIZE 65536U
    #define MDMA_MAX_BLOCKS     4096
    #define MDMA_QUEUE_SIZE     8U
    #define MDMA_BUF_COUNT      2U      /*The rotation buffer is used in two halves*/
    #define MDMA_NO_BUF         MDMA_BUF_COUNT
#endif

/**********************
 *      TYPEDEFS
 **********************/

#if LV_USE_OS != LV_OS_NONE
    typedef lv_thread_sync_t sync_t;
#else
    typedef volatile bool sync_t;
#endif

#if LV_ST_LTDC_USE_MDMA_ROTATE
typedef struct {
    const uint8_t * src;        /*NULL: show the framebuffer `dest` from the next vertical blanking*/
    uint8_t * dest;
    int32_t src_stride;
    int32_t dest_stride;
    int32_t row_size;
    int32_t row_count;
    uint32_t buf_idx;           /*The half of the rotation buffer to release when done, or MDMA_NO_BUF*/
} mdma_job_t;

typedef struct {
    MDMA_HandleTypeDef * handle;
    sync_t sync;                /*Signaled when a job is done*/

    /*Areas are rotated in one half of the buffer while the other one is copied to the framebuffer*/
    uint8_t * buf;
    uint32_t half_size;
    uint32_t next_buf_idx;
    volatile bool buf_busy[MDMA_BUF_COUNT];

    /*Filled by LVGL's thread, emptied by the MDMA and LTDC interrupts*/
    mdma_job_t jobs[MDMA_QUEUE_SIZE];
    volatile uint32_t job_head;
    volatile uint32_t job_tail;
    volatile bool running;      /*The job at the tail is in progress*/
    volatile bool swapping;     /*Waiting for the vertical blanking*/
    volatile bool failed;       /*The CPU does the jobs because of an MDMA error*/

    /*Double framebuffer*/
    uint8_t * fb[2];            /*fb[1] is NULL if not used*/
    uint32_t draw_fb_idx;       /*The framebuffer which is not shown after the queued jobs*/
    bool frame_started;
    lv_area_t missing_areas[LV_INV_BUF_SIZE]; /*Areas of the last frame, not yet in the framebuffer to draw*/
    uint32_t missing_area_count;
} mdma_t;
#endif /*LV_ST_LTDC_USE_MDMA_ROTATE*/

/**********************
 *  STATIC PROTOTYPES
 **********************/

static lv_display_t * create(void * buf1, void * buf2, uint32_t buf_size, uint32_t layer_idx,
                             lv_display_render_mode_t mode);
static void flush_cb(lv_display_t * disp, const lv_area_t * area, uint8_t * px_map);
static void flush_wait_cb(lv_display_t * disp);
static lv_color_format_t get_lv_cf_from_layer_cf(uint32_t cf);
static void reload_event_callback(LTDC_HandleTypeDef * hltdc);
static void clean_dcache(void);

#if LV_ST_LTDC_USE_MDMA_ROTATE
    static void mdma_flush(lv_display_t * disp, const lv_area_t * area, const uint8_t * px_map);
    static void mdma_frame_begin(lv_display_t * disp, uint32_t fb_stride, uint32_t px_size);
    static void mdma_job_push(uint32_t layer_idx, const mdma_job_t * job);
    static void mdma_job_start_next(uint32_t layer_idx);
    static void mdma_job_done_isr(uint32_t layer_idx);
    static lv_result_t mdma_copy_start(MDMA_HandleTypeDef * hmdma, const mdma_job_t * job);
    static void mdma_swap_start(uint32_t layer_idx, const mdma_job_t * job);
    static void mdma_wait(uint32_t layer_idx);
    static void mdma_wait_idle(uint32_t layer_idx);
    static void clean_invalidate_dcache(void);
    static void mdma_done_callback(MDMA_HandleTypeDef * hmdma);
    static void mdma_display_delete_cb(lv_event_t * e);
#endif

#if LV_ST_LTDC_USE_DMA2D_FLUSH
    static void transfer_complete_callback(DMA2D_HandleTypeDef * hdma2d);
    static uint32_t get_dma2d_output_cf_from_layer_cf(uint32_t cf);
    static uint32_t get_dma2d_input_cf_from_lv_cf(uint32_t cf);
#endif

/**********************
 *  STATIC VARIABLES
 **********************/

static struct {
    bool disp_flushed_in_flush_cb[MAX_LAYER];
    sync_t sync[MAX_LAYER];
    volatile bool layer_interrupt_is_owned[MAX_LAYER];
#if LV_ST_LTDC_USE_DMA2D_FLUSH
    volatile uint32_t dma2d_interrupt_owner; /*layer_idx + 1, or 0 for none*/
#endif
#if LV_ST_LTDC_USE_MDMA_ROTATE
    mdma_t mdma[MAX_LAYER];
#endif
} g_data;

/**********************
 *      MACROS
 **********************/

#if LV_USE_OS != LV_OS_NONE
    #define SYNC_INIT(sync) lv_thread_sync_init(sync)
    #define SYNC_WAIT(sync) lv_thread_sync_wait(sync)
    #define SYNC_SIGNAL_ISR(sync) lv_thread_sync_signal_isr(sync)
#else
    #define SYNC_INIT(sync) do { *(sync) = false; } while(0)
    #define SYNC_WAIT(sync) do { while(!*(sync)); *(sync) = false; } while(0)
    #define SYNC_SIGNAL_ISR(sync) do { *(sync) = true; } while(0)
#endif

/**********************
 *   GLOBAL FUNCTIONS
 **********************/

lv_display_t * lv_st_ltdc_create_direct(void * fb_adr_1, void * fb_adr_2, uint32_t layer_idx)
{
    LV_CHECK_ARG(fb_adr_1 != NULL, return NULL);
    return create(fb_adr_1, fb_adr_2, 0, layer_idx, LV_DISPLAY_RENDER_MODE_DIRECT);
}

lv_display_t * lv_st_ltdc_create_partial(void * render_buf_1, void * render_buf_2, uint32_t buf_size,
                                         uint32_t layer_idx)
{
    LV_CHECK_ARG(render_buf_1 != NULL, return NULL);
    return create(render_buf_1, render_buf_2, buf_size, layer_idx, LV_DISPLAY_RENDER_MODE_PARTIAL);
}

#if LV_ST_LTDC_USE_MDMA_ROTATE
lv_result_t lv_st_ltdc_set_rotation_mdma(lv_display_t * disp, void * hmdma, void * buf, uint32_t buf_size)
{
    LV_CHECK_ARG(disp != NULL, return LV_RESULT_INVALID);
    LV_CHECK_ARG(hmdma != NULL, return LV_RESULT_INVALID);
    LV_CHECK_ARG(buf != NULL, return LV_RESULT_INVALID);
    LV_CHECK_ARG(disp->render_mode == LV_DISPLAY_RENDER_MODE_PARTIAL, return LV_RESULT_INVALID);

    uint32_t layer_idx = (uint32_t)(uintptr_t)lv_display_get_driver_data(disp);
    mdma_t * m = &g_data.mdma[layer_idx];

    /*Keep both halves aligned to the cache lines and to the largest MDMA bursts*/
    uint32_t half_size = (buf_size / MDMA_BUF_COUNT) & ~31U;
    uint32_t row_size = disp->hor_res * lv_color_format_get_size(lv_display_get_color_format(disp));
    if(half_size < row_size) {
        LV_LOG_WARN("The rotation buffer must hold two rows of the layer, each rounded up to 32 bytes");
        return LV_RESULT_INVALID;
    }
    if(row_size > MDMA_MAX_BLOCK_SIZE) return LV_RESULT_INVALID;

    if(m->buf == NULL) {
        SYNC_INIT(&m->sync);
        lv_display_add_event_cb(disp, mdma_display_delete_cb, LV_EVENT_DELETE, NULL);
    }
    else {
        mdma_wait_idle(layer_idx);
    }

    MDMA_HandleTypeDef * handle = hmdma;
    handle->XferCpltCallback = mdma_done_callback;
    handle->XferErrorCallback = mdma_done_callback;
    m->handle = handle;
    m->buf = buf;
    m->half_size = half_size;
    m->failed = false;

    return LV_RESULT_OK;
}

lv_result_t lv_st_ltdc_set_second_framebuffer(lv_display_t * disp, void * fb)
{
    LV_CHECK_ARG(disp != NULL, return LV_RESULT_INVALID);
    LV_CHECK_ARG(fb != NULL, return LV_RESULT_INVALID);

    uint32_t layer_idx = (uint32_t)(uintptr_t)lv_display_get_driver_data(disp);
    mdma_t * m = &g_data.mdma[layer_idx];
    if(m->buf == NULL) {
        LV_LOG_WARN("Call lv_st_ltdc_set_rotation_mdma() first");
        return LV_RESULT_INVALID;
    }

    mdma_wait_idle(layer_idx);
    m->fb[0] = (uint8_t *)(uintptr_t)hltdc.LayerCfg[layer_idx].FBStartAdress;
    m->fb[1] = fb;
    m->draw_fb_idx = 1;
    m->frame_started = false;
    /*Everything is missing from the new framebuffer*/
    lv_area_set(&m->missing_areas[0], 0, 0, disp->hor_res - 1, disp->ver_res - 1);
    m->missing_area_count = 1;
    HAL_LTDC_RegisterCallback(&hltdc, HAL_LTDC_RELOAD_EVENT_CB_ID, reload_event_callback);

    return LV_RESULT_OK;
}
#endif /*LV_ST_LTDC_USE_MDMA_ROTATE*/

/**********************
 *   STATIC FUNCTIONS
 **********************/

static lv_display_t * create(void * buf1, void * buf2, uint32_t buf_size, uint32_t layer_idx,
                             lv_display_render_mode_t mode)
{
    LTDC_LayerCfgTypeDef * layer_cfg = &hltdc.LayerCfg[layer_idx];
    uint32_t layer_width = layer_cfg->ImageWidth;
    uint32_t layer_height = layer_cfg->ImageHeight;
    uint32_t layer_cf = layer_cfg->PixelFormat;
    lv_color_format_t cf = get_lv_cf_from_layer_cf(layer_cf);
    if(cf == LV_COLOR_FORMAT_UNKNOWN) {
        LV_LOG_ERROR("the LTDC layer color format %u is not supported", (unsigned int)layer_cf);
        return NULL;
    }

#if LV_ST_LTDC_USE_DMA2D_FLUSH
    if(mode == LV_DISPLAY_RENDER_MODE_PARTIAL && (cf == LV_COLOR_FORMAT_L8 || cf == LV_COLOR_FORMAT_AL88)) {
        LV_LOG_ERROR("DMA2D flush cannot output to the LTDC layer color format %u", (unsigned int)layer_cf);
        return NULL;
    }
#endif /*LV_ST_LTDC_USE_DMA2D_FLUSH*/

    lv_display_t * disp = lv_display_create(layer_width, layer_height);
    lv_display_set_color_format(disp, cf);
    lv_display_set_flush_cb(disp, flush_cb);
    lv_display_set_flush_wait_cb(disp, flush_wait_cb);
    lv_display_set_driver_data(disp, (void *)(uintptr_t)layer_idx);

    if(mode == LV_DISPLAY_RENDER_MODE_DIRECT) {
        uint32_t cf_size = lv_color_format_get_size(cf);
        lv_display_set_buffers(disp, buf1, buf2, layer_width * layer_height * cf_size, LV_DISPLAY_RENDER_MODE_DIRECT);

        if(buf1 != NULL && buf2 != NULL) {
            HAL_LTDC_RegisterCallback(&hltdc, HAL_LTDC_RELOAD_EVENT_CB_ID, reload_event_callback);
            SYNC_INIT(&g_data.sync[layer_idx]);
        }
    }
    else {
        lv_display_set_buffers(disp, buf1, buf2, buf_size, LV_DISPLAY_RENDER_MODE_PARTIAL);

#if LV_ST_LTDC_USE_DMA2D_FLUSH
        hdma2d.XferCpltCallback = transfer_complete_callback;
        SYNC_INIT(&g_data.sync[layer_idx]);
#endif
    }

    return disp;
}

static void flush_cb(lv_display_t * disp, const lv_area_t * area, uint8_t * px_map)
{
    uint32_t layer_idx = (uint32_t)(uintptr_t)lv_display_get_driver_data(disp);
    g_data.disp_flushed_in_flush_cb[layer_idx] = false;

    if(disp->render_mode == LV_DISPLAY_RENDER_MODE_DIRECT) {
        bool flush_is_last = lv_display_flush_is_last(disp);
        if(flush_is_last) {
            /* there is no ideal time to clean the cache (if present)
               for **single-buffered** direct mode because the active buffer is drawn to
               while LTDC is scanning it. Clean it in the last flush, at least,
               but not every flush because it's expensive for not much visual improvement. */
            clean_dcache();
        }
        if(flush_is_last && lv_display_is_double_buffered(disp)) {
            HAL_LTDC_SetAddress_NoReload(&hltdc, (uint32_t)px_map, layer_idx);
            g_data.layer_interrupt_is_owned[layer_idx] = true;
            HAL_LTDC_Reload(&hltdc, LTDC_RELOAD_VERTICAL_BLANKING);
        }
        else {
            g_data.disp_flushed_in_flush_cb[layer_idx] = true;
        }
    }
    else {
#if LV_ST_LTDC_USE_MDMA_ROTATE
        mdma_t * m = &g_data.mdma[layer_idx];
        if(m->buf != NULL) {
            if(lv_display_get_rotation(disp) != LV_ROTATION_0 || m->fb[1] != NULL) {
                mdma_flush(disp, area, px_map);
                /*`px_map` is not needed anymore, so LVGL can already render the next area into it*/
                g_data.disp_flushed_in_flush_cb[layer_idx] = true;
                return;
            }
            /*The previous area may still be on its way to the framebuffer, and it must get there first*/
            mdma_wait_idle(layer_idx);
            clean_invalidate_dcache();
        }
#endif
        LTDC_LayerCfgTypeDef * layer_cfg = &hltdc.LayerCfg[layer_idx];

        lv_color_format_t cf = lv_display_get_color_format(disp);
        int32_t disp_width = disp->hor_res;

        uint8_t * fb = (uint8_t *) layer_cfg->FBStartAdress;
        uint32_t px_size = lv_color_format_get_size(cf);
        uint32_t fb_stride = px_size * disp_width;
        lv_area_t rotated_area = *area;
        lv_display_rotate_area(disp, &rotated_area);
        uint8_t * first_pixel = fb + fb_stride * rotated_area.y1 + px_size * rotated_area.x1;

        int32_t area_width = lv_area_get_width(area);
        int32_t area_height = lv_area_get_height(area);

        lv_rotation_t rotation = lv_display_get_rotation(disp);
        if(rotation == LV_ROTATION_0) {
#if LV_ST_LTDC_USE_DMA2D_FLUSH
            clean_dcache();

            uint32_t dma2d_input_cf = get_dma2d_input_cf_from_lv_cf(cf);
            uint32_t dma2d_output_cf = get_dma2d_output_cf_from_layer_cf(layer_cfg->PixelFormat);

            while(DMA2D->CR & DMA2D_CR_START);
            DMA2D->FGPFCCR = dma2d_input_cf;
            DMA2D->FGMAR = (uint32_t)px_map;
            DMA2D->FGOR = 0;
            DMA2D->OPFCCR = dma2d_output_cf;
            DMA2D->OMAR = (uint32_t)first_pixel;
            DMA2D->OOR = disp_width - area_width;
            DMA2D->NLR = (area_width << DMA2D_NLR_PL_Pos) | (area_height << DMA2D_NLR_NL_Pos);
            g_data.dma2d_interrupt_owner = layer_idx + 1;
            DMA2D->CR = DMA2D_CR_START | DMA2D_CR_TCIE | (0x1U << DMA2D_CR_MODE_Pos); /* memory-to-memory with PFC */
#else
            uint32_t area_stride = px_size * area_width;
            uint8_t * fb_p = first_pixel;
            uint8_t * px_map_p = px_map;
            for(int i = 0; i < area_height; i++) {
                lv_memcpy(fb_p, px_map_p, area_stride);
                fb_p += fb_stride;
                px_map_p += area_stride;
            }
            clean_dcache();
            g_data.disp_flushed_in_flush_cb[layer_idx] = true;
#endif
        }
        else {
#if LV_USE_DRAW_SW
            uint32_t area_stride = px_size * area_width;
            lv_draw_rotate(px_map, first_pixel, area_width, area_height, area_stride, fb_stride, rotation, cf);
            clean_dcache();
            g_data.disp_flushed_in_flush_cb[layer_idx] = true;
#else
            LV_LOG_WARN("LV_USE_DRAW_SW needs to be enabled to rotate the display's content");
            g_data.disp_flushed_in_flush_cb[layer_idx] = true;
#endif
        }
    }
}

static void flush_wait_cb(lv_display_t * disp)
{
    uint32_t layer_idx = (uint32_t)(uintptr_t)lv_display_get_driver_data(disp);
    if(!g_data.disp_flushed_in_flush_cb[layer_idx]) {
        SYNC_WAIT(&g_data.sync[layer_idx]);
    }
}

static lv_color_format_t get_lv_cf_from_layer_cf(uint32_t cf)
{
    switch(cf) {
        case LTDC_PIXEL_FORMAT_ARGB8888:
            return LV_COLOR_FORMAT_ARGB8888;
        case LTDC_PIXEL_FORMAT_RGB888:
            return LV_COLOR_FORMAT_RGB888;
        case LTDC_PIXEL_FORMAT_RGB565:
            return LV_COLOR_FORMAT_RGB565;
        case LTDC_PIXEL_FORMAT_L8:
            return LV_COLOR_FORMAT_L8;
        case LTDC_PIXEL_FORMAT_AL88:
            return LV_COLOR_FORMAT_AL88;
        default:
            LV_ASSERT_MSG(0, "the LTDC color format is not supported");
    }
    return LV_COLOR_FORMAT_UNKNOWN;
}

static void reload_event_callback(LTDC_HandleTypeDef * hltdc)
{
    uint32_t i;
    for(i = 0; i < MAX_LAYER; i++) {
        if(g_data.layer_interrupt_is_owned[i]) {
            g_data.layer_interrupt_is_owned[i] = false;
            SYNC_SIGNAL_ISR(&g_data.sync[i]);
        }
#if LV_ST_LTDC_USE_MDMA_ROTATE
        if(g_data.mdma[i].swapping) {
            if(hltdc->Instance->SRCR & LTDC_SRCR_VBR) {
                /*It was a different reload, this one is still to come*/
                __HAL_LTDC_ENABLE_IT(hltdc, LTDC_IT_RR);
                continue;
            }
            g_data.mdma[i].swapping = false;
            if(g_data.mdma[i].failed) SYNC_SIGNAL_ISR(&g_data.mdma[i].sync);
            else mdma_job_done_isr(i);
        }
#endif
    }
}

static void clean_dcache(void)
{
#if defined(__CORTEX_M) && ((__CORTEX_M == 7) || (__CORTEX_M == 55))
    SCB_CleanDCache();
#elif defined(__CORTEX_A) && __CORTEX_A == 7
    L1C_CleanDCacheAll();
#endif
}

#if LV_ST_LTDC_USE_MDMA_ROTATE
/**
 * Rotate an area into the rotation buffer with the CPU, and let MDMA copy it to the framebuffer.
 * The CPU is fast at rotating within the internal RAM, but would mostly wait if it wrote to an external one.
 * MDMA is slow at picking single pixels, but fast at copying continuous rows.
 */
static void mdma_flush(lv_display_t * disp, const lv_area_t * area, const uint8_t * px_map)
{
    uint32_t layer_idx = (uint32_t)(uintptr_t)lv_display_get_driver_data(disp);
    mdma_t * m = &g_data.mdma[layer_idx];
    lv_color_format_t cf = lv_display_get_color_format(disp);
    lv_rotation_t rotation = lv_display_get_rotation(disp);
    int32_t px_size = lv_color_format_get_size(cf);
    int32_t fb_stride = disp->hor_res * px_size;
    /*Rotating only moves pixels, so AL88 can be rotated as RGB565, which has the same size*/
    lv_color_format_t rotate_cf = cf == LV_COLOR_FORMAT_AL88 ? LV_COLOR_FORMAT_RGB565 : cf;
    int32_t src_width = lv_area_get_width(area);
    int32_t src_height = lv_area_get_height(area);
    int32_t src_stride = src_width * px_size;

    uint8_t * fb;
    if(m->fb[1] != NULL) {
        if(!m->frame_started) mdma_frame_begin(disp, fb_stride, px_size);
        fb = m->fb[m->draw_fb_idx];
    }
    else {
        fb = (uint8_t *)(uintptr_t)hltdc.LayerCfg[layer_idx].FBStartAdress;
    }

    lv_area_t rotated_area = *area;
    lv_display_rotate_area(disp, &rotated_area);
    int32_t row_size = lv_area_get_width(&rotated_area) * px_size;
    int32_t row_count = lv_area_get_height(&rotated_area);
    int32_t max_rows = LV_MIN((int32_t)m->half_size / row_size, MDMA_MAX_BLOCKS);

    int32_t row = 0;
    while(row < row_count) {
        int32_t rows = LV_MIN(max_rows, row_count - row);
        uint32_t buf_idx = m->next_buf_idx;
        uint8_t * buf = m->buf + buf_idx * m->half_size;
        while(m->buf_busy[buf_idx]) mdma_wait(layer_idx);

        /*Find the part of the source which becomes these rows*/
        switch(rotation) {
            case LV_ROTATION_90:
                lv_draw_rotate(px_map + (src_width - row - rows) * px_size, buf, rows, src_height, src_stride, row_size,
                               rotation, rotate_cf);
                break;
            case LV_ROTATION_180:
                lv_draw_rotate(px_map + (src_height - row - rows) * src_stride, buf, src_width, rows, src_stride,
                               row_size, rotation, rotate_cf);
                break;
            case LV_ROTATION_270:
                lv_draw_rotate(px_map + row * px_size, buf, rows, src_height, src_stride, row_size, rotation, rotate_cf);
                break;
            default:
                lv_memcpy(buf, px_map + row * src_stride, rows * row_size);
                break;
        }
        clean_dcache();

        mdma_job_t job = {
            .src = buf,
            .dest = fb + (rotated_area.y1 + row) * fb_stride + rotated_area.x1 * px_size,
            .src_stride = row_size,
            .dest_stride = fb_stride,
            .row_size = row_size,
            .row_count = rows,
            .buf_idx = buf_idx,
        };
        m->buf_busy[buf_idx] = true;
        m->next_buf_idx = (buf_idx + 1) % MDMA_BUF_COUNT;
        mdma_job_push(layer_idx, &job);
        row += rows;
    }

    if(m->fb[1] != NULL && lv_display_flush_is_last(disp)) {
        mdma_job_t job = {
            .dest = fb,
            .buf_idx = MDMA_NO_BUF,
        };
        mdma_job_push(layer_idx, &job);
        m->draw_fb_idx = !m->draw_fb_idx;
        m->frame_started = false;
    }
}

/**
 * Copy the changes of the previous frame from the other framebuffer, except what is redrawn now anyway.
 */
static void mdma_frame_begin(lv_display_t * disp, uint32_t fb_stride, uint32_t px_size)
{
    uint32_t layer_idx = (uint32_t)(uintptr_t)lv_display_get_driver_data(disp);
    mdma_t * m = &g_data.mdma[layer_idx];
    lv_area_t areas[LV_INV_BUF_SIZE];
    uint32_t area_count = 0;
    uint32_t i;
    uint32_t j;

    for(i = 0; i < disp->inv_p; i++) {
        if(disp->inv_area_joined[i]) continue;
        areas[area_count] = disp->inv_areas[i];
        lv_area_move(&areas[area_count], disp->offset_x, disp->offset_y);
        lv_display_rotate_area(disp, &areas[area_count]);
        area_count++;
    }

    for(i = 0; i < m->missing_area_count; i++) {
        const lv_area_t * a = &m->missing_areas[i];
        for(j = 0; j < area_count; j++) {
            if(lv_area_is_in(a, &areas[j], 0)) break;
        }
        if(j < area_count) continue;

        uint32_t offset = a->y1 * fb_stride + a->x1 * px_size;
        mdma_job_t job = {
            .src = m->fb[!m->draw_fb_idx] + offset,
            .dest = m->fb[m->draw_fb_idx] + offset,
            .src_stride = fb_stride,
            .dest_stride = fb_stride,
            .row_size = lv_area_get_width(a) * px_size,
            .row_count = lv_area_get_height(a),
            .buf_idx = MDMA_NO_BUF,
        };
        mdma_job_push(layer_idx, &job);
    }

    lv_memcpy(m->missing_areas, areas, area_count * sizeof(areas[0]));
    m->missing_area_count = area_count;
    m->frame_started = true;
}

/**
 * Add a job to the queue, and start it if nothing else is running.
 */
static void mdma_job_push(uint32_t layer_idx, const mdma_job_t * job)
{
    mdma_t * m = &g_data.mdma[layer_idx];
    while(m->job_head - m->job_tail == MDMA_QUEUE_SIZE) mdma_wait(layer_idx);

    uint32_t primask = __get_PRIMASK();
    __disable_irq();
    m->jobs[m->job_head % MDMA_QUEUE_SIZE] = *job;
    m->job_head++;
    if(!m->running) mdma_job_start_next(layer_idx);
    __set_PRIMASK(primask);

    if(m->failed) mdma_wait(layer_idx);
}

/**
 * Start the oldest job. Called from the interrupts, or with the interrupts disabled.
 */
static void mdma_job_start_next(uint32_t layer_idx)
{
    mdma_t * m = &g_data.mdma[layer_idx];
    if(m->failed || m->job_head == m->job_tail) return;

    const mdma_job_t * job = &m->jobs[m->job_tail % MDMA_QUEUE_SIZE];
    m->running = true;
    if(job->src == NULL) {
        mdma_swap_start(layer_idx, job);
    }
    else if(mdma_copy_start(m->handle, job) != LV_RESULT_OK) {
        m->running = false;
        m->failed = true;
    }
}

static void mdma_job_done_isr(uint32_t layer_idx)
{
    mdma_t * m = &g_data.mdma[layer_idx];
    uint32_t buf_idx = m->jobs[m->job_tail % MDMA_QUEUE_SIZE].buf_idx;
    if(buf_idx != MDMA_NO_BUF) m->buf_busy[buf_idx] = false;
    m->job_tail++;
    m->running = false;
    mdma_job_start_next(layer_idx);
    SYNC_SIGNAL_ISR(&m->sync);
}

static lv_result_t mdma_copy_start(MDMA_HandleTypeDef * hmdma, const mdma_job_t * job)
{
    /*Indexed by the logarithm of the element size*/
    static const uint32_t src_inc[] = {
        MDMA_SRC_INC_BYTE, MDMA_SRC_INC_HALFWORD, MDMA_SRC_INC_WORD, MDMA_SRC_INC_DOUBLEWORD
    };
    static const uint32_t dest_inc[] = {
        MDMA_DEST_INC_BYTE, MDMA_DEST_INC_HALFWORD, MDMA_DEST_INC_WORD, MDMA_DEST_INC_DOUBLEWORD
    };
    static const uint32_t src_data_size[] = {
        MDMA_SRC_DATASIZE_BYTE, MDMA_SRC_DATASIZE_HALFWORD, MDMA_SRC_DATASIZE_WORD, MDMA_SRC_DATASIZE_DOUBLEWORD
    };
    static const uint32_t dest_data_size[] = {
        MDMA_DEST_DATASIZE_BYTE, MDMA_DEST_DATASIZE_HALFWORD, MDMA_DEST_DATASIZE_WORD, MDMA_DEST_DATASIZE_DOUBLEWORD
    };

    uint32_t src = (uint32_t)(uintptr_t)job->src;
    uint32_t dest = (uint32_t)(uintptr_t)job->dest;

    /*Use the largest elements to which every row is aligned*/
    uint32_t alignment = src | dest | (uint32_t)job->row_size | (uint32_t)job->src_stride | (uint32_t)job->dest_stride;
    uint32_t size_idx = 0;
    while(size_idx < 3 && (alignment & (1U << size_idx)) == 0) size_idx++;

    hmdma->Init.Request = MDMA_REQUEST_SW;
    hmdma->Init.TransferTriggerMode = MDMA_FULL_TRANSFER;
    hmdma->Init.Endianness = MDMA_LITTLE_ENDIANNESS_PRESERVE;
    hmdma->Init.SourceInc = src_inc[size_idx];
    hmdma->Init.DestinationInc = dest_inc[size_idx];
    hmdma->Init.SourceDataSize = src_data_size[size_idx];
    hmdma->Init.DestDataSize = dest_data_size[size_idx];
    hmdma->Init.DataAlignment = MDMA_DATAALIGN_PACKENABLE;
    hmdma->Init.BufferTransferLength = MDMA_BUFFER_SIZE;
    hmdma->Init.SourceBurst = MDMA_SOURCE_BURST_16BEATS;
    hmdma->Init.DestBurst = MDMA_DEST_BURST_16BEATS;
    hmdma->Init.SourceBlockAddressOffset = job->src_stride - job->row_size;
    hmdma->Init.DestBlockAddressOffset = job->dest_stride - job->row_size;
    if(HAL_MDMA_Init(hmdma) != HAL_OK) return LV_RESULT_INVALID;

    /*Each block is a row*/
    if(HAL_MDMA_Start_IT(hmdma, src, dest, job->row_size, job->row_count) != HAL_OK) return LV_RESULT_INVALID;

    return LV_RESULT_OK;
}

/**
 * Show another framebuffer from the next vertical blanking.
 * The registers are written directly because the HAL functions can fail if the interrupted code was using them.
 */
static void mdma_swap_start(uint32_t layer_idx, const mdma_job_t * job)
{
    uint32_t address = (uint32_t)(uintptr_t)job->dest;
    hltdc.LayerCfg[layer_idx].FBStartAdress = address;
    g_data.mdma[layer_idx].swapping = true;

    LTDC_LAYER(&hltdc, layer_idx)->CFBAR = address;
    __HAL_LTDC_CLEAR_FLAG(&hltdc, LTDC_FLAG_RR);
    hltdc.Instance->SRCR = LTDC_SRCR_VBR;
    __HAL_LTDC_ENABLE_IT(&hltdc, LTDC_IT_RR);
}

/**
 * Wait until a job is done. It can also return earlier, so call it in a loop.
 */
static void mdma_wait(uint32_t layer_idx)
{
    mdma_t * m = &g_data.mdma[layer_idx];
    if(!m->failed) {
        SYNC_WAIT(&m->sync);
        return;
    }

    if(m->handle != NULL) {
        LV_LOG_ERROR("MDMA transfer error 0x%x, using only the CPU from now on", (unsigned int)m->handle->ErrorCode);
        m->handle = NULL;
    }

    /*Do every job, including the failed one, with the CPU. The interrupts don't touch the queue anymore.*/
    while(m->job_tail != m->job_head) {
        const mdma_job_t * job = &m->jobs[m->job_tail % MDMA_QUEUE_SIZE];
        if(job->src == NULL) {
            mdma_swap_start(layer_idx, job);
            while(m->swapping) SYNC_WAIT(&m->sync);
        }
        else {
            int32_t i;
            clean_invalidate_dcache();
            for(i = 0; i < job->row_count; i++) {
                lv_memcpy(job->dest + i * job->dest_stride, job->src + i * job->src_stride, job->row_size);
            }
            clean_dcache();
        }
        if(job->buf_idx != MDMA_NO_BUF) m->buf_busy[job->buf_idx] = false;
        m->job_tail++;
    }
}

/**
 * Wait until everything is in the framebuffer, and shown if there are two framebuffers.
 */
static void mdma_wait_idle(uint32_t layer_idx)
{
    while(g_data.mdma[layer_idx].job_head != g_data.mdma[layer_idx].job_tail) mdma_wait(layer_idx);
}

/**
 * Needed before the CPU writes to the framebuffer. If the framebuffer is cached, the cache can still contain
 * pixels which MDMA has overwritten in the RAM, and they would be written back together with the new ones.
 */
static void clean_invalidate_dcache(void)
{
#if defined(__CORTEX_M) && ((__CORTEX_M == 7) || (__CORTEX_M == 55))
    SCB_CleanInvalidateDCache();
#endif
}

static void mdma_done_callback(MDMA_HandleTypeDef * hmdma)
{
    uint32_t i;
    for(i = 0; i < MAX_LAYER; i++) {
        mdma_t * m = &g_data.mdma[i];
        /*The HAL can report both completion and error for one transfer*/
        if(m->handle != hmdma || !m->running || m->swapping) continue;

        if(hmdma->ErrorCode == HAL_MDMA_ERROR_NONE) {
            mdma_job_done_isr(i);
        }
        else {
            m->running = false;
            m->failed = true;
            SYNC_SIGNAL_ISR(&m->sync);
        }
    }
}

static void mdma_display_delete_cb(lv_event_t * e)
{
    lv_display_t * disp = lv_event_get_target(e);
    uint32_t layer_idx = (uint32_t)(uintptr_t)lv_display_get_driver_data(disp);
    mdma_t * m = &g_data.mdma[layer_idx];

    mdma_wait_idle(layer_idx);
    m->handle = NULL;
    m->buf = NULL;
    m->fb[1] = NULL;
    m->next_buf_idx = 0;
}
#endif /*LV_ST_LTDC_USE_MDMA_ROTATE*/

#if LV_ST_LTDC_USE_DMA2D_FLUSH
static void transfer_complete_callback(DMA2D_HandleTypeDef * hdma2d)
{
    DMA2D->IFCR = 0x3FU;
    uint32_t owner = g_data.dma2d_interrupt_owner;
    if(owner) {
        g_data.dma2d_interrupt_owner = 0;
        owner -= 1;
        SYNC_SIGNAL_ISR(&g_data.sync[owner]);
    }
}

static uint32_t get_dma2d_output_cf_from_layer_cf(uint32_t cf)
{
    switch(cf) {
        case LTDC_PIXEL_FORMAT_ARGB8888:
            return DMA2D_OUTPUT_ARGB8888;
        case LTDC_PIXEL_FORMAT_RGB888:
            return DMA2D_OUTPUT_RGB888;
        case LTDC_PIXEL_FORMAT_RGB565:
            return DMA2D_OUTPUT_RGB565;
        default:
            LV_ASSERT_MSG(0, "DMA2D cannot output to the LTDC color format");
    }
    return DMA2D_OUTPUT_ARGB8888;
}

static uint32_t get_dma2d_input_cf_from_lv_cf(uint32_t cf)
{
    switch(cf) {
        case LV_COLOR_FORMAT_ARGB8888:
            return DMA2D_INPUT_ARGB8888;
        case LV_COLOR_FORMAT_RGB888:
            return DMA2D_INPUT_RGB888;
        case LV_COLOR_FORMAT_RGB565:
            return DMA2D_INPUT_RGB565;
        case LV_COLOR_FORMAT_L8:
            return DMA2D_INPUT_L8;
        case LV_COLOR_FORMAT_AL88:
            return DMA2D_INPUT_AL88;
        case LV_COLOR_FORMAT_A8:
            return DMA2D_INPUT_A8;
        default:
            LV_ASSERT_MSG(0, "the LVGL color format is not a DMA2D input color format");
    }
    return DMA2D_INPUT_ARGB8888;
}
#endif /*LV_ST_LTDC_USE_DMA2D_FLUSH*/

#endif /*LV_USE_ST_LTDC*/
