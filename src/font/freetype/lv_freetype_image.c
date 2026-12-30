/**
 * @file lv_freetype_image.c
 *
 */

/*********************
 *      INCLUDES
 *********************/

#include "../../lvgl.h"
#include "lv_freetype_private.h"

#if LV_USE_FREETYPE

#include "../../core/lv_global.h"
#include "../../misc/cache/lv_cache.h"
#include "../../misc/cache/lv_cache_entry.h"


/*********************
 *      DEFINES
 *********************/

#define CACHE_NAME "FREETYPE_IMAGE"

/**********************
 *      TYPEDEFS
 **********************/

typedef struct _lv_freetype_image_cache_data_t {
    FT_UInt glyph_index;
    uint32_t size;
    const lv_draw_buf_interface_t * ifc;

    lv_draw_buf_t * draw_buf;
} lv_freetype_image_cache_data_t;

/**********************
 *  STATIC PROTOTYPES
 **********************/
static const void * freetype_get_glyph_bitmap_cb(const lv_font_t * font, uint32_t glyph_id,
                                                 lv_font_bitmap_dsc_t * bitmap_dsc,
                                                 const lv_draw_buf_interface_t * ifc);

static bool freetype_image_create_cb(lv_freetype_image_cache_data_t * data, void * user_data);
static void freetype_image_free_cb(lv_freetype_image_cache_data_t * node, void * user_data);
static lv_cache_compare_res_t freetype_image_compare_cb(const lv_freetype_image_cache_data_t * lhs,
                                                        const lv_freetype_image_cache_data_t * rhs);

static void freetype_image_release_cb(const lv_font_t * font, lv_font_bitmap_dsc_t * bitmap_dsc);
/**********************
 *  STATIC VARIABLES
 **********************/

/**********************
 *      MACROS
 **********************/

/**********************
 *   GLOBAL FUNCTIONS
 **********************/

lv_cache_t * lv_freetype_create_draw_data_image(uint32_t cache_size)
{
    lv_cache_ops_t ops = {
        .compare_cb = (lv_cache_compare_cb_t)freetype_image_compare_cb,
        .create_cb = (lv_cache_create_cb_t)freetype_image_create_cb,
        .free_cb = (lv_cache_free_cb_t)freetype_image_free_cb,
    };

    lv_cache_t * draw_data_cache = lv_cache_create(&lv_cache_class_lru_rb_count, sizeof(lv_freetype_image_cache_data_t),
                                                   cache_size, ops);
    lv_cache_set_name(draw_data_cache, CACHE_NAME);

    return draw_data_cache;
}

void lv_freetype_set_cbs_image_font(lv_freetype_font_dsc_t * dsc)
{
    LV_ASSERT_FREETYPE_FONT_DSC(dsc);
    dsc->font.get_glyph_bitmap = freetype_get_glyph_bitmap_cb;
    dsc->font.release_glyph = freetype_image_release_cb;
}

/**********************
 *   STATIC FUNCTIONS
 **********************/

static const void * freetype_get_glyph_bitmap_cb(const lv_font_t * font, uint32_t glyph_id,
                                                 lv_font_bitmap_dsc_t * bitmap_dsc,
                                                 const lv_draw_buf_interface_t * ifc)
{
    LV_ASSERT(font != NULL);
    LV_ASSERT(bitmap_dsc != NULL);
    LV_PROFILER_FONT_BEGIN;
    lv_freetype_font_dsc_t * dsc = (lv_freetype_font_dsc_t *)font->dsc;
    LV_ASSERT_FREETYPE_FONT_DSC(dsc);

    FT_UInt glyph_index = (FT_UInt)glyph_id;

    lv_cache_t * cache = dsc->cache_node->draw_data_cache;

    lv_freetype_image_cache_data_t search_key = {
        .glyph_index = glyph_index,
        .size = dsc->size,
        .ifc = ifc,
    };

    lv_cache_entry_t * entry = lv_cache_acquire_or_create(cache, &search_key, dsc);
    if(entry == NULL) {
        LV_LOG_ERROR("glyph bitmap lookup failed for glyph_index = 0x%" LV_PRIx32, (uint32_t)glyph_index);
        LV_PROFILER_FONT_END;
        return NULL;
    }

    bitmap_dsc->cache_entry = entry;
    lv_freetype_image_cache_data_t * cache_node = lv_cache_entry_get_data(entry);

    LV_PROFILER_FONT_END;
    return cache_node->draw_buf;
}

static void freetype_image_release_cb(const lv_font_t * font, lv_font_bitmap_dsc_t * bitmap_dsc)
{
    LV_ASSERT(font != NULL);
    LV_ASSERT(bitmap_dsc != NULL);
    if(bitmap_dsc->cache_entry == NULL) return;

    lv_freetype_font_dsc_t * dsc = (lv_freetype_font_dsc_t *)font->dsc;
    lv_cache_release(dsc->cache_node->draw_data_cache, bitmap_dsc->cache_entry, NULL);
    bitmap_dsc->cache_entry = NULL;
}

/*-----------------
 * Cache Callbacks
 *----------------*/

static bool freetype_image_create_cb(lv_freetype_image_cache_data_t * data, void * user_data)
{
    LV_ASSERT(data != NULL);
    LV_ASSERT(user_data != NULL);
    LV_PROFILER_FONT_BEGIN;

    lv_freetype_font_dsc_t * dsc = (lv_freetype_font_dsc_t *)user_data;

    FT_Error error;

    lv_mutex_lock(&dsc->cache_node->face_lock);

    FT_Face face = dsc->cache_node->face;
    if(FT_IS_SCALABLE(face)) {
        error = FT_Set_Pixel_Sizes(face, 0, dsc->size);
    }
    else {
        error = FT_Select_Size(face, 0);
    }
    if(error) {
        FT_ERROR_MSG("FT_Set_Pixel_Sizes", error);
        lv_mutex_unlock(&dsc->cache_node->face_lock);
        return false;
    }
    error = FT_Load_Glyph(face, data->glyph_index,
                          FT_LOAD_COLOR | FT_LOAD_TARGET_NORMAL | FT_LOAD_NO_AUTOHINT);
    if(error) {
        FT_ERROR_MSG("FT_Load_Glyph", error);
        lv_mutex_unlock(&dsc->cache_node->face_lock);
        LV_PROFILER_FONT_END;
        return false;
    }
    if(face->glyph->format != FT_GLYPH_FORMAT_BITMAP) {
        error = FT_Render_Glyph(face->glyph, FT_RENDER_MODE_NORMAL);
        if(error) {
            FT_ERROR_MSG("FT_Render_Glyph", error);
            lv_mutex_unlock(&dsc->cache_node->face_lock);
            LV_PROFILER_FONT_END;
            return false;
        }
    }

    FT_Glyph glyph;
    error = FT_Get_Glyph(face->glyph, &glyph);
    if(error) {
        FT_ERROR_MSG("FT_Get_Glyph", error);
        lv_mutex_unlock(&dsc->cache_node->face_lock);
        LV_PROFILER_FONT_END;
        return false;
    }

    FT_BitmapGlyph glyph_bitmap = (FT_BitmapGlyph)glyph;

    uint16_t box_h = glyph_bitmap->bitmap.rows;         /*Height of the bitmap in [px]*/
    uint16_t box_w = glyph_bitmap->bitmap.width;        /*Width of the bitmap in [px]*/

    lv_color_format_t col_format;
    if(glyph_bitmap->bitmap.pixel_mode == FT_PIXEL_MODE_BGRA) {
        col_format = LV_COLOR_FORMAT_ARGB8888;
    }
    else {
        col_format = LV_COLOR_FORMAT_A8;
    }
    uint32_t pitch = glyph_bitmap->bitmap.pitch;
    data->draw_buf = lv_draw_buf_create_glyph(data->ifc, box_w, box_h, col_format);
    if(!data->draw_buf) {
        LV_LOG_WARN("Could not create draw buffer");
        FT_Done_Glyph(glyph);
        lv_mutex_unlock(&dsc->cache_node->face_lock);
        LV_PROFILER_FONT_END;
        return false;
    }
    lv_draw_buf_clear(data->draw_buf, NULL);

    lv_draw_buf_mapping_t mapping;
    if(lv_draw_buf_map(data->draw_buf, NULL, LV_DRAW_BUF_ACCESS_WRITE, &mapping) != LV_RESULT_OK) {
        LV_LOG_WARN("Could not map the draw buffer");
        lv_draw_buf_destroy(data->draw_buf);
        data->draw_buf = NULL;
        FT_Done_Glyph(glyph);
        lv_mutex_unlock(&dsc->cache_node->face_lock);
        LV_PROFILER_FONT_END;
        return false;
    }

    /*FreeType can pad its rows: copy only the pixels, so a stride smaller than the pitch is not overrun*/
    const uint32_t row_size = LV_MIN(pitch, (uint32_t)box_w * lv_color_format_get_size(col_format));
    for(int y = 0; y < box_h; ++y) {
        lv_memcpy(mapping.data + y * mapping.stride, glyph_bitmap->bitmap.buffer + y * pitch, row_size);
    }

    lv_draw_buf_unmap(&mapping);
    FT_Done_Glyph(glyph);
    lv_mutex_unlock(&dsc->cache_node->face_lock);
    LV_PROFILER_FONT_END;
    return true;
}
static void freetype_image_free_cb(lv_freetype_image_cache_data_t * data, void * user_data)
{
    LV_ASSERT(data != NULL);
    LV_UNUSED(user_data);
    lv_draw_buf_destroy(data->draw_buf);
}
static lv_cache_compare_res_t freetype_image_compare_cb(const lv_freetype_image_cache_data_t * lhs,
                                                        const lv_freetype_image_cache_data_t * rhs)
{
    LV_ASSERT(lhs != NULL);
    LV_ASSERT(rhs != NULL);
    if(lhs->glyph_index != rhs->glyph_index) {
        return lhs->glyph_index > rhs->glyph_index ? 1 : -1;
    }
    if(lhs->size != rhs->size) {
        return lhs->size > rhs->size ? 1 : -1;
    }
    if(lhs->ifc != rhs->ifc) {
        return (lv_uintptr_t)lhs->ifc > (lv_uintptr_t)rhs->ifc ? 1 : -1;
    }
    return 0;
}

#endif /*LV_USE_FREETYPE*/
