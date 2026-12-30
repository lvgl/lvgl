/**
 * @file lv_draw_nanovg_label.c
 *
 */

/*********************
 *      INCLUDES
 *********************/

#include "lv_draw_nanovg_private.h"

#if LV_USE_DRAW_NANOVG

#include "lv_nanovg_utils.h"
#include "lv_nanovg_image_cache.h"
#include "../lv_draw_label_private.h"
#include "../lv_draw_image_private.h"
#include "../../misc/cache/lv_cache_entry_private.h"
#include "../../misc/lv_pending.h"
#include "../../font/lv_font_private.h"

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
    const lv_font_t * font;
    uint32_t glyph_id;

    /* value */
    lv_font_glyph_box_t box;
    int image_handle;
} letter_item_t;

/**********************
*  STATIC PROTOTYPES
**********************/

static void draw_letter_cb(lv_layer_t * layer, const lv_area_t * clip_area, lv_draw_glyph_dsc_t * glyph_draw_dsc,
                           lv_draw_fill_dsc_t * fill_draw_dsc, const lv_area_t * fill_area, void * user_data);

static void letter_cache_release_cb(void * entry, void * user_data);
static bool letter_create_cb(letter_item_t * item, void * user_data);
static void letter_free_cb(letter_item_t * item, void * user_data);
static lv_cache_compare_res_t letter_compare_cb(const letter_item_t * lhs, const letter_item_t * rhs);

/**********************
*  STATIC VARIABLES
**********************/

/**********************
*      MACROS
**********************/

/**********************
*   GLOBAL FUNCTIONS
**********************/

void lv_draw_nanovg_label_init(lv_draw_nanovg_unit_t * u)
{
    LV_ASSERT_NULL(u);
    LV_ASSERT(u->letter_cache == NULL);
    LV_ASSERT(u->letter_pending == NULL);

    const lv_cache_ops_t ops = {
        .compare_cb = (lv_cache_compare_cb_t)letter_compare_cb,
        .create_cb = (lv_cache_create_cb_t)letter_create_cb,
        .free_cb = (lv_cache_free_cb_t)letter_free_cb,
    };

    u->letter_cache = lv_cache_create(&lv_cache_class_lru_rb_count, sizeof(letter_item_t), LV_NANOVG_LETTER_CACHE_CNT, ops);
    lv_cache_set_name(u->letter_cache, "NVG_LETTER");
    u->letter_pending = lv_pending_create(sizeof(lv_cache_entry_t *), 4);
    lv_pending_set_free_cb(u->letter_pending, letter_cache_release_cb, u->letter_cache);
}

void lv_draw_nanovg_label_deinit(lv_draw_nanovg_unit_t * u)
{
    LV_ASSERT_NULL(u);
    LV_ASSERT(u->letter_cache);
    LV_ASSERT(u->letter_pending);

    lv_pending_destroy(u->letter_pending);
    u->letter_pending = NULL;

    lv_cache_destroy(u->letter_cache, NULL);
    u->letter_cache = NULL;
}

void lv_draw_nanovg_letter(lv_draw_unit_t * draw_unit, lv_layer_t * layer, const lv_area_t * clip_area,
                           const lv_draw_letter_dsc_t * dsc, const lv_area_t * coords)
{
    LV_ASSERT_NULL(draw_unit);
    LV_ASSERT_NULL(dsc);
    LV_ASSERT_NULL(coords);

    if(dsc->opa <= LV_OPA_MIN)
        return;

    LV_PROFILER_DRAW_BEGIN;

    lv_draw_glyph_dsc_t glyph_dsc;
    lv_draw_glyph_dsc_init(&glyph_dsc);
    glyph_dsc.opa = dsc->opa;
    glyph_dsc.bg_coords = NULL;
    glyph_dsc.color = dsc->color;
    glyph_dsc.rotation = dsc->rotation;
    glyph_dsc.pivot = dsc->pivot;

    lv_draw_unit_draw_letter_internal(layer, clip_area, &glyph_dsc, &(lv_point_t) {
        .x = coords->x1, .y = coords->y1
    },
    dsc->font, dsc->unicode, draw_letter_cb, draw_unit);

    if(glyph_dsc.shared_draw_buf) {
        lv_draw_buf_destroy(glyph_dsc.shared_draw_buf);
        glyph_dsc.shared_draw_buf = NULL;
    }

    LV_PROFILER_DRAW_END;
}

void lv_draw_nanovg_label(lv_draw_unit_t * draw_unit, lv_layer_t * layer, const lv_area_t * clip_area,
                          const lv_draw_label_dsc_t * dsc, const lv_area_t * coords)
{
    LV_PROFILER_DRAW_BEGIN;
    lv_draw_label_iterate_characters(layer, clip_area, dsc, coords, draw_letter_cb, draw_unit);
    LV_PROFILER_DRAW_END;
}

/**********************
*   STATIC FUNCTIONS
**********************/

static bool draw_letter_clip_areas(const lv_area_t * clip_area, const lv_draw_glyph_dsc_t * dsc,
                                   lv_area_t * letter_area, lv_area_t * clipped_area)
{
    *letter_area = *dsc->glyph_coords;

    if(dsc->rotation) {
        const lv_point_t pivot = {
            .x = dsc->pivot.x,
            .y = dsc->glyph_box->box_h + dsc->glyph_box->ofs_y
        };

        lv_image_buf_get_transformed_area(
            letter_area,
            lv_area_get_width(dsc->glyph_coords),
            lv_area_get_height(dsc->glyph_coords),
            dsc->rotation,
            LV_SCALE_NONE,
            LV_SCALE_NONE,
            &pivot);
        lv_area_move(letter_area, dsc->glyph_coords->x1, dsc->glyph_coords->y1);
    }

    if(!lv_area_intersect(clipped_area, clip_area, letter_area)) {
        return false;
    }

    return true;
}

static void draw_letter_bitmap(lv_draw_unit_t * draw_unit, const lv_area_t * clip_area, const lv_draw_glyph_dsc_t * dsc,
                               int image_handle)
{
    LV_PROFILER_DRAW_BEGIN;

    lv_area_t image_area;
    lv_area_t clipped_area;
    if(!draw_letter_clip_areas(clip_area, dsc, &image_area, &clipped_area)) {
        LV_PROFILER_DRAW_END;
        return;
    }

    lv_draw_nanovg_unit_t * u = (lv_draw_nanovg_unit_t *)draw_unit;

    if(!dsc->rotation) {
        float x = dsc->glyph_coords->x1;
        float y = dsc->glyph_coords->y1;
        float w = lv_area_get_width(dsc->glyph_coords);
        float h = lv_area_get_height(dsc->glyph_coords);

        NVGpaint paint = nvgImagePattern(u->vg, x, y, w, h, 0, image_handle, 1.0f);
        paint.innerColor = paint.outerColor = nvgRGBA(dsc->color.red, dsc->color.green, dsc->color.blue, dsc->opa);

        nvgBeginPath(u->vg);
        nvgRect(u->vg, x, y, w, h);
        nvgFillPaint(u->vg, paint);
        nvgFill(u->vg);
    }
    else {
        /* TODO: draw rotated bitmap */
    }

    LV_PROFILER_DRAW_END;
}

static inline int letter_get_image_handle(lv_draw_nanovg_unit_t * u, const lv_draw_glyph_dsc_t * dsc)
{
    LV_PROFILER_DRAW_BEGIN;

    letter_item_t search_key = { 0 };
    search_key.u = u;
    search_key.font = dsc->font;
    search_key.glyph_id = dsc->glyph_id;
    search_key.box = *dsc->glyph_box;

    lv_cache_entry_t * cache_node_entry = lv_cache_acquire_or_create(u->letter_cache, &search_key, NULL);
    if(cache_node_entry == NULL && lv_cache_get_free_size(u->letter_cache, NULL) == 0) {
        LV_LOG_INFO("letter cache is full, release all pending cache entries");
        lv_nanovg_end_frame(u);
        cache_node_entry = lv_cache_acquire_or_create(u->letter_cache, &search_key, NULL);
    }

    if(cache_node_entry == NULL) {
        LV_LOG_ERROR("letter cache creating failed");
        LV_PROFILER_DRAW_END;
        return -1;
    }

    /* Add the new entry to the pending list */
    lv_pending_add(u->letter_pending, &cache_node_entry);

    letter_item_t * letter_item = lv_cache_entry_get_data(cache_node_entry);

    LV_PROFILER_DRAW_END;
    return letter_item->image_handle;
}

static void letter_cache_release_cb(void * entry, void * user_data)
{
    lv_cache_entry_t ** entry_p = entry;
    lv_cache_t * cache = user_data;
    lv_cache_release(cache, * entry_p, NULL);
}

static bool letter_create_cb(letter_item_t * item, void * user_data)
{
    LV_PROFILER_DRAW_BEGIN;
    LV_UNUSED(user_data);

    const uint32_t w = item->box.box_w;
    const uint32_t h = item->box.box_h;

    lv_draw_buf_t * image_buf = lv_nanovg_reshape_global_image(item->u, LV_COLOR_FORMAT_A8, w, h);
    if(!image_buf) {
        LV_PROFILER_DRAW_END;
        return false;
    }

    lv_font_bitmap_dsc_t bitmap_dsc = { .draw_buf = image_buf };
    const lv_draw_buf_t * bitmap_draw_buf = (const lv_draw_buf_t *)lv_font_get_glyph_bitmap_internal(item->font,
                                                                                                     item->glyph_id,
                                                                                                     &bitmap_dsc,
                                                                                                     &item->u->buf_ifc);
    if(!bitmap_draw_buf) {
        LV_PROFILER_DRAW_END;
        return false;
    }

    lv_draw_buf_mapping_t mapping;
    if(lv_draw_buf_map((lv_draw_buf_t *)bitmap_draw_buf, NULL, LV_DRAW_BUF_ACCESS_READ, &mapping) != LV_RESULT_OK) {
        lv_font_glyph_release_draw_data_internal(item->font, &bitmap_dsc);
        LV_PROFILER_DRAW_END;
        return false;
    }

    LV_PROFILER_DRAW_BEGIN_TAG("nvgCreateImage");
    item->image_handle = nvgCreateImage(item->u->vg, w, h, 0, NVG_TEXTURE_ALPHA, mapping.data);
    LV_PROFILER_DRAW_END_TAG("nvgCreateImage");
    lv_draw_buf_unmap(&mapping);

    lv_font_glyph_release_draw_data_internal(item->font, &bitmap_dsc);

    /* nvgCreateImage() returns 0 on failure, so a created image always has handle > 0 */
    if(item->image_handle <= 0) {
        LV_LOG_WARN("Failed to create the glyph image");
        LV_PROFILER_DRAW_END;
        return false;
    }

    LV_LOG_TRACE("image_handle: %d", item->image_handle);
    LV_PROFILER_DRAW_END;
    return true;
}

static void letter_free_cb(letter_item_t * item, void * user_data)
{
    LV_UNUSED(user_data);
    LV_PROFILER_DRAW_BEGIN;
    LV_LOG_TRACE("image_handle: %d", item->image_handle);
    nvgDeleteImage(item->u->vg, item->image_handle);
    item->image_handle = -1;
    LV_PROFILER_DRAW_END;
}

static lv_cache_compare_res_t letter_compare_cb(const letter_item_t * lhs, const letter_item_t * rhs)
{
    return lv_font_glyph_compare(lhs->font, lhs->glyph_id, rhs->font, rhs->glyph_id);
}


static void draw_letter_cb(lv_layer_t * layer, const lv_area_t * clip_area, lv_draw_glyph_dsc_t * glyph_draw_dsc,
                           lv_draw_fill_dsc_t * fill_draw_dsc, const lv_area_t * fill_area, void * user_data)
{
    lv_draw_unit_t * draw_unit = user_data;
    lv_draw_nanovg_unit_t * u = (lv_draw_nanovg_unit_t *)draw_unit;

    if(glyph_draw_dsc) {
        switch(glyph_draw_dsc->format) {
            case LV_FONT_GLYPH_FORMAT_A1:
            case LV_FONT_GLYPH_FORMAT_A2:
            case LV_FONT_GLYPH_FORMAT_A3:
            case LV_FONT_GLYPH_FORMAT_A4:
            case LV_FONT_GLYPH_FORMAT_A8: {
                    int image_handle = letter_get_image_handle(u, glyph_draw_dsc);
                    if(image_handle < 0) {
                        return;
                    }

                    draw_letter_bitmap(draw_unit, clip_area, glyph_draw_dsc, image_handle);
                }
                break;

#if LV_USE_FREETYPE
            case LV_FONT_GLYPH_FORMAT_VECTOR: {
                    if(lv_freetype_is_outline_font(glyph_draw_dsc->font)) {
                        if(!glyph_draw_dsc->glyph_data) {
                            return;
                        }

                        /* TODO: draw_letter_outline(draw_unit, clip_area, glyph_draw_dsc); */
                    }
                }
                break;
#endif /* LV_USE_FREETYPE */

            case LV_FONT_GLYPH_FORMAT_IMAGE: {
                    glyph_draw_dsc->glyph_data = lv_font_get_glyph_bitmap_internal(glyph_draw_dsc->font,
                                                                                   glyph_draw_dsc->glyph_id,
                                                                                   glyph_draw_dsc->bitmap_dsc, &u->buf_ifc);
                    if(!glyph_draw_dsc->glyph_data) {
                        return;
                    }

                    lv_draw_image_dsc_t image_dsc;
                    lv_draw_image_dsc_init(&image_dsc);
                    image_dsc.opa = glyph_draw_dsc->opa;
                    image_dsc.src = glyph_draw_dsc->glyph_data;
                    image_dsc.rotation = glyph_draw_dsc->rotation;
                    lv_draw_nanovg_image(draw_unit, layer, clip_area,
                                         &image_dsc, glyph_draw_dsc->glyph_coords, -1);
                }
                break;

#if LV_USE_FONT_PLACEHOLDER
            case LV_FONT_GLYPH_FORMAT_NONE: {
                    if(glyph_draw_dsc->bg_coords == NULL) break;
                    /* Draw a placeholder rectangle*/
                    lv_draw_border_dsc_t border_draw_dsc;
                    lv_draw_border_dsc_init(&border_draw_dsc);
                    border_draw_dsc.opa = glyph_draw_dsc->opa;
                    border_draw_dsc.color = glyph_draw_dsc->color;
                    border_draw_dsc.width = 1;
                    lv_draw_nanovg_border(draw_unit, layer, clip_area,
                                          &border_draw_dsc, glyph_draw_dsc->bg_coords);
                }
                break;
#endif /* LV_USE_FONT_PLACEHOLDER */

            default:
                break;
        }
    }

    if(fill_draw_dsc && fill_area) {
        lv_draw_nanovg_fill(draw_unit, layer, clip_area, fill_draw_dsc, fill_area);
    }
}

#endif /* LV_USE_DRAW_NANOVG */
