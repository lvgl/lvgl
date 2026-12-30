/**
 * @file lv_vg_lite_bitmap_font_cache.c
 *
 */

/*********************
 *      INCLUDES
 *********************/

#include "lv_vg_lite_bitmap_font_cache.h"

#if LV_USE_DRAW_VG_LITE

#include "lv_draw_vg_lite_type.h"
#include "lv_vg_lite_pending.h"
#include "lv_vg_lite_utils.h"
#include "../../core/lv_global.h"
#include "../../font/lv_font_private.h"

/*********************
 *      DEFINES
 *********************/


/**********************
 *      TYPEDEFS
 **********************/

typedef struct {
    /* key */
    const lv_font_t * font;
    uint32_t glyph_id;

    /* value */
    lv_font_glyph_box_t box;
    lv_draw_buf_t * draw_buf;
} cache_item_t;

/**********************
 *  STATIC PROTOTYPES
 **********************/

static void cache_release_cb(void * entry, void * user_data);
static bool cache_create_cb(cache_item_t * item, void * user_data);
static void cache_free_cb(cache_item_t * item, void * user_data);
static lv_cache_compare_res_t cache_compare_cb(const cache_item_t * lhs, const cache_item_t * rhs);

/**********************
 *  STATIC VARIABLES
 **********************/

/**********************
 *      MACROS
 **********************/

/**********************
 *   GLOBAL FUNCTIONS
 **********************/

void lv_vg_lite_bitmap_font_cache_init(struct _lv_draw_vg_lite_unit_t * unit, uint32_t cache_cnt)
{
    LV_ASSERT_NULL(unit);
    LV_ASSERT(unit->bitmap_font_cache == NULL);
    LV_ASSERT(unit->bitmap_font_pending == NULL);
    LV_ASSERT(cache_cnt > 0);

    const lv_cache_ops_t ops = {
        .compare_cb = (lv_cache_compare_cb_t)cache_compare_cb,
        .create_cb = (lv_cache_create_cb_t)cache_create_cb,
        .free_cb = (lv_cache_free_cb_t)cache_free_cb,
    };

    unit->bitmap_font_cache = lv_cache_create(&lv_cache_class_lru_rb_count, sizeof(cache_item_t), cache_cnt, ops);
    lv_cache_set_name(unit->bitmap_font_cache, "VG_BITMAP_FONT");
    unit->bitmap_font_pending = lv_vg_lite_pending_create(sizeof(lv_cache_entry_t *), 8);
    lv_vg_lite_pending_set_free_cb(unit->bitmap_font_pending, cache_release_cb, unit->bitmap_font_cache);
}

void lv_vg_lite_bitmap_font_cache_deinit(struct _lv_draw_vg_lite_unit_t * unit)
{
    LV_ASSERT_NULL(unit);
    LV_ASSERT_NULL(unit->bitmap_font_cache);
    LV_ASSERT_NULL(unit->bitmap_font_pending);

    lv_vg_lite_pending_destroy(unit->bitmap_font_pending);
    unit->bitmap_font_pending = NULL;

    lv_cache_destroy(unit->bitmap_font_cache, NULL);
    unit->bitmap_font_cache = NULL;
}

lv_draw_buf_t * lv_vg_lite_bitmap_font_cache_get(struct _lv_draw_vg_lite_unit_t * unit, const lv_font_t * font,
                                                 uint32_t glyph_id, const lv_font_glyph_box_t * box)
{
    LV_PROFILER_FONT_BEGIN;
    LV_ASSERT_NULL(unit);
    LV_ASSERT_NULL(font);
    LV_ASSERT_NULL(box);

    if(!glyph_id) {
        LV_PROFILER_FONT_END;
        return NULL;
    }

    cache_item_t search_key = { 0 };
    search_key.font = font;
    search_key.glyph_id = glyph_id;
    search_key.box = *box;

    lv_cache_entry_t * cache_node_entry = lv_cache_acquire(unit->bitmap_font_cache, &search_key, NULL);

    if(cache_node_entry == NULL) {
        /* check if the cache is full */
        size_t free_size = lv_cache_get_free_size(unit->bitmap_font_cache, NULL);
        if(free_size == 0) {
            LV_LOG_INFO("bitmap font cache is full, release all pending cache entries");
            lv_vg_lite_finish(unit);
        }

        cache_node_entry = lv_cache_acquire_or_create(unit->bitmap_font_cache, &search_key, unit);
        if(cache_node_entry == NULL) {
            LV_LOG_ERROR("bitmap cache creating failed");
            LV_PROFILER_FONT_END;
            return NULL;
        }
    }

    /* Add the new entry to the pending list */
    lv_vg_lite_pending_add(unit->bitmap_font_pending, &cache_node_entry);

    cache_item_t * cache_item = lv_cache_entry_get_data(cache_node_entry);

    LV_PROFILER_FONT_END;
    return cache_item->draw_buf;
}

/**********************
 *   STATIC FUNCTIONS
 **********************/

static void cache_release_cb(void * entry, void * user_data)
{
    lv_cache_entry_t ** entry_p = entry;
    lv_cache_t * cache = user_data;
    lv_cache_release(cache, *entry_p, NULL);
}

static bool cache_create_cb(cache_item_t * item, void * user_data)
{
    LV_PROFILER_FONT_BEGIN;
    lv_draw_vg_lite_unit_t * unit = (lv_draw_vg_lite_unit_t *)user_data;
    LV_ASSERT(unit != NULL);

    LV_LOG_TRACE("gid: %" LV_PRIu32 ", W%" LV_PRIu32 "xH%" LV_PRIu32,
                 item->glyph_id, (uint32_t)item->box.box_w, (uint32_t)item->box.box_h);

    lv_draw_buf_t * draw_buf = lv_draw_buf_create_glyph(&unit->buf_ifc,
                                                        item->box.box_w,
                                                        item->box.box_h,
                                                        LV_COLOR_FORMAT_A8);
    if(!draw_buf) {
        LV_LOG_ERROR("Failed to create draw buffer for bitmap font cache");
        LV_PROFILER_FONT_END;
        return false;
    }

    lv_font_bitmap_dsc_t bitmap_dsc = { .draw_buf = draw_buf };
    if(!lv_font_get_glyph_bitmap_internal(item->font, item->glyph_id, &bitmap_dsc, &unit->buf_ifc)) {
        LV_LOG_WARN("Failed to get glyph bitmap for bitmap font cache");
        lv_draw_buf_destroy(draw_buf);
        LV_PROFILER_FONT_END;
        return false;
    }

    item->draw_buf = draw_buf;

    LV_PROFILER_FONT_END;
    return true;
}

static void cache_free_cb(cache_item_t * item, void * user_data)
{
    LV_UNUSED(user_data);
    LV_PROFILER_FONT_BEGIN;

    LV_LOG_TRACE("gid: %" LV_PRIu32 ", W%" LV_PRIu32 "xH%" LV_PRIu32,
                 item->glyph_id, (uint32_t)item->box.box_w, (uint32_t)item->box.box_h);

    lv_draw_buf_destroy(item->draw_buf);
    item->draw_buf = NULL;

    LV_PROFILER_FONT_END;
}

static lv_cache_compare_res_t cache_compare_cb(const cache_item_t * lhs, const cache_item_t * rhs)
{
    return lv_font_glyph_compare(lhs->font, lhs->glyph_id, rhs->font, rhs->glyph_id);
}

#endif /*LV_USE_DRAW_VG_LITE*/
