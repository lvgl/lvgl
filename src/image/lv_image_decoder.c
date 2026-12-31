/**
 * @file lv_image_decoder.c
 *
 */

/*********************
 *      INCLUDES
 *********************/

#include "lv_image_decoder_private.h"
#include "../core/lv_global.h"
#include "../misc/cache/lv_cache.h"
#include "../misc/cache/instance/lv_image_cache.h"
#include "../misc/cache/instance/lv_image_header_cache.h"
#include "../misc/cache/lv_cache_entry.h"

/*********************
 *      DEFINES
 *********************/
#define img_decoder_ll_p &(LV_GLOBAL_DEFAULT()->img_decoder_ll)
#define img_cache_p (LV_GLOBAL_DEFAULT()->img_cache)
#define img_header_cache_p (LV_GLOBAL_DEFAULT()->img_header_cache)

#if LV_USE_OS != LV_OS_NONE
    #define img_decoder_info_lock_p &(LV_GLOBAL_DEFAULT()->img_decoder_info_lock)
    #define img_decoder_open_lock_p &(LV_GLOBAL_DEFAULT()->img_decoder_open_lock)
#else
    #define img_decoder_info_lock_p NULL
    #define img_decoder_open_lock_p NULL
#endif

/**********************
 *      TYPEDEFS
 **********************/

/**********************
 *  STATIC PROTOTYPES
 **********************/

static uint32_t img_width_to_stride(lv_image_header_t * header);

/**
 * Get the header info of an image source, and return the a pointer to the decoder that can open it.
 * @param dsc       Image descriptor containing the source and type of the image and other info.
 * @param header    The header of the image
 * @return The decoder that can open the image source or NULL if not found (or can't open it).
 */
static lv_image_decoder_t * image_decoder_get_info(lv_image_decoder_dsc_t * dsc, lv_image_header_t * header);

static lv_result_t try_cache(lv_image_decoder_dsc_t * dsc);

/**********************
 *  STATIC VARIABLES
 **********************/

/**********************
 *      MACROS
 **********************/

/**********************
 *   GLOBAL FUNCTIONS
 **********************/

/**
 * Initialize the image decoder module
 */
void lv_image_decoder_init(uint32_t image_cache_size, uint32_t image_header_count)
{
    lv_ll_init(img_decoder_ll_p, sizeof(lv_image_decoder_t));

    /*Initialize the cache*/
    if(lv_image_cache_init(image_cache_size) != LV_RESULT_OK) {
        LV_LOG_WARN("Image cache unavailable");
    }
    if(lv_image_header_cache_init(image_header_count) != LV_RESULT_OK) {
        LV_LOG_WARN("Image header cache unavailable");
    }

    lv_mutex_init(img_decoder_info_lock_p);
    lv_mutex_init(img_decoder_open_lock_p);
}

/**
 * Deinitialize the image decoder module
 */
void lv_image_decoder_deinit(void)
{
    if(img_cache_p != NULL) {
        lv_cache_destroy(img_cache_p, NULL);
        img_cache_p = NULL;
    }
    if(img_header_cache_p != NULL) {
        lv_cache_destroy(img_header_cache_p, NULL);
        img_header_cache_p = NULL;
    }

    lv_mutex_delete(img_decoder_info_lock_p);
    lv_mutex_delete(img_decoder_open_lock_p);

    lv_ll_clear(img_decoder_ll_p);
}

lv_result_t lv_image_decoder_get_info(const void * src, lv_image_header_t * header)
{
    LV_CHECK_ARG(src != NULL, return LV_RESULT_INVALID);
    LV_CHECK_ARG(header != NULL, return LV_RESULT_INVALID);

    LV_PROFILER_DECODER_BEGIN;
    lv_image_decoder_dsc_t dsc;
    lv_memzero(&dsc, sizeof(lv_image_decoder_dsc_t));
    dsc.src = src;
    dsc.src_type = lv_image_src_get_type(src);

    lv_mutex_lock(img_decoder_info_lock_p);
    lv_image_decoder_t * decoder = image_decoder_get_info(&dsc, header);
    lv_mutex_unlock(img_decoder_info_lock_p);

    LV_PROFILER_DECODER_END;
    return decoder ? LV_RESULT_OK : LV_RESULT_INVALID;
}

lv_result_t lv_image_decoder_open(lv_image_decoder_dsc_t * dsc, const void * src, const lv_draw_buf_interface_t * ifc,
                                  const lv_image_decoder_args_t * args)
{
    LV_CHECK_ARG(dsc != NULL, return LV_RESULT_INVALID);
    LV_CHECK_ARG(ifc != NULL, return LV_RESULT_INVALID);

    LV_PROFILER_DECODER_BEGIN;
    lv_memzero(dsc, sizeof(lv_image_decoder_dsc_t));

    if(src == NULL) {
        LV_PROFILER_DECODER_END;
        return LV_RESULT_INVALID;
    }
    dsc->src = src;
    dsc->src_type = lv_image_src_get_type(src);
    dsc->draw_buf_ifc = ifc;

    lv_mutex_lock(img_decoder_open_lock_p);

    if(lv_image_cache_is_enabled()) {
        dsc->cache = img_cache_p;
        /*Try cache first, unless we are told to ignore cache.*/
        if(!(args && args->no_cache)) {
            /*
            * Check the cache first
            * If the image is found in the cache, just return it.*/
            if(try_cache(dsc) == LV_RESULT_OK) {
                lv_mutex_unlock(img_decoder_open_lock_p);
                LV_PROFILER_DECODER_END;
                return LV_RESULT_OK;
            }
        }
    }

    /*Find the decoder that can open the image source, and get the header info in the same time.*/
    dsc->decoder = image_decoder_get_info(dsc, &dsc->header);
    if(dsc->decoder == NULL) {
        lv_mutex_unlock(img_decoder_open_lock_p);
        LV_PROFILER_DECODER_END;
        return LV_RESULT_INVALID;
    }

    /*Make a copy of args*/
    dsc->args = args ? *args : (lv_image_decoder_args_t) {
        .stride_align = LV_DRAW_BUF_STRIDE_ALIGN != 1,
        .premultiply = false,
        .no_cache = false,
        .use_indexed = false,
        .flush_cache = false,
    };

    /*
     * We assume that if a decoder can get the info, it can open the image.
     * If decoder open failed, free the source and return error.
     * If decoder open succeed, add the image to cache if enabled.
     * */
    LV_ASSERT(dsc->decoder->open_cb != NULL);
    LV_PROFILER_DECODER_BEGIN_TAG(dsc->decoder->name);
    lv_result_t res = dsc->decoder->open_cb(dsc->decoder, dsc, ifc);
    LV_PROFILER_DECODER_END_TAG(dsc->decoder->name);

    if(res == LV_RESULT_OK && dsc->cache_entry != NULL) {
        lv_image_cache_data_t * cached_data = lv_cache_entry_get_data(dsc->cache_entry);
        cached_data->header = dsc->header;
    }

    if(res == LV_RESULT_OK && dsc->decoded != NULL) {
        LV_ASSERT_MSG(dsc->decoded->ifc, "Invalid draw buffer");

        /* Flush the D-Cache if enabled and the image was successfully opened */
        if(dsc->args.flush_cache && dsc->decoded->is_cpu_buf) {
            lv_draw_buf_dcache_clean(dsc->decoded, NULL);
            LV_LOG_INFO("Flushed D-cache: src %p (%s) (W%d x H%d, cf: %d)",
                        src,
                        dsc->src_type == LV_IMAGE_SRC_FILE ? (const char *)src : "c-array",
                        dsc->decoded->header.w,
                        dsc->decoded->header.h,
                        dsc->decoded->header.cf);
        }
    }

    lv_mutex_unlock(img_decoder_open_lock_p);
    LV_PROFILER_DECODER_END;
    return res;
}

lv_result_t lv_image_decoder_get_area(lv_image_decoder_dsc_t * dsc, const lv_area_t * full_area,
                                      lv_area_t * decoded_area)
{
    LV_CHECK_ARG(dsc != NULL, return LV_RESULT_INVALID);
    LV_CHECK_ARG(full_area != NULL, return LV_RESULT_INVALID);
    LV_CHECK_ARG(decoded_area != NULL, return LV_RESULT_INVALID);

    LV_PROFILER_DECODER_BEGIN;
    lv_result_t res = LV_RESULT_INVALID;
    if(dsc->decoder->get_area_cb) {
        LV_PROFILER_DECODER_BEGIN_TAG(dsc->decoder->name);
        res = dsc->decoder->get_area_cb(dsc->decoder, dsc, dsc->draw_buf_ifc, full_area, decoded_area);
        LV_PROFILER_DECODER_END_TAG(dsc->decoder->name);
    }

    LV_PROFILER_DECODER_END;
    return res;
}

void lv_image_decoder_close(lv_image_decoder_dsc_t * dsc)
{
    if(dsc == NULL) return;

    LV_PROFILER_DECODER_BEGIN;
    if(!dsc->decoder) {
        LV_PROFILER_DECODER_END;
        return;
    }

    lv_mutex_lock(img_decoder_open_lock_p);

    if(dsc->decoder->close_cb) {
        LV_PROFILER_DECODER_BEGIN_TAG(dsc->decoder->name);
        dsc->decoder->close_cb(dsc->decoder, dsc);
        LV_PROFILER_DECODER_END_TAG(dsc->decoder->name);
    }

    if(lv_image_cache_is_enabled() && dsc->cache && dsc->cache_entry) {
        /*Decoded data is in cache, release it from cache's callback*/
        lv_cache_release(dsc->cache, dsc->cache_entry, NULL);
    }

    lv_mutex_unlock(img_decoder_open_lock_p);
    LV_PROFILER_DECODER_END;
}

/**
 * Create a new image decoder
 * @return pointer to the new image decoder
 */
lv_image_decoder_t * lv_image_decoder_create(void)
{
    lv_image_decoder_t * decoder;
    decoder = lv_ll_ins_head(img_decoder_ll_p);
    LV_ASSERT_MALLOC(decoder);
    if(decoder == NULL) return NULL;

    lv_memzero(decoder, sizeof(lv_image_decoder_t));

    return decoder;
}

void lv_image_decoder_delete(lv_image_decoder_t * decoder)
{
    if(decoder == NULL) return;

    lv_ll_remove(img_decoder_ll_p, decoder);
    lv_free(decoder);
}

lv_image_decoder_t * lv_image_decoder_get_next(lv_image_decoder_t * decoder)
{
    if(decoder == NULL)
        return lv_ll_get_head(img_decoder_ll_p);
    else
        return lv_ll_get_next(img_decoder_ll_p, decoder);
}

void lv_image_decoder_set_info_cb(lv_image_decoder_t * decoder, lv_image_decoder_info_f_t info_cb)
{
    LV_CHECK_ARG(decoder != NULL, return);

    decoder->info_cb = info_cb;
}

void lv_image_decoder_set_open_cb(lv_image_decoder_t * decoder, lv_image_decoder_open_f_t open_cb)
{
    LV_CHECK_ARG(decoder != NULL, return);

    decoder->open_cb = open_cb;
}

void lv_image_decoder_set_get_area_cb(lv_image_decoder_t * decoder, lv_image_decoder_get_area_cb_t get_area_cb)
{
    LV_CHECK_ARG(decoder != NULL, return);

    decoder->get_area_cb = get_area_cb;
}

void lv_image_decoder_set_close_cb(lv_image_decoder_t * decoder, lv_image_decoder_close_f_t close_cb)
{
    LV_CHECK_ARG(decoder != NULL, return);

    decoder->close_cb = close_cb;
}

lv_cache_entry_t * lv_image_decoder_add_to_cache(lv_image_decoder_t * decoder,
                                                 lv_image_cache_data_t * search_key,
                                                 const lv_draw_buf_interface_t * ifc,
                                                 const lv_draw_buf_t * decoded, void * user_data)
{
    LV_ASSERT(search_key != NULL);
    LV_ASSERT(ifc != NULL);
    LV_ASSERT(decoded != NULL);
    if(img_cache_p == NULL) return NULL;
    LV_PROFILER_DECODER_BEGIN;
    search_key->ifc = ifc;
    lv_cache_entry_t * cache_entry = lv_cache_add(img_cache_p, search_key, NULL);
    if(cache_entry == NULL) {
        LV_PROFILER_DECODER_END;
        return NULL;
    }

    lv_image_cache_data_t * cached_data;
    cached_data = lv_cache_entry_get_data(cache_entry);

    /*Set the cache entry to decoder data*/
    cached_data->decoded = decoded;
    if(cached_data->src_type == LV_IMAGE_SRC_FILE) {
        cached_data->src = lv_strdup(cached_data->src);
    }
    cached_data->user_data = user_data; /*Need to free data on cache invalidate instead of decoder_close*/
    cached_data->decoder = decoder;

    LV_PROFILER_DECODER_END;
    return cache_entry;
}

lv_draw_buf_t * lv_image_decoder_post_process(lv_image_decoder_dsc_t * dsc, lv_draw_buf_t * decoded)
{
    LV_CHECK_ARG(dsc != NULL, return decoded);
    LV_ASSERT(dsc->draw_buf_ifc != NULL);

    LV_PROFILER_DECODER_BEGIN;
    if(decoded == NULL) {
        LV_PROFILER_DECODER_END;
        return NULL; /*No need to adjust*/
    }

    lv_image_decoder_args_t * args = &dsc->args;
    if(args->stride_align && decoded->header.cf != LV_COLOR_FORMAT_RGB565A8) {
        uint32_t stride_expect = lv_draw_buf_get_stride(dsc->draw_buf_ifc, decoded->header.w, decoded->header.cf);
        if(decoded->header.stride != stride_expect) {
            LV_LOG_TRACE("Stride mismatch");
            lv_result_t res = lv_draw_buf_adjust_stride(decoded, stride_expect);
            if(res != LV_RESULT_OK) {
                lv_draw_buf_t * aligned = lv_draw_buf_create_image(dsc->draw_buf_ifc, decoded->header.w,
                                                                   decoded->header.h, decoded->header.cf);
                if(aligned == NULL) {
                    LV_LOG_ERROR("No memory for Stride adjust.");
                    LV_PROFILER_DECODER_END;
                    return NULL;
                }

                lv_draw_buf_copy(aligned, NULL, decoded, NULL);
                if(lv_draw_buf_has_flag(decoded, LV_IMAGE_FLAGS_PREMULTIPLIED)) {
                    lv_draw_buf_set_flag(aligned, LV_IMAGE_FLAGS_PREMULTIPLIED);
                }
                decoded = aligned;
            }
        }
    }

    /*Premultiply alpha channel*/
    if(args->premultiply
       && !LV_COLOR_FORMAT_IS_ALPHA_ONLY(decoded->header.cf)
       && lv_color_format_has_alpha(decoded->header.cf)
       && !lv_draw_buf_has_flag(decoded, LV_IMAGE_FLAGS_PREMULTIPLIED)
       && decoded->header.cf != LV_COLOR_FORMAT_ARGB8888_PREMULTIPLIED /*Hasn't done yet*/
      ) {
        LV_LOG_TRACE("Alpha premultiply.");
        if(!decoded->read_only) {
            /*Do it directly*/
            lv_draw_buf_premultiply(decoded);
        }
        else {
            lv_draw_buf_t * premultiplied = lv_draw_buf_create_image(dsc->draw_buf_ifc,
                                                                     decoded->header.w, decoded->header.h,
                                                                     decoded->header.cf);
            if(premultiplied == NULL) {
                LV_LOG_ERROR("No memory for premultiplying.");
                LV_PROFILER_DECODER_END;
                return NULL;
            }
            lv_draw_buf_copy(premultiplied, NULL, decoded, NULL);
            lv_draw_buf_premultiply(premultiplied);
            decoded = premultiplied;
        }
    }

    LV_PROFILER_DECODER_END;
    return decoded;
}

/**********************
 *   STATIC FUNCTIONS
 **********************/

static lv_image_decoder_t * image_decoder_get_info(lv_image_decoder_dsc_t * dsc, lv_image_header_t * header)
{
    LV_ASSERT(dsc != NULL);
    LV_ASSERT(header != NULL);
    LV_PROFILER_DECODER_BEGIN;
    lv_memzero(header, sizeof(lv_image_header_t));

    const void * src = dsc->src;
    lv_image_src_t src_type = dsc->src_type;

    if(src_type == LV_IMAGE_SRC_VARIABLE) {
        const lv_image_dsc_t * img_dsc = src;
        if(img_dsc->data == NULL) {
            LV_PROFILER_DECODER_END;
            return NULL;
        }
    }

    if(src_type == LV_IMAGE_SRC_FILE) LV_LOG_TRACE("Try to find decoder for %s", (const char *)src);
    else LV_LOG_TRACE("Try to find decoder for %p", src);

    lv_image_decoder_t * decoder;
    bool is_header_cache_enabled = lv_image_header_cache_is_enabled();

    if(is_header_cache_enabled && src_type == LV_IMAGE_SRC_FILE) {
        lv_image_header_cache_data_t search_key;
        search_key.src_type = src_type;
        search_key.src = src;

        lv_cache_entry_t * entry = lv_cache_acquire(img_header_cache_p, &search_key, NULL);

        if(entry) {
            lv_image_header_cache_data_t * cached_data = lv_cache_entry_get_data(entry);
            *header = cached_data->header;
            decoder = cached_data->decoder;
            lv_cache_release(img_header_cache_p, entry, NULL);

            LV_LOG_TRACE("Found decoder %s in header cache", decoder->name);
            LV_PROFILER_DECODER_END;
            return decoder;
        }
    }

    if(src_type == LV_IMAGE_SRC_FILE) {
        lv_fs_res_t fs_res = lv_fs_open(&dsc->file, src, LV_FS_MODE_RD);
        if(fs_res != LV_FS_RES_OK) {
            LV_LOG_ERROR("File open failed: %" LV_PRIu32, (uint32_t)fs_res);
            LV_PROFILER_DECODER_END;
            return NULL;
        }
    }

    /*Search the decoders*/
    LV_LL_READ(img_decoder_ll_p, decoder) {
        /*Info and Open callbacks are required*/
        if(decoder->info_cb && decoder->open_cb) {
            lv_fs_seek(&dsc->file, 0, LV_FS_SEEK_SET);
            LV_PROFILER_DECODER_BEGIN_TAG(decoder->name);
            lv_result_t res = decoder->info_cb(decoder, dsc, header);
            LV_PROFILER_DECODER_END_TAG(decoder->name);

            if(res == LV_RESULT_OK) {
                if(header->stride == 0) {
                    LV_LOG_INFO("Image decoder didn't set stride. Calculate it from width.");
                    header->stride = img_width_to_stride(header);
                }
                break;
            }
            else {
                LV_LOG_TRACE("Can't open image with decoder %s. Trying next decoder.", decoder->name);
            }
        }
    }

    if(decoder == NULL) LV_LOG_TRACE("No decoder found");
    else LV_LOG_TRACE("Found decoder %s", decoder->name);

    if(src_type == LV_IMAGE_SRC_FILE) {
        lv_fs_close(&dsc->file);
    }

    if(is_header_cache_enabled && src_type == LV_IMAGE_SRC_FILE && decoder) {
        lv_cache_entry_t * entry;
        lv_image_header_cache_data_t search_key;
        search_key.src_type = src_type;
        search_key.src = lv_strdup(src);
        search_key.decoder = decoder;
        search_key.header = *header;
        entry = lv_cache_add(img_header_cache_p, &search_key, NULL);

        if(entry == NULL) {
            if(src_type == LV_IMAGE_SRC_FILE) lv_free((void *)search_key.src);
            LV_PROFILER_DECODER_END;
            return NULL;
        }

        lv_cache_release(img_header_cache_p, entry, NULL);
    }

    LV_PROFILER_DECODER_END;
    return decoder;
}

static uint32_t img_width_to_stride(lv_image_header_t * header)
{
    LV_ASSERT(header != NULL);
    if(header->cf == LV_COLOR_FORMAT_RGB565A8) {
        return header->w * 2;
    }
    else {
        return ((uint32_t)header->w * lv_color_format_get_bpp(header->cf) + 7) >> 3;
    }
}

static lv_result_t try_cache(lv_image_decoder_dsc_t * dsc)
{
    LV_ASSERT(dsc != NULL);
    LV_PROFILER_DECODER_BEGIN;
    lv_cache_t * cache = dsc->cache;

    lv_image_cache_data_t search_key;
    search_key.src_type = dsc->src_type;
    search_key.src = dsc->src;
    search_key.ifc = dsc->draw_buf_ifc;

    lv_cache_entry_t * entry = lv_cache_acquire(cache, &search_key, NULL);

    if(entry) {
        lv_image_cache_data_t * cached_data = lv_cache_entry_get_data(entry);
        dsc->decoded = cached_data->decoded;
        dsc->decoder = (lv_image_decoder_t *)cached_data->decoder;
        dsc->header = cached_data->header;
        dsc->cache_entry = entry;     /*Save the cache to release it in decoder_close*/
        LV_PROFILER_DECODER_END;
        return LV_RESULT_OK;
    }

    LV_PROFILER_DECODER_END;
    return LV_RESULT_INVALID;
}
