/**
* @file lv_image_cache.c
*
 */

/*********************
 *      INCLUDES
 *********************/

#include "../../../image/lv_image_decoder_private.h"
#include "../../../core/lv_global.h"
#include "../../../misc/lv_iter_private.h"

#include "lv_image_cache.h"
#include "lv_image_header_cache.h"
#include "../lv_cache_entry.h"

/*********************
 *      DEFINES
 *********************/

#define CACHE_NAME  "IMAGE"

#define img_cache_p (LV_GLOBAL_DEFAULT()->img_cache)

/**********************
 *      TYPEDEFS
 **********************/

/**********************
 *  STATIC PROTOTYPES
 **********************/

static lv_cache_compare_res_t image_cache_compare_cb(const lv_image_cache_data_t * lhs,
                                                     const lv_image_cache_data_t * rhs);
static void image_cache_free_cb(lv_image_cache_data_t * entry, void * user_data);
static bool find_any_interface(lv_image_cache_data_t * search_key);
static void iter_inspect_cb(void * elem);

/**********************
 *  GLOBAL VARIABLES
 **********************/

/**********************
 *  STATIC VARIABLES
 **********************/

/**********************
 *      MACROS
 **********************/

/**********************
 *   GLOBAL FUNCTIONS
 **********************/

lv_result_t lv_image_cache_init(uint32_t size)
{
    if(img_cache_p != NULL) {
        return LV_RESULT_OK;
    }

    img_cache_p = lv_cache_create(&lv_cache_class_lru_rb_size,
    sizeof(lv_image_cache_data_t), size, (lv_cache_ops_t) {
        .compare_cb = (lv_cache_compare_cb_t) image_cache_compare_cb,
        .create_cb = NULL,
        .free_cb = (lv_cache_free_cb_t) image_cache_free_cb,
    });

    lv_cache_set_name(img_cache_p, CACHE_NAME);
    return img_cache_p != NULL ? LV_RESULT_OK : LV_RESULT_INVALID;
}

void lv_image_cache_resize(uint32_t new_size, bool evict_now)
{
    if(img_cache_p == NULL) return;
    lv_cache_set_max_size(img_cache_p, new_size, NULL);
    if(evict_now) {
        lv_cache_reserve(img_cache_p, new_size, NULL);
    }
}

void lv_image_cache_drop(const void * src)
{
    /*If user invalidate image, the header cache should be invalidated too.*/
    lv_image_header_cache_drop(src);

    /*Notify draw units to invalidate any cached resources (e.g., GPU textures) for this image source.*/
    lv_draw_unit_send_event(NULL, LV_EVENT_INVALIDATE_AREA, (void *)src);

    if(img_cache_p == NULL) return;
    if(src == NULL) {
        lv_cache_drop_all(img_cache_p, NULL);
        return;
    }

    /*Drop the entries of every interface*/
    lv_image_cache_data_t search_key = {
        .src = src,
        .src_type = lv_image_src_get_type(src),
    };
    while(find_any_interface(&search_key)) {
        lv_cache_drop(img_cache_p, &search_key, NULL);
    }
}

bool lv_image_cache_is_enabled(void)
{
    return img_cache_p != NULL && lv_cache_is_enabled(img_cache_p);
}

lv_iter_t * lv_image_cache_iter_create(void)
{
    if(img_cache_p == NULL) return NULL;
    return lv_cache_iter_create(img_cache_p);
}

void lv_image_cache_dump(void)
{
    lv_iter_t * iter = lv_image_cache_iter_create();
    if(iter == NULL) return;

    LV_LOG_USER("Image cache dump:");
    LV_LOG_USER("\tsize\tdata_size\tcf\trc\ttype\tdecoded\t\t\tsrc");
    lv_iter_inspect(iter, iter_inspect_cb);
    lv_iter_destroy(iter);
}

/**********************
 *   STATIC FUNCTIONS
 **********************/

inline static lv_cache_compare_res_t image_cache_common_compare(const void * lhs_src, lv_image_src_t lhs_src_type,
                                                                const void * rhs_src, lv_image_src_t rhs_src_type)
{
    if(lhs_src_type == rhs_src_type) {
        if(lhs_src_type == LV_IMAGE_SRC_FILE) {
            int32_t cmp_res = lv_strcmp(lhs_src, rhs_src);
            if(cmp_res != 0) {
                return cmp_res > 0 ? 1 : -1;
            }
        }
        else if(lhs_src_type == LV_IMAGE_SRC_VARIABLE || lhs_src_type == LV_IMAGE_SRC_DRAW_BUF) {
            if(lhs_src != rhs_src) {
                return lhs_src > rhs_src ? 1 : -1;
            }
        }
        return 0;
    }
    return lhs_src_type > rhs_src_type ? 1 : -1;
}

static lv_cache_compare_res_t image_cache_compare_cb(
    const lv_image_cache_data_t * lhs,
    const lv_image_cache_data_t * rhs)
{
    lv_cache_compare_res_t res = image_cache_common_compare(lhs->src, lhs->src_type, rhs->src, rhs->src_type);
    if(res != 0) return res;

    /*The same source decoded with another interface is another entry*/
    if(lhs->ifc == rhs->ifc) return 0;
    return (lv_uintptr_t)lhs->ifc > (lv_uintptr_t)rhs->ifc ? 1 : -1;
}

/**
 * Find an entry of a source, with any interface.
 * @param search_key    `src` and `src_type` to find. On success, `ifc` is set to the entry's.
 * @return              true if an entry was found
 */
static bool find_any_interface(lv_image_cache_data_t * search_key)
{
    lv_iter_t * iter = lv_image_cache_iter_create();
    if(iter == NULL) return false;

    lv_image_cache_data_t * elem = lv_malloc(lv_cache_entry_get_size(img_cache_p->node_size));
    LV_ASSERT_MALLOC(elem);
    if(elem == NULL) {
        lv_iter_destroy(iter);
        return false;
    }

    bool found = false;
    while(lv_iter_next(iter, elem) == LV_RESULT_OK) {
        if(image_cache_common_compare(elem->src, elem->src_type, search_key->src, search_key->src_type) == 0) {
            search_key->ifc = elem->ifc;
            found = true;
            break;
        }
    }

    lv_free(elem);
    lv_iter_destroy(iter);
    return found;
}

static void image_cache_free_cb(lv_image_cache_data_t * entry, void * user_data)
{
    LV_UNUSED(user_data);

    /*The decoder made `decoded` for the cache*/
    lv_draw_buf_destroy((lv_draw_buf_t *)entry->decoded);

    /*Free the duplicated file name*/
    if(entry->src_type == LV_IMAGE_SRC_FILE) lv_free((void *)entry->src);
}

static void iter_inspect_cb(void * elem)
{
    lv_image_cache_data_t * data = (lv_image_cache_data_t *)elem;
    lv_draw_buf_t * decoded = (lv_draw_buf_t *)data->decoded;
    lv_draw_buf_header_t * header = &decoded->header;
    lv_cache_entry_t * entry = lv_cache_entry_get_entry(data, img_cache_p->node_size);

    LV_UNUSED(decoded);
    LV_UNUSED(header);
    LV_UNUSED(entry);

    uint32_t size = lv_draw_buf_calculate_size(header->h, header->cf, header->stride);
    LV_UNUSED(size);
    /*  size    data_size   cf  rc  type    decoded         src*/
#define IMAGE_CACHE_DUMP_FORMAT "	%4dx%-4d	%9"LV_PRIu32"	%d	%"LV_PRId32"	"
    switch(data->src_type) {
        case LV_IMAGE_SRC_FILE:
            LV_LOG_USER(IMAGE_CACHE_DUMP_FORMAT "file\t%-12p\t%s", header->w, header->h, size, header->cf,
                        lv_cache_entry_get_ref(entry), (void *)data->decoded, (char *)data->src);
            break;
        case LV_IMAGE_SRC_VARIABLE:
            LV_LOG_USER(IMAGE_CACHE_DUMP_FORMAT "var \t%-12p\t%p", header->w, header->h, size, header->cf,
                        lv_cache_entry_get_ref(entry), (void *)data->decoded, data->src);
            break;
        case LV_IMAGE_SRC_DRAW_BUF:
            LV_LOG_USER(IMAGE_CACHE_DUMP_FORMAT "buf \t%-12p\t%p", header->w, header->h, size, header->cf,
                        lv_cache_entry_get_ref(entry), (void *)data->decoded, data->src);
            break;
        default:
            LV_LOG_USER(IMAGE_CACHE_DUMP_FORMAT "unkn\t%-12p\t%p", header->w, header->h, size, header->cf,
                        lv_cache_entry_get_ref(entry), (void *)data->decoded, data->src);
            break;
    }
}
