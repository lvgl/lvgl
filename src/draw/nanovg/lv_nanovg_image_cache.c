/**
 * @file lv_nanovg_image_cache.c
 *
 */

/*********************
 *      INCLUDES
 *********************/

#include "lv_nanovg_image_cache.h"

#if LV_USE_DRAW_NANOVG

#include "lv_draw_nanovg_private.h"
#include "lv_nanovg_utils.h"
#include "../../image/lv_image_decoder_private.h"
#include "../../misc/lv_pending.h"
#include "../../misc/cache/lv_cache_entry.h"
#include "../../misc/cache/class/lv_cache_lru_rb.h"

/*********************
*      DEFINES
*********************/

/**********************
*      TYPEDEFS
**********************/

typedef struct {
    /* context */
    lv_draw_nanovg_unit_t * u;

    /* key */
    lv_image_header_t header;
    const uint8_t * data;
    int image_flags;

    /* the decoded image, only while the texture is created */
    const lv_draw_buf_t * src_buf;

    /* for drop search */
    const void * src;
    lv_image_src_t src_type;

    /* value */
    int image_handle;
} image_item_t;

/**********************
*  STATIC PROTOTYPES
**********************/

static bool create_image_item(image_item_t * item);
static int image_get_handle_uncached(struct _lv_draw_nanovg_unit_t * u, image_item_t * item, const void * src);

static void image_cache_release_cb(void * entry, void * user_data);
static void decoded_dsc_close_cb(void * dsc, void * user_data);
static void image_uncached_free_cb(void * obj, void * user_data);
static inline bool image_create_cb(image_item_t * item, void * user_data);
static void image_free_cb(image_item_t * item, void * user_data);
static lv_cache_compare_res_t image_compare_cb(const image_item_t * lhs, const image_item_t * rhs);
static void image_cache_drop_collect_cb(void * elem);

/**********************
*  STATIC VARIABLES
**********************/

/**********************
*      MACROS
**********************/

/**********************
*   GLOBAL FUNCTIONS
**********************/

void lv_nanovg_image_cache_init(struct _lv_draw_nanovg_unit_t * u)
{
    LV_ASSERT_NULL(u);
    LV_ASSERT(u->image_cache == NULL);
    LV_ASSERT(u->image_pending == NULL);

    const lv_cache_ops_t ops = {
        .compare_cb = (lv_cache_compare_cb_t)image_compare_cb,
        .create_cb = (lv_cache_create_cb_t)image_create_cb,
        .free_cb = (lv_cache_free_cb_t)image_free_cb,
    };

    u->image_cache = lv_cache_create(&lv_cache_class_lru_rb_count, sizeof(image_item_t), LV_NANOVG_IMAGE_CACHE_CNT, ops);
    lv_cache_set_name(u->image_cache, "NVG_IMAGE");
    u->image_pending = lv_pending_create(sizeof(lv_cache_entry_t *), 4);
    lv_pending_set_free_cb(u->image_pending, image_cache_release_cb, u->image_cache);

    u->decoded_dsc_pending = lv_pending_create(sizeof(lv_image_decoder_dsc_t), 4);
    lv_pending_set_free_cb(u->decoded_dsc_pending, decoded_dsc_close_cb, NULL);

    /* Non-cached (modifiable) images upload a fresh texture each frame; track their
     * handles here so they're deleted at end of frame (same lifecycle as image_pending). */
    u->image_uncached_pending = lv_pending_create(sizeof(int), 4);
    lv_pending_set_free_cb(u->image_uncached_pending, image_uncached_free_cb, u);

    lv_ll_init(&u->image_drop_ll, sizeof(image_item_t));
}

void lv_nanovg_image_cache_deinit(struct _lv_draw_nanovg_unit_t * u)
{
    LV_ASSERT_NULL(u);
    LV_ASSERT(u->image_cache);
    LV_ASSERT(u->image_pending);

    lv_pending_destroy(u->image_uncached_pending);
    u->image_uncached_pending = NULL;

    lv_pending_destroy(u->image_pending);
    u->image_pending = NULL;

    lv_pending_destroy(u->decoded_dsc_pending);
    u->decoded_dsc_pending = NULL;

    lv_cache_destroy(u->image_cache, NULL);
    u->image_cache = NULL;
}

int lv_nanovg_image_cache_get_handle(struct _lv_draw_nanovg_unit_t * u,
                                     const void * src,
                                     int * image_flags,
                                     lv_image_header_t * header)
{
    LV_PROFILER_DRAW_BEGIN;

    LV_ASSERT_NULL(u);
    LV_ASSERT_NULL(src);

    lv_image_decoder_args_t args;
    lv_memzero(&args, sizeof(lv_image_decoder_args_t));

    lv_image_decoder_dsc_t decoder_dsc;
    lv_result_t res = lv_image_decoder_open(&decoder_dsc, src, &u->buf_ifc, &args);
    if(res != LV_RESULT_OK) {
        lv_image_src_t type = lv_image_src_get_type(src);
        LV_UNUSED(type);
        LV_LOG_WARN("Failed to open image: type: %d, src: %p (%s)", type, src,
                    type == LV_IMAGE_SRC_FILE ? (const char *)src : "var");
        LV_PROFILER_DRAW_END;
        return -1;
    }

    const lv_draw_buf_t * decoded = decoder_dsc.decoded;
    lv_nanovg_fbo_t * fbo = lv_draw_nanovg_buf_get_fbo(decoded);
    if(fbo) {
        /* The image is already on the GPU: draw its FBO, nothing to upload or cache */
        if(header) {
            *header = decoded->header;
        }
        /* Only creating a texture sets its wrap mode, so tell the caller to tile this one itself */
        *image_flags &= ~(NVG_IMAGE_REPEATX | NVG_IMAGE_REPEATY);
        int handle = lv_draw_nanovg_buf_get_image(decoded, *image_flags);
        lv_pending_add(u->decoded_dsc_pending, &decoder_dsc);
        LV_PROFILER_DRAW_END;
        return handle;
    }
    /* assemble the whole image for decoders that only give tiles */
    lv_draw_buf_t * full = NULL;
    if(decoded == NULL && decoder_dsc.decoder->get_area_cb) {
        full = lv_draw_buf_create_image(lv_draw_buf_get_cpu_interface(), decoder_dsc.header.w, decoder_dsc.header.h,
                                        decoder_dsc.header.cf);
        if(full == NULL) {
            lv_image_decoder_close(&decoder_dsc);
            LV_LOG_ERROR("Failed to allocate the image to decode tiles into");
            LV_PROFILER_DRAW_END;
            return -1;
        }
        lv_draw_buf_clear(full, NULL);
        lv_area_t full_area;
        lv_area_set(&full_area, 0, 0, decoder_dsc.header.w - 1, decoder_dsc.header.h - 1);

        /* LV_COORD_MIN tells the decoder to start from the first tile */
        lv_area_t tile_area;
        lv_area_set(&tile_area, LV_COORD_MIN, LV_COORD_MIN, LV_COORD_MIN, LV_COORD_MIN);

        while(lv_image_decoder_get_area(&decoder_dsc, &full_area, &tile_area) == LV_RESULT_OK) {
            /* tile_area is relative to the image, and the tile buffer is exactly its size */
            lv_draw_buf_copy(full, &tile_area, (lv_draw_buf_t *)decoder_dsc.decoded, NULL);
        }
        decoded = full;
    }

    const lv_draw_buf_cpu_t * cpu_buf = lv_draw_buf_cpu_get(decoded);
    if(cpu_buf == NULL || cpu_buf->data == NULL) {
        lv_image_decoder_close(&decoder_dsc);
        lv_draw_buf_destroy(full);
        LV_LOG_ERROR("image data is NULL");
        LV_PROFILER_DRAW_END;
        return -1;
    }
    LV_ASSERT(decoded != NULL);

    if(header) {
        *header = decoded->header;
    }

    image_item_t item = { 0 };
    item.u = u;
    item.header = decoded->header;
    item.data = cpu_buf->data;
    item.src_buf = decoded;
    item.image_flags = *image_flags;
    item.src = src;
    item.src_type = lv_image_src_get_type(src);
    item.image_handle = -1;  /* Mark as not yet created */

    /* Cache the GPU texture only for sources the image decoder cached (stable identity).
     * "Use directly" sources (canvas/snapshot/lottie draw buffers) have no cache_entry:
     * their pixels can change in place at the same address, so caching would go stale. */
    if(!decoder_dsc.cache_entry) {
        int image_handle = image_get_handle_uncached(u, &item, src);
        lv_image_decoder_close(&decoder_dsc);
        lv_draw_buf_destroy(full);
        LV_PROFILER_DRAW_END;
        return image_handle;
    }

    lv_cache_entry_t * cache_node_entry = lv_cache_acquire_or_create(u->image_cache, &item, NULL);
    if(cache_node_entry == NULL && lv_cache_get_free_size(u->image_cache, NULL) == 0) {
        LV_LOG_INFO("image cache is full, release all pending cache entries");
        lv_nanovg_end_frame(u);
        cache_node_entry = lv_cache_acquire_or_create(u->image_cache, &item, NULL);
    }

    if(cache_node_entry == NULL) {
        LV_LOG_ERROR("image cache creating failed");
        lv_image_decoder_close(&decoder_dsc);
        lv_draw_buf_destroy(full);
        LV_PROFILER_DRAW_END;
        return -1;
    }

    lv_image_decoder_close(&decoder_dsc);
    lv_draw_buf_destroy(full);

    /* Add the new entry to the pending list */
    lv_pending_add(u->image_pending, &cache_node_entry);

    image_item_t * image_item = lv_cache_entry_get_data(cache_node_entry);

    LV_PROFILER_DRAW_END;
    return image_item->image_handle;
}

void lv_nanovg_image_cache_drop(struct _lv_draw_nanovg_unit_t * u, const void * src)
{
    LV_ASSERT_NULL(u);
    LV_UNUSED(src);
    if(src == NULL) {
        lv_cache_drop_all(u->image_cache, NULL);
        return;
    }

    u->image_drop_src = src;

    lv_iter_t * iter = lv_cache_iter_create(u->image_cache);
    LV_ASSERT_NULL(iter);

    /* Collect all cache entries that match the drop source */
    lv_iter_inspect(iter, image_cache_drop_collect_cb);

    image_item_t * drop_item;
    LV_LL_READ(&u->image_drop_ll, drop_item) {
        lv_cache_drop(u->image_cache, drop_item, NULL);
    }

    lv_ll_clear(&u->image_drop_ll);
    lv_iter_destroy(iter);
    u->image_drop_src = NULL;
}

/**********************
*   STATIC FUNCTIONS
**********************/

static void image_cache_release_cb(void * entry, void * user_data)
{
    lv_cache_entry_t ** entry_p = entry;
    lv_cache_t * cache = user_data;
    lv_cache_release(cache, * entry_p, NULL);
}

static void decoded_dsc_close_cb(void * dsc, void * user_data)
{
    LV_UNUSED(user_data);
    lv_image_decoder_close(dsc);
}

static void image_uncached_free_cb(void * obj, void * user_data)
{
    int handle = *(int *)obj;
    lv_draw_nanovg_unit_t * u = user_data;
    if(handle > 0) {
        nvgDeleteImage(u->vg, handle);
    }
}

/**
 * Create a one-off (non-cached) texture for a modifiable image. The texture is queued
 * for deletion at the end of the frame so it doesn't leak. The caller owns closing the
 * image decoder.
 * @return the image handle, or -1 on failure
 */
static int image_get_handle_uncached(struct _lv_draw_nanovg_unit_t * u, image_item_t * item, const void * src)
{
    if(!create_image_item(item)) {
        return -1;
    }

    /* Queue the fresh texture for deletion at end of frame. */
    lv_pending_add(u->image_uncached_pending, &item->image_handle);

    /* create_image_item() strdup's the path for FILE sources so a cached entry can own
     * it. This item is not cached, so free that copy to avoid leaking it. */
    if(item->src_type == LV_IMAGE_SRC_FILE && item->src != src) {
        lv_free((void *)item->src);
        item->src = NULL;
    }

    return item->image_handle;
}

static inline bool image_create_cb(image_item_t * item, void * user_data)
{
    LV_UNUSED(user_data);
    return create_image_item(item);
}

static bool create_image_item(image_item_t * item)
{
    const uint32_t w = item->header.w;
    const uint32_t h = item->header.h;
    const lv_color_format_t cf = item->header.cf;
    const uint32_t stride = item->header.stride;
    enum NVGtexture nvg_tex_type = NVG_TEXTURE_BGRA;
    item->image_handle = -1;

    /* Determine texture type and pixel size based on color format */
    switch(cf) {
        case LV_COLOR_FORMAT_A8:
            nvg_tex_type = NVG_TEXTURE_ALPHA;
            break;

        case LV_COLOR_FORMAT_ARGB8888:
        case LV_COLOR_FORMAT_ARGB8888_PREMULTIPLIED:
            nvg_tex_type = NVG_TEXTURE_BGRA;
            break;

        case LV_COLOR_FORMAT_XRGB8888:
            nvg_tex_type = NVG_TEXTURE_BGRX;
            break;

        case LV_COLOR_FORMAT_RGB888:
            nvg_tex_type = NVG_TEXTURE_BGR;
            break;

        case LV_COLOR_FORMAT_RGB565:
            nvg_tex_type = NVG_TEXTURE_RGB565;
            break;

        default:
            LV_LOG_ERROR("Unsupported image format: %d", cf);
            return false;
    }

    /* Check if stride is tightly packed */
    uint32_t tight_stride = (w * lv_color_format_get_bpp(cf) + 7) >> 3;
    const lv_draw_buf_t * pixels_buf = item->src_buf;
    if(stride == tight_stride) {
        /* Stride matches, use source buffer directly (zero-copy) */
        LV_LOG_TRACE("Image stride matches: %" LV_PRIu32, stride);
    }
    else {
        /* Stride doesn't match, need to copy with tight alignment */
        pixels_buf = lv_nanovg_reshape_global_image(item->u, cf, w, h);
        if(!pixels_buf) {
            LV_LOG_ERROR("Failed to allocate temp buffer for stride conversion");
            return false;
        }

        lv_draw_buf_copy((lv_draw_buf_t *)pixels_buf, NULL, item->src_buf, NULL);
        LV_LOG_TRACE("Image stride converted: %" LV_PRIu32 " -> %" LV_PRIu32, stride, tight_stride);
    }

    lv_draw_buf_mapping_t mapping;
    if(lv_draw_buf_map((lv_draw_buf_t *)pixels_buf, NULL, LV_DRAW_BUF_ACCESS_READ, &mapping) != LV_RESULT_OK) {
        LV_LOG_ERROR("Failed to map the image");
        return false;
    }

    int flags = item->image_flags;
    if(cf == LV_COLOR_FORMAT_ARGB8888_PREMULTIPLIED
       || lv_draw_buf_has_flag(item->src_buf, LV_IMAGE_FLAGS_PREMULTIPLIED)) {
        flags |= NVG_IMAGE_PREMULTIPLIED;
    }

    LV_PROFILER_DRAW_BEGIN_TAG("nvgCreateImage");
    int image_handle = nvgCreateImage(item->u->vg, w, h, flags, nvg_tex_type, mapping.data);
    LV_PROFILER_DRAW_END_TAG("nvgCreateImage");
    lv_draw_buf_unmap(&mapping);

    /* nvgCreateImage() returns 0 on failure in the GL backends; valid handles are > 0. */
    if(image_handle <= 0) {
        return false;
    }

    if(item->src_type == LV_IMAGE_SRC_FILE) {
        item->src = lv_strdup(item->src);
        LV_ASSERT_MALLOC(item->src);
    }

    item->image_handle = image_handle;
    return true;
}

static void image_free_cb(image_item_t * item, void * user_data)
{
    LV_UNUSED(user_data);
    LV_PROFILER_DRAW_BEGIN;
    LV_LOG_TRACE("image_handle: %d", item->image_handle);

    /* free_cb also runs for entries whose create_cb failed (e.g. unsupported format):
     * those keep image_handle == -1 and a borrowed src pointer that must not be freed.
     * nvgCreateImage() returns 0 on failure, so a created image always has handle > 0. */
    bool created = (item->image_handle > 0);

    nvgDeleteImage(item->u->vg, item->image_handle); /* safe no-op for invalid handles */
    item->image_handle = -1;

    /* For FILE entries src is strdup'd in create_cb, so only free it when create succeeded. */
    if(item->src_type == LV_IMAGE_SRC_FILE && created) {
        lv_free((void *)item->src);
    }
    item->src = NULL;
    item->src_type = LV_IMAGE_SRC_UNKNOWN;

    LV_PROFILER_DRAW_END;
}

static lv_cache_compare_res_t image_compare_cb(const image_item_t * lhs, const image_item_t * rhs)
{
    if(lhs->image_flags != rhs->image_flags) {
        return lhs->image_flags > rhs->image_flags ? 1 : -1;
    }

    int cmp_res = lv_memcmp(&lhs->header, &rhs->header, sizeof(lv_image_header_t));
    if(cmp_res != 0) {
        return cmp_res > 0 ? 1 : -1;
    }

    if(lhs->data != rhs->data) {
        return lhs->data > rhs->data ? 1 : -1;
    }

    return 0;
}

static void image_cache_drop_collect_cb(void * elem)
{
    /**
     * If the cache is deleted during the traversal process,
     * it will cause iter to become invalid.
     * Therefore, we will first add it to the drop collection list and postpone the deletion.
     */
    LV_ASSERT_NULL(elem);
    image_item_t * item = elem;
    const void * src = item->u->image_drop_src;
    LV_ASSERT_NULL(src);

    /* A live cache entry always has a valid src (set in get_handle/create_cb). */
    LV_ASSERT_NULL(item->src);

    /* Use the entry's own src_type to decide comparison method.
     * Using the incoming src's type would incorrectly strcmp on VARIABLE entries
     * whose src pointer may have been freed by lv_draw_buf_destroy(). */
    if((item->src_type == LV_IMAGE_SRC_FILE && lv_image_src_get_type(src) == LV_IMAGE_SRC_FILE
        && lv_strcmp(item->src, src) == 0)
       || ((item->src_type == LV_IMAGE_SRC_VARIABLE || item->src_type == LV_IMAGE_SRC_DRAW_BUF) && item->src == src)) {
        image_item_t * drop_item = lv_ll_ins_tail(&item->u->image_drop_ll);
        LV_ASSERT_MALLOC(drop_item);
        *drop_item = *item;
    }
}

#endif /*LV_USE_DRAW_NANOVG*/
