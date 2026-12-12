/**
 * @file lv_draw_buf_g2d.c
 *
 */

/**
 * Copyright 2024 NXP
 *
 * SPDX-License-Identifier: MIT
 */

/*********************
 *      INCLUDES
 *********************/

#include "lv_draw_g2d.h"

#if LV_USE_DRAW_G2D
#include <g2d.h>
#include "lv_g2d_utils.h"

/*********************
 *      DEFINES
 *********************/


/**********************
 *      TYPEDEFS
 **********************/

/**********************
 *  STATIC PROTOTYPES
 **********************/

static lv_draw_buf_t * _alloc_g2d(const lv_draw_buf_interface_t * ifc, uint32_t w, uint32_t h,
                                  lv_color_format_t cf);

static lv_draw_buf_t * _alloc_cpu(const lv_draw_buf_interface_t * ifc, uint32_t w, uint32_t h,
                                  lv_color_format_t cf);

static void _free(const lv_draw_buf_interface_t * ifc, lv_draw_buf_t * buf);

static lv_draw_buf_t * _import(const lv_draw_buf_interface_t * ifc, void * data, uint32_t data_size,
                               uint32_t w, uint32_t h, lv_color_format_t cf, uint32_t stride,
                               lv_draw_buf_import_flag_t flags);

static lv_result_t _map(const lv_draw_buf_interface_t * ifc, lv_draw_buf_t * buf, const lv_area_t * area,
                        lv_draw_buf_access_t access, lv_draw_buf_mapping_t * mapping);

static void _unmap(const lv_draw_buf_interface_t * ifc, lv_draw_buf_mapping_t * mapping);

static lv_draw_g2d_buf_t * _buf_create(uint32_t w, uint32_t h, lv_color_format_t cf, uint32_t stride,
                                       void * data, uint32_t data_size);

/**********************
 *  STATIC VARIABLES
 **********************/

/**********************
 *      MACROS
 **********************/

/**********************
 *   GLOBAL FUNCTIONS
 **********************/

/*
 * Map and unmap maintain the data cache, so that the CPU and G2D see each other's writes. There is no `finish_cb`
 * because every draw waits for G2D (`g2d_finish()`).
 */
void lv_draw_buf_g2d_init_interface(lv_draw_g2d_unit_t * u)
{
    u->buf_ifc = (lv_draw_buf_interface_t) {
        .alloc_display_cb = _alloc_g2d,
        .alloc_layer_cb = _alloc_g2d,
        /*G2D draws neither images nor glyphs: keep them out of the contiguous memory G2D needs*/
        .alloc_image_cb = _alloc_cpu,
        .alloc_glyph_cb = _alloc_cpu,
        .free_cb = _free,
        .map_cb = _map,
        .unmap_cb = _unmap,
        .import_cb = _import,
        .import_unaligned_cb = lv_draw_buf_import_copy,
        .ctx = u,
    };
}

struct g2d_buf * lv_draw_g2d_buf_get_mem(const lv_draw_buf_t * buf)
{
    if(buf == NULL) return NULL;
    LV_ASSERT_NULL(buf->ifc);
    if(buf->ifc->map_cb != _map) return NULL;
    return ((const lv_draw_g2d_buf_t *)buf)->g2d;
}

struct g2d_buf * lv_draw_g2d_buf_access(lv_draw_buf_t * buf, lv_draw_buf_access_t access)
{
    LV_PROFILER_DRAW_BEGIN;
    struct g2d_buf * mem = lv_draw_g2d_buf_get_mem(buf);
    if(mem == NULL) {
        LV_PROFILER_DRAW_END;
        return NULL;
    }

    lv_draw_g2d_buf_t * g2d_buf = (lv_draw_g2d_buf_t *)buf;
    if(g2d_buf->cpu_dirty) {
        /*Write the CPU's lines back, so the device reads them and they can't overwrite what it writes later*/
        g2d_cache_op(mem, G2D_CACHE_CLEAN);
        g2d_buf->cpu_dirty = false;
    }
    if(access != LV_DRAW_BUF_ACCESS_READ) {
        g2d_buf->gpu_wrote = true;
    }
    LV_PROFILER_DRAW_END;
    return mem;
}

/**********************
 *   STATIC FUNCTIONS
 **********************/

/*
 * Allocate a buffer in G2D memory (`g2d_alloc()`, cacheable), for layers and displays.
 */
static lv_draw_buf_t * _alloc_g2d(const lv_draw_buf_interface_t * ifc, uint32_t w, uint32_t h,
                                  lv_color_format_t cf)
{
    LV_PROFILER_DRAW_BEGIN;
    const uint32_t stride = lv_draw_buf_get_stride(ifc, w, cf);
    const uint32_t size = lv_draw_buf_calculate_size(w, h, cf, stride);

    /*Cacheable: the CPU draws what G2D can't, and lv_draw_g2d_buf_access() and map keep the cache in sync*/
    struct g2d_buf * mem = g2d_alloc((int)size, 1);
    if(mem == NULL) {
        LV_LOG_WARN("No G2D memory: %"LV_PRIu32"x%"LV_PRIu32", cf: %d, %"LV_PRIu32" bytes", w, h, cf, size);
        LV_PROFILER_DRAW_END;
        return NULL;
    }

    lv_draw_g2d_buf_t * g2d_buf = _buf_create(w, h, cf, stride, mem->buf_vaddr, size);
    if(g2d_buf == NULL) {
        g2d_free(mem);
        LV_PROFILER_DRAW_END;
        return NULL;
    }
    g2d_buf->g2d = mem;
    LV_PROFILER_DRAW_END;
    return &g2d_buf->cpu.base;
}

/*
 * Allocate a buffer in heap memory, for images and glyphs, so G2D memory is kept for what G2D draws into. `g2d` is
 * NULL for it.
 */
static lv_draw_buf_t * _alloc_cpu(const lv_draw_buf_interface_t * ifc, uint32_t w, uint32_t h,
                                  lv_color_format_t cf)
{
    LV_PROFILER_DRAW_BEGIN;
    const uint32_t stride = lv_draw_buf_get_stride(ifc, w, cf);
    const uint32_t align = lv_draw_buf_get_align(ifc);
    const uint32_t size = lv_draw_buf_calculate_size(w, h, cf, stride);

    uint8_t * unaligned = lv_malloc(size + align - 1);
    if(unaligned == NULL) {
        LV_LOG_WARN("No memory: %"LV_PRIu32"x%"LV_PRIu32", cf: %d, %"LV_PRIu32" bytes", w, h, cf, size);
        LV_PROFILER_DRAW_END;
        return NULL;
    }

    lv_draw_g2d_buf_t * g2d_buf = _buf_create(w, h, cf, stride,
                                              (uint8_t *)LV_ROUND_UP((lv_uintptr_t)unaligned, align), size);
    if(g2d_buf == NULL) {
        lv_free(unaligned);
        LV_PROFILER_DRAW_END;
        return NULL;
    }
    g2d_buf->cpu.unaligned_data = unaligned;
    LV_PROFILER_DRAW_END;
    return &g2d_buf->cpu.base;
}

static void _free(const lv_draw_buf_interface_t * ifc, lv_draw_buf_t * buf)
{
    LV_UNUSED(ifc);
    LV_PROFILER_DRAW_BEGIN;
    lv_draw_g2d_buf_t * g2d_buf = (lv_draw_g2d_buf_t *)buf;
    if(g2d_buf->g2d) {
        g2d_free(g2d_buf->g2d);
    }
    else if(!buf->imported) {
        lv_free(g2d_buf->cpu.unaligned_data);
    }
    g2d_buf->cpu.unaligned_data = NULL;
    g2d_buf->cpu.data = NULL;

    /*Poison the magic before freeing so UAF access can be detected*/
    buf->header.magic = LV_IMAGE_HEADER_DEADBEEF;
    lv_free(g2d_buf);
    LV_PROFILER_DRAW_END;
}

/*
 * Import memory as a buffer with no `g2d`: nothing is copied and G2D can't draw into it. Layouts it doesn't take are
 * copied into a heap image buffer by `lv_draw_buf_import_copy()`, for read-only imports only.
 */
static lv_draw_buf_t * _import(const lv_draw_buf_interface_t * ifc, void * data, uint32_t data_size,
                               uint32_t w, uint32_t h, lv_color_format_t cf, uint32_t stride,
                               lv_draw_buf_import_flag_t flags)
{
    LV_UNUSED(ifc);
    LV_UNUSED(flags);
    /*CPU memory: G2D can't reach it, so the CPU draws into and from it*/
    lv_draw_g2d_buf_t * g2d_buf = _buf_create(w, h, cf, stride, data, data_size);
    return g2d_buf ? &g2d_buf->cpu.base : NULL;
}

/*
 * Map as plain CPU memory. If G2D wrote the buffer (`gpu_wrote`), the data cache of the whole buffer is invalidated
 * once first, for every access mode, because `g2d_cache_op()` works on a whole `g2d_buf`. Heap buffers get no cache
 * operations.
 */
static lv_result_t _map(const lv_draw_buf_interface_t * ifc, lv_draw_buf_t * buf, const lv_area_t * area,
                        lv_draw_buf_access_t access, lv_draw_buf_mapping_t * mapping)
{
    LV_PROFILER_DRAW_BEGIN;
    lv_draw_g2d_buf_t * g2d_buf = (lv_draw_g2d_buf_t *)buf;
    if(g2d_buf->gpu_wrote) {
        /*Drop the stale lines so the CPU sees what the device wrote. None is dirty: the device's access cleaned
         *them. g2d_cache_op() works on whole buffers only*/
        g2d_cache_op(g2d_buf->g2d, G2D_CACHE_INVALIDATE);
        g2d_buf->gpu_wrote = false;
    }
    lv_result_t ret_ = lv_draw_buf_cpu_map(ifc, buf, area, access, mapping);
    LV_PROFILER_DRAW_END;
    return ret_;
}

/*
 * Mark G2D memory `cpu_dirty` after WRITE and RW, so the cache is cleaned at the next access by G2D instead of after
 * every CPU draw.
 */
static void _unmap(const lv_draw_buf_interface_t * ifc, lv_draw_buf_mapping_t * mapping)
{
    LV_UNUSED(ifc);
    LV_PROFILER_DRAW_BEGIN;
    lv_draw_g2d_buf_t * g2d_buf = (lv_draw_g2d_buf_t *)mapping->buf;
    /*Clean when a device uses the buffer next (lv_draw_g2d_buf_access()), not after every CPU draw*/
    if(g2d_buf->g2d && mapping->access != LV_DRAW_BUF_ACCESS_READ) {
        g2d_buf->cpu_dirty = true;
    }
    LV_PROFILER_DRAW_END;
}

static lv_draw_g2d_buf_t * _buf_create(uint32_t w, uint32_t h, lv_color_format_t cf, uint32_t stride,
                                       void * data, uint32_t data_size)
{
    LV_PROFILER_DRAW_BEGIN;
    lv_draw_g2d_buf_t * g2d_buf = lv_malloc_zeroed(sizeof(*g2d_buf));
    if(g2d_buf == NULL) {
        LV_PROFILER_DRAW_END;
        return NULL;
    }
    lv_draw_buf_cpu_init(&g2d_buf->cpu, w, h, cf, stride, data, data_size);
    LV_PROFILER_DRAW_END;
    return g2d_buf;
}

#endif /*LV_USE_DRAW_G2D*/
