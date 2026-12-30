/**
* @file lv_tiny_ttf.c
*
*/

/*********************
 *      INCLUDES
 *********************/
#include "../../lvgl.h"

#if LV_USE_TINY_TTF != 0
#include "../../core/lv_global.h"

#include "../../misc/cache/lv_cache_entry.h"


/*********************
 *      DEFINES
 *********************/

#define STB_RECT_PACK_IMPLEMENTATION
#define STBRP_STATIC
#define STBTT_STATIC
#define STB_TRUETYPE_IMPLEMENTATION
#define STBTT_HEAP_FACTOR_SIZE_32 50
#define STBTT_HEAP_FACTOR_SIZE_128 20
#define STBTT_HEAP_FACTOR_SIZE_DEFAULT 10
#define STBTT_malloc(x, u) ((void)(u), lv_malloc(x))
#define STBTT_free(x, u) ((void)(u), lv_free(x))

#if LV_TINY_TTF_FILE_SUPPORT != 0
/* for stream support */
#define STBTT_STREAM_TYPE ttf_cb_stream_t *
#define STBTT_STREAM_SEEK(s, x) ttf_cb_stream_seek(s, x);
#define STBTT_STREAM_READ(s, x, y) ttf_cb_stream_read(s, x, y);
#define STBTT_STREAM_SEEK_AND_READ(s, o, x, y) ttf_cb_stream_seek_and_read(s,o, x, y);

/* a hydra stream that can be in memory or from a file*/
typedef struct ttf_cb_stream {
    lv_fs_file_t * file;
    const void * data;
    lv_mutex_t mutex;
    size_t size;
    size_t position;
} ttf_cb_stream_t;

static void ttf_cb_stream_read(ttf_cb_stream_t * stream, void * data, size_t to_read);
static void ttf_cb_stream_seek(ttf_cb_stream_t * stream, size_t position);
static void ttf_cb_stream_seek_and_read(ttf_cb_stream_t * stream, size_t position, void * data, size_t to_read);
#endif

#include "../../libs/tiny_ttf/stb_rect_pack.h"
#include "../../libs/tiny_ttf/stb_truetype_htcw.h"

/**********************
 *      TYPEDEFS
 **********************/

typedef struct ttf_font_desc {
    lv_cache_t * glyph_cache;
    lv_cache_t * box_cache;
    lv_cache_t * draw_data_cache;
    lv_cache_t * kerning_cache;
    stbtt_fontinfo info;
    lv_fs_file_t file;
    char * path;    /*Set only if the font is loaded from a file*/
#if LV_TINY_TTF_FILE_SUPPORT != 0
    ttf_cb_stream_t stream;
#else
    const uint8_t * stream;
    size_t data_size;
#endif
    float scale;
    int ascent;
    int descent;
    int cache_size;
    lv_font_kerning_t kerning;
} ttf_font_desc_t;

typedef struct _tiny_ttf_glyph_cache_data_t {
    lv_font_character_glyph_t glyph;    /**< The glyph of the character with its width without kerning*/
    uint32_t unicode;                   /**< The key: Unicode code point of the character*/
    int adv_w;                          /**< The width in the units of the TTF file, to calculate it with kerning*/
} tiny_ttf_glyph_cache_data_t;

typedef struct {
    uint32_t glyph_index;       /**< The key: index of the glyph in the TTF file*/
    lv_font_glyph_box_t box;    /**< Size, position and format of the glyph*/
} tiny_ttf_box_cache_data_t;

typedef struct  {
    int glyph1_idx;
    int glyph2_idx;
    uint16_t adv_w16;
} tiny_ttf_kerning_cache_data_t;

typedef struct {
    const ttf_font_desc_t * dsc;
    int adv_w;
} tiny_ttf_kerning_cache_create_data_t;

typedef struct _lv_tiny_ttf_cache_data_t {
    lv_draw_buf_t * draw_buf;
    uint32_t glyph_index;
    uint32_t size;
    const lv_draw_buf_interface_t * ifc;
} tiny_ttf_cache_data_t;

/**********************
 *  STATIC PROTOTYPES
 **********************/
static bool ttf_get_character_glyph_cb(const lv_font_t * font, lv_font_character_glyph_t * out, uint32_t character,
                                       uint32_t character_next);
static void ttf_get_glyph_box_cb(const lv_font_t * font, uint32_t glyph_id, lv_font_glyph_box_t * box);
static const void * ttf_get_glyph_bitmap_cb(const lv_font_t * font, uint32_t glyph_id, lv_font_bitmap_dsc_t * dsc_out,
                                            const lv_draw_buf_interface_t * ifc);
static void ttf_release_glyph_cb(const lv_font_t * font, lv_font_bitmap_dsc_t * bitmap_dsc);
static lv_font_t * lv_tiny_ttf_create(const char * path, const void * data, size_t data_size,
                                      int32_t font_size, lv_font_kerning_t kerning,
                                      size_t cache_size);

static bool tiny_ttf_glyph_cache_create_cb(tiny_ttf_glyph_cache_data_t * node, void * user_data);
static void tiny_ttf_glyph_cache_free_cb(tiny_ttf_glyph_cache_data_t * node, void * user_data);
static lv_cache_compare_res_t tiny_ttf_glyph_cache_compare_cb(const tiny_ttf_glyph_cache_data_t * lhs,
                                                              const tiny_ttf_glyph_cache_data_t * rhs);

static bool tiny_ttf_box_cache_create_cb(tiny_ttf_box_cache_data_t * node, void * user_data);
static void tiny_ttf_box_cache_free_cb(tiny_ttf_box_cache_data_t * node, void * user_data);
static lv_cache_compare_res_t tiny_ttf_box_cache_compare_cb(const tiny_ttf_box_cache_data_t * lhs,
                                                            const tiny_ttf_box_cache_data_t * rhs);

static bool tiny_ttf_draw_data_cache_create_cb(tiny_ttf_cache_data_t * node, void * user_data);
static void tiny_ttf_draw_data_cache_free_cb(tiny_ttf_cache_data_t * node, void * user_data);
static lv_cache_compare_res_t tiny_ttf_draw_data_cache_compare_cb(const tiny_ttf_cache_data_t * lhs,
                                                                  const tiny_ttf_cache_data_t * rhs);

static bool tiny_ttf_kerning_cache_create_cb(tiny_ttf_kerning_cache_data_t * node, void * user_data);
static void tiny_ttf_kerning_cache_free_cb(tiny_ttf_kerning_cache_data_t * node, void * user_data);
static lv_cache_compare_res_t tiny_ttf_kerning_cache_compare_cb(const tiny_ttf_kerning_cache_data_t * lhs,
                                                                const tiny_ttf_kerning_cache_data_t * rhs);

static void lv_tiny_ttf_cache_create(ttf_font_desc_t * dsc);

static lv_font_t * tiny_ttf_font_create_cb(const lv_font_info_t * info, const void * src);
static void tiny_ttf_font_delete_cb(lv_font_t * font);
static void * tiny_ttf_font_dup_src_cb(const void * src);
static void tiny_ttf_font_free_src_cb(void * src);

/**********************
 *  GLOBAL VARIABLES
 **********************/

const lv_font_class_t lv_tiny_ttf_font_class = {
    .create_cb = tiny_ttf_font_create_cb,
    .delete_cb = tiny_ttf_font_delete_cb,
    .dup_src_cb = tiny_ttf_font_dup_src_cb,
    .free_src_cb = tiny_ttf_font_free_src_cb,
};

/**********************
 *  STATIC VARIABLES
 **********************/

/**********************
 *      MACROS
 **********************/

/**********************
 *   GLOBAL FUNCTIONS
 **********************/

void lv_tiny_ttf_set_size(lv_font_t * font, int32_t font_size)
{
    LV_CHECK_ARG(font != NULL, return);

    if(font_size <= 0) {
        LV_LOG_ERROR("invalid font size: %"LV_PRIx32, font_size);
        return;
    }
    ttf_font_desc_t * dsc = (ttf_font_desc_t *)font->dsc;
    dsc->scale = stbtt_ScaleForMappingEmToPixels(&dsc->info, font_size);
    int line_gap = 0;
    stbtt_GetFontVMetrics(&dsc->info, &dsc->ascent, &dsc->descent, &line_gap);
    font->line_height = (int32_t)(dsc->scale * (dsc->ascent - dsc->descent + line_gap));
    font->base_line = (int32_t)(dsc->scale * (line_gap - dsc->descent));

    /* size change means cache needs to be invalidated. */

    if(dsc->glyph_cache) {
        lv_cache_destroy(dsc->glyph_cache, NULL);
        dsc->glyph_cache = NULL;
    }

    if(dsc->box_cache) {
        lv_cache_destroy(dsc->box_cache, NULL);
        dsc->box_cache = NULL;
    }

    if(dsc->draw_data_cache) {
        lv_cache_destroy(dsc->draw_data_cache, NULL);
        dsc->draw_data_cache = NULL;
    }
    if(dsc->kerning_cache) {
        lv_cache_destroy(dsc->kerning_cache, NULL);
        dsc->kerning_cache = NULL;
    }

    lv_tiny_ttf_cache_create(dsc);

    lv_font_ttf_src_t ttf_src;
    lv_font_ttf_src_init(&ttf_src);
    ttf_src.path = dsc->path;
    ttf_src.size = font_size;
#if LV_TINY_TTF_FILE_SUPPORT != 0
    ttf_src.data = dsc->stream.data;
    ttf_src.data_size = dsc->stream.size;
#else
    ttf_src.data = dsc->stream;
    ttf_src.data_size = dsc->data_size;
#endif
    lv_typesetting_engine_deinit_font(font);
    if(lv_typesetting_engine_init_font(font, &ttf_src) != LV_RESULT_OK) {
        /*It still works with `get_character_glyph`, like the bitmap fonts*/
        LV_LOG_WARN("The typesetting engine can't process the font");
    }
}

void lv_tiny_ttf_destroy(lv_font_t * font)
{
    if(font == NULL) return;

    lv_typesetting_engine_deinit_font(font);

    if(font->dsc != NULL) {
        ttf_font_desc_t * ttf = (ttf_font_desc_t *)font->dsc;
#if LV_TINY_TTF_FILE_SUPPORT != 0
        lv_mutex_lock(&ttf->stream.mutex);
        if(ttf->stream.file != NULL) {
            lv_fs_close(&ttf->file);
        }
        lv_mutex_unlock(&ttf->stream.mutex);
        lv_mutex_delete(&ttf->stream.mutex);
#endif
        lv_cache_destroy(ttf->glyph_cache, NULL);
        lv_cache_destroy(ttf->box_cache, NULL);
        lv_cache_destroy(ttf->draw_data_cache, NULL);
        lv_cache_destroy(ttf->kerning_cache, NULL);
        lv_free(ttf->path);
        lv_free(ttf);
        font->dsc = NULL;
    }

    lv_free(font);
}

/**********************
 *   STATIC FUNCTIONS
 **********************/

#if LV_TINY_TTF_FILE_SUPPORT != 0
static void ttf_cb_stream_read(ttf_cb_stream_t * stream, void * data, size_t to_read)
{
    if(stream->file != NULL) {
        uint32_t br;
        lv_fs_read(stream->file, data, to_read, &br);
    }
    else {
        if(to_read + stream->position >= stream->size) {
            to_read = stream->size - stream->position;
        }
        memcpy(data, ((const unsigned char *)stream->data + stream->position), to_read);
        stream->position += to_read;
    }
}
static void ttf_cb_stream_seek(ttf_cb_stream_t * stream, size_t position)
{
    if(stream->file != NULL) {
        lv_fs_seek(stream->file, position, LV_FS_SEEK_SET);
    }
    else {
        if(position > stream->size) {
            stream->position = stream->size;
        }
        else {
            stream->position = position;
        }
    }
}

static void ttf_cb_stream_seek_and_read(ttf_cb_stream_t * stream, size_t position, void * data, size_t to_read)
{
    lv_mutex_lock(&stream->mutex);

    ttf_cb_stream_seek(stream, position);
    ttf_cb_stream_read(stream, data, to_read);

    lv_mutex_unlock(&stream->mutex);
}
#endif

static inline uint16_t ttf_calculate_kerning_width(float scale, uint16_t adv_w, int k)
{

    /*Horizontal space required by the glyph in [px]*/;
    return (uint16_t)(scale * (adv_w + k) + 0.5f);
}

static uint16_t ttf_get_glyph_pair_kerning_width(const ttf_font_desc_t * dsc, uint32_t g1, uint32_t g2, int adv_w)
{
    tiny_ttf_kerning_cache_data_t kerning_cache_search_key = {
        .glyph1_idx = g1,
        .glyph2_idx = g2,
    };

    tiny_ttf_kerning_cache_create_data_t kerning_cache_create_data = {
        .adv_w = adv_w,
        .dsc = dsc,
    };

    if(dsc->kerning_cache->max_size == 0) {
        /* No cache, call the create function directly */
        bool ret = tiny_ttf_kerning_cache_create_cb(&kerning_cache_search_key, (void *)&kerning_cache_create_data);
        LV_ASSERT(ret);
        LV_UNUSED(ret);
        return kerning_cache_search_key.adv_w16;
    }

    LV_ASSERT_NULL(dsc->kerning_cache);
    lv_cache_entry_t * kerning_entry = lv_cache_acquire_or_create(dsc->kerning_cache, &kerning_cache_search_key,
                                                                  (void *)&kerning_cache_create_data);
    LV_ASSERT_NULL(kerning_entry);
    tiny_ttf_kerning_cache_data_t * data = lv_cache_entry_get_data(kerning_entry);
    LV_ASSERT_NULL(data);

    uint16_t adv_w16 = data->adv_w16;
    lv_cache_release(dsc->kerning_cache, kerning_entry, NULL);
    return adv_w16;
}

static bool ttf_get_character_glyph_cb(const lv_font_t * font, lv_font_character_glyph_t * out, uint32_t character,
                                       uint32_t character_next)
{
    if(character < 0x20 ||
       character == 0xf8ff || /*LV_SYMBOL_DUMMY*/
       character == 0x200c) { /*ZERO WIDTH NON-JOINER*/
        out->adv_w = 0;
        out->glyph_id = LV_FONT_GLYPH_ID_NONE;
        out->is_placeholder = false;
        return true;
    }

    ttf_font_desc_t * dsc = (ttf_font_desc_t *)font->dsc;

    tiny_ttf_glyph_cache_data_t search_key = {
        .unicode = character,
    };


    int adv_w;
    lv_cache_entry_t * entry = lv_cache_acquire_or_create(dsc->glyph_cache, &search_key, (void *)dsc);

    if(entry == NULL) {
        if(!dsc->cache_size) {  /* no cache, do everything directly */
            int g1 = stbtt_FindGlyphIndex(&dsc->info, (int)character);
            if(g1 == 0) {
                return false;
            }
            tiny_ttf_glyph_cache_create_cb(&search_key, dsc);
            *out = search_key.glyph;
            adv_w = search_key.adv_w;

            /*Kerning correction*/
            if(font->kerning == LV_FONT_KERNING_NORMAL &&
               character_next != 0) {
                int g2 = stbtt_FindGlyphIndex(&dsc->info, (int)character_next); /* not using cache, only do glyph id lookup */
                if(g2) {
                    out->adv_w = ttf_get_glyph_pair_kerning_width(dsc, g1, g2, adv_w);
                }
            }

            return true;
        }
        LV_LOG_ERROR("cache not allocated");
        return false;
    }

    tiny_ttf_glyph_cache_data_t * data = lv_cache_entry_get_data(entry);
    *out = data->glyph;
    adv_w = data->adv_w;
    lv_cache_release(dsc->glyph_cache, entry, NULL);

    if(out->glyph_id == 0) {
        return false;
    }

    /*Kerning correction*/
    if(font->kerning == LV_FONT_KERNING_NORMAL &&
       character_next != 0) { /* check if we need to do any kerning calculations */
        uint32_t g1 = out->glyph_id;

        int g2 = 0;
        search_key.unicode = character_next; /* reuse search key */
        lv_cache_entry_t * entry_next = lv_cache_acquire_or_create(dsc->glyph_cache, &search_key, (void *)dsc);

        if(entry_next == NULL) {
            g2 = stbtt_FindGlyphIndex(&dsc->info, (int)character_next);
        }
        else {
            tiny_ttf_glyph_cache_data_t * data_next = lv_cache_entry_get_data(entry_next);
            g2 = data_next->glyph.glyph_id;
            lv_cache_release(dsc->glyph_cache, entry_next, NULL);
        }
        if(g2) {
            out->adv_w = ttf_get_glyph_pair_kerning_width(dsc, g1, g2, adv_w);
        }
    }

    return true; /*true: glyph found; false: glyph was not found*/
}

static void ttf_get_glyph_box_cb(const lv_font_t * font, uint32_t glyph_id, lv_font_glyph_box_t * box)
{
    if(glyph_id == 0) return;

    ttf_font_desc_t * dsc = (ttf_font_desc_t *)font->dsc;

    tiny_ttf_box_cache_data_t search_key = {
        .glyph_index = glyph_id,
    };

    lv_cache_entry_t * entry = lv_cache_acquire_or_create(dsc->box_cache, &search_key, (void *)dsc);
    if(entry == NULL) {
        if(dsc->cache_size) {
            LV_LOG_ERROR("cache not allocated");
            return;
        }
        /* no cache, do everything directly */
        tiny_ttf_box_cache_create_cb(&search_key, dsc);
        *box = search_key.box;
        return;
    }

    tiny_ttf_box_cache_data_t * data = lv_cache_entry_get_data(entry);
    *box = data->box;
    lv_cache_release(dsc->box_cache, entry, NULL);
}

static const void * ttf_get_glyph_bitmap_cb(const lv_font_t * font, uint32_t glyph_id, lv_font_bitmap_dsc_t * dsc_out,
                                            const lv_draw_buf_interface_t * ifc)
{
    ttf_font_desc_t * dsc = (ttf_font_desc_t *)font->dsc;
    tiny_ttf_cache_data_t search_key = {
        .glyph_index = glyph_id,
        .size = font->line_height,
        .ifc = ifc,
    };

    lv_cache_entry_t * entry = lv_cache_acquire_or_create(dsc->draw_data_cache, &search_key, (void *)font->dsc);
    if(entry == NULL) {
        if(!dsc->cache_size) {  /* no cache, do everything directly */
            if(tiny_ttf_draw_data_cache_create_cb(&search_key, (void *)font->dsc)) {
                /* use the cache entry to store the buffer if no cache specified */
                dsc_out->cache_entry = (lv_cache_entry_t *)search_key.draw_buf;
                return dsc_out->cache_entry;
            }
            else {
                return NULL;
            }
        }
        LV_LOG_ERROR("cache not allocated");
        return NULL;
    }

    dsc_out->cache_entry = entry;
    tiny_ttf_cache_data_t * cached_data = lv_cache_entry_get_data(entry);
    return cached_data->draw_buf;
}

static void ttf_release_glyph_cb(const lv_font_t * font, lv_font_bitmap_dsc_t * bitmap_dsc)
{
    LV_ASSERT_NULL(font);
    if(!bitmap_dsc) {
        return;
    }

    ttf_font_desc_t * dsc = (ttf_font_desc_t *)font->dsc;
    if(!dsc->cache_size) {  /* no cache, do everything directly */
        lv_draw_buf_destroy((lv_draw_buf_t *)bitmap_dsc->cache_entry);
    }
    else {
        if(bitmap_dsc->cache_entry == NULL) {
            return;
        }
        lv_cache_release(dsc->draw_data_cache, bitmap_dsc->cache_entry, NULL);
    }
    bitmap_dsc->cache_entry = NULL;
}

static void lv_tiny_ttf_cache_create(ttf_font_desc_t * dsc)
{
    /*Init cache*/
    dsc->glyph_cache = lv_cache_create(&lv_cache_class_lru_rb_count, sizeof(tiny_ttf_glyph_cache_data_t), dsc->cache_size,
    (lv_cache_ops_t) {
        .compare_cb = (lv_cache_compare_cb_t)tiny_ttf_glyph_cache_compare_cb,
        .create_cb = (lv_cache_create_cb_t)tiny_ttf_glyph_cache_create_cb,
        .free_cb = (lv_cache_free_cb_t)tiny_ttf_glyph_cache_free_cb
    });
    lv_cache_set_name(dsc->glyph_cache, "TINY_TTF_GLYPH");

    dsc->box_cache = lv_cache_create(&lv_cache_class_lru_rb_count, sizeof(tiny_ttf_box_cache_data_t), dsc->cache_size,
    (lv_cache_ops_t) {
        .compare_cb = (lv_cache_compare_cb_t)tiny_ttf_box_cache_compare_cb,
        .create_cb = (lv_cache_create_cb_t)tiny_ttf_box_cache_create_cb,
        .free_cb = (lv_cache_free_cb_t)tiny_ttf_box_cache_free_cb,
    });
    lv_cache_set_name(dsc->box_cache, "TINY_TTF_BOX");

    dsc->draw_data_cache = lv_cache_create(&lv_cache_class_lru_rb_count, sizeof(tiny_ttf_cache_data_t), dsc->cache_size,
    (lv_cache_ops_t) {
        .compare_cb = (lv_cache_compare_cb_t)tiny_ttf_draw_data_cache_compare_cb,
        .create_cb = (lv_cache_create_cb_t)tiny_ttf_draw_data_cache_create_cb,
        .free_cb = (lv_cache_free_cb_t)tiny_ttf_draw_data_cache_free_cb,
    });
    lv_cache_set_name(dsc->draw_data_cache, "TINY_TTF_DRAW_DATA");

    dsc->kerning_cache = lv_cache_create(&lv_cache_class_lru_rb_count, sizeof(tiny_ttf_kerning_cache_data_t),
                                         LV_TINY_TTF_CACHE_KERNING_CNT,
    (lv_cache_ops_t) {
        .compare_cb = (lv_cache_compare_cb_t)tiny_ttf_kerning_cache_compare_cb,
        .create_cb = (lv_cache_create_cb_t)tiny_ttf_kerning_cache_create_cb,
        .free_cb = (lv_cache_free_cb_t)tiny_ttf_kerning_cache_free_cb,
    });
    lv_cache_set_name(dsc->kerning_cache, "TINY_TTF_KERNING_DATA");
}

static lv_font_t * lv_tiny_ttf_create(const char * path, const void * data, size_t data_size, int32_t font_size,
                                      lv_font_kerning_t kerning, size_t cache_size)
{
    LV_ASSERT(path != NULL || data != NULL);
    LV_ASSERT(font_size > 0);
    ttf_font_desc_t * dsc = lv_malloc_zeroed(sizeof(ttf_font_desc_t));
    if(dsc == NULL) {
        LV_LOG_ERROR("tiny_ttf: out of memory");
        return NULL;
    }
#if LV_TINY_TTF_FILE_SUPPORT
    lv_mutex_init(&dsc->stream.mutex);
    if(path != NULL) {
        if(LV_FS_RES_OK != lv_fs_open(&dsc->file, path, LV_FS_MODE_RD)) {
            lv_free(dsc);
            LV_LOG_ERROR("tiny_ttf: unable to open %s\n", path);
            return NULL;
        }
        dsc->stream.file = &dsc->file;
    }
    else {
        dsc->stream.data = (const uint8_t *)data;
        dsc->stream.size = data_size;
    }
    if(0 == stbtt_InitFont(&dsc->info, &dsc->stream, stbtt_GetFontOffsetForIndex(&dsc->stream, 0))) {
        lv_free(dsc);
        LV_LOG_ERROR("tiny_ttf: init failed");
        return NULL;
    }

#else
    dsc->data_size = data_size;
    dsc->stream = (const uint8_t *)data;
    if(0 == stbtt_InitFont(&dsc->info, dsc->stream, stbtt_GetFontOffsetForIndex(dsc->stream, 0))) {
        lv_free(dsc);
        LV_LOG_ERROR("tiny_ttf: init failed");
        return NULL;
    }
#endif

    dsc->cache_size = cache_size;

    lv_font_t * out_font = lv_malloc_zeroed(sizeof(lv_font_t));
    if(out_font == NULL) {
        lv_free(dsc);
        LV_LOG_ERROR("tiny_ttf: out of memory");
        return NULL;
    }

    /* check if font  has kerning tables to use, else disable kerning automatically. */
    if(kerning != LV_FONT_KERNING_NONE && stbtt_KernTableCheck(&dsc->info) == 0) {
        /* disable kerning if font has no tables. */
        LV_LOG_INFO("Disabling kerning as font doesn't support it.");
        kerning = LV_FONT_KERNING_NONE;
    }

    dsc->kerning = kerning;
    out_font->kerning = kerning;

    out_font->get_character_glyph = ttf_get_character_glyph_cb;
    out_font->get_glyph_box = ttf_get_glyph_box_cb;
    out_font->get_glyph_bitmap = ttf_get_glyph_bitmap_cb;
    out_font->release_glyph = ttf_release_glyph_cb;
    out_font->dsc = dsc;
    if(path != NULL) {
        dsc->path = lv_strdup(path);
        if(dsc->path == NULL) LV_LOG_WARN("tiny_ttf: out of memory, the font can't be used with a shaping engine");
    }
    lv_tiny_ttf_set_size(out_font, font_size);
    return out_font;
}
#if LV_TINY_TTF_FILE_SUPPORT != 0

lv_font_t * lv_tiny_ttf_create_file_ex(const char * path, int32_t font_size, lv_font_kerning_t kerning,
                                       size_t cache_size)
{
    LV_CHECK_ARG(path != NULL, return NULL);
    LV_CHECK_ARG(font_size > 0, return NULL);

    return lv_tiny_ttf_create(path, NULL, 0, font_size, kerning, cache_size);
}

lv_font_t * lv_tiny_ttf_create_file(const char * path, int32_t font_size)
{
    LV_CHECK_ARG(path != NULL, return NULL);
    LV_CHECK_ARG(font_size > 0, return NULL);

    return lv_tiny_ttf_create(path, NULL, 0, font_size, LV_FONT_KERNING_NORMAL, LV_TINY_TTF_CACHE_GLYPH_CNT);
}

#endif

lv_font_t * lv_tiny_ttf_create_data_ex(const void * data, size_t data_size, int32_t font_size,
                                       lv_font_kerning_t kerning, size_t cache_size)
{
    LV_CHECK_ARG(data != NULL, return NULL);
    LV_CHECK_ARG(font_size > 0, return NULL);

    return lv_tiny_ttf_create(NULL, data, data_size, font_size, kerning, cache_size);
}
lv_font_t * lv_tiny_ttf_create_data(const void * data, size_t data_size, int32_t font_size)
{
    LV_CHECK_ARG(data != NULL, return NULL);
    LV_CHECK_ARG(font_size > 0, return NULL);

    return lv_tiny_ttf_create(NULL, data, data_size, font_size, LV_FONT_KERNING_NORMAL, LV_TINY_TTF_CACHE_GLYPH_CNT);
}

/*-----------------
 * Cache Callbacks
 *----------------*/

static bool tiny_ttf_glyph_cache_create_cb(tiny_ttf_glyph_cache_data_t * node, void * user_data)
{
    LV_ASSERT(node != NULL);
    LV_ASSERT(user_data != NULL);
    ttf_font_desc_t * dsc = (ttf_font_desc_t *)user_data;
    lv_font_character_glyph_t * glyph = &node->glyph;

    int g1 = stbtt_FindGlyphIndex(&dsc->info, (int)node->unicode);
    if(g1 == 0) {
        /* Glyph not found */
        lv_memzero(glyph, sizeof(*glyph));
        node->adv_w = 0;
        return true;
    }

    int advw;
    int lsb;
    stbtt_GetGlyphHMetrics(&dsc->info, g1, &advw, &lsb);
    if(dsc->kerning != LV_FONT_KERNING_NORMAL) { /* calculate default advance */
        glyph->adv_w = ttf_get_glyph_pair_kerning_width(dsc, g1, 0, advw);
    }
    else {
        glyph->adv_w = ttf_calculate_kerning_width(dsc->scale, advw, 0);
    }
    /* precalculate no kerning value */
    node->adv_w = advw;
    glyph->is_placeholder = false;
    glyph->glyph_id = (uint32_t)g1;

    return true;
}

static void tiny_ttf_glyph_cache_free_cb(tiny_ttf_glyph_cache_data_t * node, void * user_data)
{
    LV_UNUSED(node);
    LV_UNUSED(user_data);
}

static lv_cache_compare_res_t tiny_ttf_glyph_cache_compare_cb(const tiny_ttf_glyph_cache_data_t * lhs,
                                                              const tiny_ttf_glyph_cache_data_t * rhs)
{
    LV_ASSERT(lhs != NULL);
    LV_ASSERT(rhs != NULL);
    if(lhs->unicode != rhs->unicode) {
        return lhs->unicode > rhs->unicode ? 1 : -1;
    }

    return 0;
}

static bool tiny_ttf_box_cache_create_cb(tiny_ttf_box_cache_data_t * node, void * user_data)
{
    LV_ASSERT(node != NULL);
    LV_ASSERT(user_data != NULL);
    ttf_font_desc_t * dsc = (ttf_font_desc_t *)user_data;
    lv_font_glyph_box_t * box = &node->box;

    int x1, y1, x2, y2;
    stbtt_GetGlyphBitmapBox(&dsc->info, (int)node->glyph_index, dsc->scale, dsc->scale, &x1, &y1, &x2, &y2);

    lv_memzero(box, sizeof(*box));
    box->box_w = (x2 - x1 + 1);         /*width of the bitmap in [px]*/
    box->box_h = (y2 - y1 + 1);         /*height of the bitmap in [px]*/
    box->ofs_x = x1;                    /*X offset of the bitmap in [pf]*/
    box->ofs_y = -y2;                   /*Y offset of the bitmap measured from the as line*/
    box->format = LV_FONT_GLYPH_FORMAT_A8;

    return true;
}

static void tiny_ttf_box_cache_free_cb(tiny_ttf_box_cache_data_t * node, void * user_data)
{
    LV_UNUSED(node);
    LV_UNUSED(user_data);
}

static lv_cache_compare_res_t tiny_ttf_box_cache_compare_cb(const tiny_ttf_box_cache_data_t * lhs,
                                                            const tiny_ttf_box_cache_data_t * rhs)
{
    LV_ASSERT(lhs != NULL);
    LV_ASSERT(rhs != NULL);
    if(lhs->glyph_index != rhs->glyph_index) {
        return lhs->glyph_index > rhs->glyph_index ? 1 : -1;
    }

    return 0;
}

static bool tiny_ttf_draw_data_cache_create_cb(tiny_ttf_cache_data_t * node, void * user_data)
{
    LV_ASSERT(node != NULL);
    LV_ASSERT(user_data != NULL);
    int g1 = (int)node->glyph_index;
    if(g1 == 0) {
        /* Glyph not found */
        return false;
    }

    ttf_font_desc_t * dsc = (ttf_font_desc_t *)user_data;

    const stbtt_fontinfo * info = (const stbtt_fontinfo *)&dsc->info;
    int x1, y1, x2, y2;
    stbtt_GetGlyphBitmapBox(info, g1, dsc->scale, dsc->scale, &x1, &y1, &x2, &y2);
    int w, h;
    w = x2 - x1 + 1;
    h = y2 - y1 + 1;

    lv_draw_buf_t * draw_buf = lv_draw_buf_create_glyph(node->ifc, w, h, LV_COLOR_FORMAT_A8);
    if(NULL == draw_buf) {
        LV_LOG_ERROR("tiny_ttf: out of memory");
        return false;
    }

    lv_draw_buf_clear(draw_buf, NULL);

    lv_draw_buf_mapping_t mapping;
    if(lv_draw_buf_map(draw_buf, NULL, LV_DRAW_BUF_ACCESS_WRITE, &mapping) != LV_RESULT_OK) {
        LV_LOG_ERROR("tiny_ttf: could not map the draw buffer");
        lv_draw_buf_destroy(draw_buf);
        return false;
    }
    stbtt_MakeGlyphBitmap(info, mapping.data, w, h, mapping.stride, dsc->scale, dsc->scale, g1);
    lv_draw_buf_unmap(&mapping);

    node->draw_buf = draw_buf;
    return true;
}

static void tiny_ttf_draw_data_cache_free_cb(tiny_ttf_cache_data_t * node, void * user_data)
{
    LV_ASSERT(node != NULL);
    LV_UNUSED(user_data);

    lv_draw_buf_destroy(node->draw_buf);
}

static lv_cache_compare_res_t tiny_ttf_draw_data_cache_compare_cb(const tiny_ttf_cache_data_t * lhs,
                                                                  const tiny_ttf_cache_data_t * rhs)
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

static bool tiny_ttf_kerning_cache_create_cb(tiny_ttf_kerning_cache_data_t * node, void * user_data)
{
    LV_ASSERT(node != NULL);
    LV_ASSERT(user_data != NULL);
    tiny_ttf_kerning_cache_create_data_t * create_data = (tiny_ttf_kerning_cache_create_data_t *)user_data;
    const ttf_font_desc_t * dsc = create_data->dsc;
    const int adv_w = create_data->adv_w;
    const int k = stbtt_GetGlyphKernAdvance(&dsc->info, node->glyph1_idx, node->glyph2_idx);
    node->adv_w16 = ttf_calculate_kerning_width(dsc->scale, adv_w, k);
    return true;
}

static void tiny_ttf_kerning_cache_free_cb(tiny_ttf_kerning_cache_data_t * node, void * user_data)
{
    LV_UNUSED(node);
    LV_UNUSED(user_data);
}

static lv_cache_compare_res_t tiny_ttf_kerning_cache_compare_cb(const tiny_ttf_kerning_cache_data_t * lhs,
                                                                const tiny_ttf_kerning_cache_data_t * rhs)
{
    LV_ASSERT(lhs != NULL);
    LV_ASSERT(rhs != NULL);
    lv_cache_compare_res_t ret = lhs->glyph1_idx - rhs->glyph1_idx;
    if(ret == 0) {
        return lhs->glyph2_idx - rhs->glyph2_idx;
    }
    return ret;
}

static lv_font_t * tiny_ttf_font_create_cb(const lv_font_info_t * info, const void * src)
{
    LV_ASSERT(info != NULL);
    LV_ASSERT(src != NULL);
    const lv_tiny_ttf_font_src_t * font_src = src;

    if(font_src->path) {
#if LV_TINY_TTF_FILE_SUPPORT
        if(font_src->cache_size) {
            return lv_tiny_ttf_create_file_ex(font_src->path, info->size, info->kerning, font_src->cache_size);
        }

        return lv_tiny_ttf_create_file(font_src->path, info->size);
#else
        LV_LOG_WARN("LV_TINY_TTF_FILE_SUPPORT not enabled");
        return NULL;
#endif
    }

    if(font_src->cache_size) {
        return lv_tiny_ttf_create_data_ex(font_src->data, font_src->data_size, info->size, info->kerning, font_src->cache_size);
    }

    return lv_tiny_ttf_create_data(font_src->data, font_src->data_size, info->size);
}

static void tiny_ttf_font_delete_cb(lv_font_t * font)
{
    lv_tiny_ttf_destroy(font);
}

static void * tiny_ttf_font_dup_src_cb(const void * src)
{
    LV_ASSERT(src != NULL);
    const lv_tiny_ttf_font_src_t * font_src = src;

    lv_tiny_ttf_font_src_t * new_src = lv_malloc_zeroed(sizeof(lv_tiny_ttf_font_src_t));
    LV_ASSERT_MALLOC(new_src);
    *new_src = *font_src;

    if(font_src->path) {
        new_src->path = lv_strdup(font_src->path);
    }

    return new_src;
}

static void tiny_ttf_font_free_src_cb(void * src)
{
    LV_ASSERT(src != NULL);
    lv_tiny_ttf_font_src_t * font_src = src;
    if(font_src->path) {
        lv_free((char *)font_src->path);
        font_src->path = NULL;
    }

    lv_free(font_src);
}

#endif
