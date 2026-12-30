/**
 * @file lv_imgfont.c
 *
 */

/*********************
 *      INCLUDES
 *********************/
#include "../../lvgl.h"

#if LV_USE_IMGFONT

#include "../../misc/lv_array.h"
#include "../../osal/lv_os_private.h"

/*********************
 *      DEFINES
 *********************/

/**********************
 *      TYPEDEFS
 **********************/
typedef struct {
    lv_font_t font;                     /**< The font given to the user*/
    lv_imgfont_get_path_cb_t path_cb;   /**< The user's callback to get the image of a character*/
    void * user_data;                   /**< Passed to `path_cb`*/
    lv_array_t glyphs;      /**< Array of `imgfont_glyph_t`. The glyph ID is the index in it*/
    lv_mutex_t glyphs_lock; /**< The draw threads and the LVGL thread both use `glyphs`*/
} imgfont_dsc_t;

typedef struct {
    const void * src;       /**< The image source, e.g. a pointer to an `lv_image_dsc_t` or a path*/
    int32_t ofs_y;          /**< Vertical offset of the image given by the user*/
    uint16_t w;             /**< Width of the image in pixels*/
    uint16_t h;             /**< Height of the image in pixels*/
    bool src_is_copy;       /**< true: `src` is a path copied by the font, so the font has to free it*/
} imgfont_glyph_t;

/**********************
 *  STATIC PROTOTYPES
 **********************/
static bool imgfont_get_character_glyph(const lv_font_t * font, lv_font_character_glyph_t * out,
                                        uint32_t character, uint32_t character_next);
static void imgfont_get_glyph_box(const lv_font_t * font, uint32_t glyph_id, lv_font_glyph_box_t * box);
static const void * imgfont_get_glyph_bitmap(const lv_font_t * font, uint32_t glyph_id, lv_font_bitmap_dsc_t * dsc_out,
                                             const lv_draw_buf_interface_t * ifc);
static imgfont_glyph_t get_glyph(const lv_font_t * font, uint32_t glyph_id);
static uint32_t get_glyph_id(imgfont_dsc_t * dsc, const void * src, int32_t ofs_y, const lv_image_header_t * header);
static bool is_path(const void * src);

/**********************
 *  STATIC VARIABLES
 **********************/

/**********************
 * GLOBAL PROTOTYPES
 **********************/

/**********************
 *      MACROS
 **********************/

/**********************
 *   GLOBAL FUNCTIONS
 **********************/
lv_font_t * lv_imgfont_create(uint16_t height, lv_imgfont_get_path_cb_t path_cb, void * user_data)
{
    imgfont_dsc_t * dsc = lv_malloc_zeroed(sizeof(imgfont_dsc_t));
    LV_ASSERT_MALLOC(dsc);
    if(dsc == NULL) return NULL;

    if(lv_array_init(&dsc->glyphs, LV_ARRAY_DEFAULT_CAPACITY, sizeof(imgfont_glyph_t)) != LV_RESULT_OK) {
        lv_free(dsc);
        return NULL;
    }
    lv_mutex_init(&dsc->glyphs_lock);

    dsc->path_cb = path_cb;
    dsc->user_data = user_data;

    lv_font_t * font = &dsc->font;
    font->dsc = dsc;
    font->get_character_glyph = imgfont_get_character_glyph;
    font->get_glyph_box = imgfont_get_glyph_box;
    font->get_glyph_bitmap = imgfont_get_glyph_bitmap;
    font->subpx = LV_FONT_SUBPX_NONE;
    font->line_height = height;
    font->base_line = 0;
    font->underline_position = 0;
    font->underline_thickness = 0;

    if(lv_typesetting_engine_init_font(font, NULL) != LV_RESULT_OK) {
        lv_imgfont_destroy(font);
        return NULL;
    }

    return font;
}

void lv_imgfont_destroy(lv_font_t * font)
{
    if(font == NULL) return;

    lv_typesetting_engine_deinit_font(font);

    imgfont_dsc_t * dsc = (imgfont_dsc_t *)font->dsc;
    for(uint32_t i = 0; i < lv_array_size(&dsc->glyphs); i++) {
        imgfont_glyph_t * glyph = lv_array_at(&dsc->glyphs, i);
        if(glyph->src_is_copy) lv_free((void *)glyph->src);
    }
    lv_array_deinit(&dsc->glyphs);
    lv_mutex_delete(&dsc->glyphs_lock);
    lv_free(dsc);
}

/**********************
 *   STATIC FUNCTIONS
 **********************/

static void imgfont_get_glyph_box(const lv_font_t * font, uint32_t glyph_id, lv_font_glyph_box_t * box)
{
    const imgfont_glyph_t glyph = get_glyph(font, glyph_id);
    if(glyph.src == NULL) return;

    box->box_w = glyph.w;
    box->box_h = glyph.h;
    box->ofs_y = glyph.ofs_y;
    box->format = LV_FONT_GLYPH_FORMAT_IMAGE;
}

static const void * imgfont_get_glyph_bitmap(const lv_font_t * font, uint32_t glyph_id, lv_font_bitmap_dsc_t * dsc_out,
                                             const lv_draw_buf_interface_t * ifc)
{
    LV_UNUSED(dsc_out);
    LV_UNUSED(ifc); /*The glyph is an image source, the image decoder creates its buffer*/

    return get_glyph(font, glyph_id).src;
}

/**
 * Get a glyph from the list of glyphs. It's a copy, as the list might be reallocated once it's unlocked.
 * @param font      the image font
 * @param glyph_id  the ID of the glyph
 * @return          the glyph. Its `src` is NULL if there is no glyph with this ID.
 */
static imgfont_glyph_t get_glyph(const lv_font_t * font, uint32_t glyph_id)
{
    imgfont_dsc_t * dsc = (imgfont_dsc_t *)font->dsc;
    imgfont_glyph_t glyph;
    lv_memzero(&glyph, sizeof(glyph));
    lv_mutex_lock(&dsc->glyphs_lock);
    if(glyph_id < lv_array_size(&dsc->glyphs)) {
        glyph = *(imgfont_glyph_t *)lv_array_at(&dsc->glyphs, glyph_id);
    }
    lv_mutex_unlock(&dsc->glyphs_lock);

    return glyph;
}

static bool imgfont_get_character_glyph(const lv_font_t * font, lv_font_character_glyph_t * out,
                                        uint32_t character, uint32_t character_next)
{
    LV_ASSERT_NULL(font);

    imgfont_dsc_t * dsc = (imgfont_dsc_t *)font->dsc;
    LV_ASSERT_NULL(dsc);
    if(dsc->path_cb == NULL) return false;

    int32_t offset_y = 0;

    const void * img_src = dsc->path_cb(font, character, character_next, &offset_y, dsc->user_data);
    if(img_src == NULL) return false;

    lv_image_header_t header;
    if(lv_image_decoder_get_info(img_src, &header) != LV_RESULT_OK) {
        return false;
    }

    uint32_t glyph_id = get_glyph_id(dsc, img_src, offset_y, &header);
    if(glyph_id == LV_FONT_GLYPH_ID_NONE) return false;

    out->is_placeholder = 0;
    out->adv_w  = header.w;
    out->glyph_id = glyph_id;

    return true;
}

/**
 * Find the ID of an image, or add the image to the list of glyphs if it's not there yet.
 * @param dsc       the image font
 * @param src       the image source returned by the user's callback
 * @param ofs_y     the offset returned by the user's callback
 * @param header    header of the image
 * @return          the ID or `LV_FONT_GLYPH_ID_NONE` if out of memory
 */
static uint32_t get_glyph_id(imgfont_dsc_t * dsc, const void * src, int32_t ofs_y, const lv_image_header_t * header)
{
    const bool path = is_path(src);
    uint32_t id = LV_FONT_GLYPH_ID_NONE;

    lv_mutex_lock(&dsc->glyphs_lock);
    const uint32_t cnt = lv_array_size(&dsc->glyphs);
    for(uint32_t i = 0; i < cnt; i++) {
        imgfont_glyph_t * glyph = lv_array_at(&dsc->glyphs, i);
        if(glyph->src_is_copy != path || glyph->ofs_y != ofs_y) continue;
        if(path ? lv_strcmp(glyph->src, src) == 0 : glyph->src == src) {
            /*The content behind the same source might have changed*/
            glyph->w = header->w;
            glyph->h = header->h;
            id = i;
            break;
        }
    }

    if(id == LV_FONT_GLYPH_ID_NONE) {
        /*The callback can return the path in a temporary buffer*/
        const imgfont_glyph_t glyph = {
            .src = path ? lv_strdup(src) : src,
            .ofs_y = ofs_y,
            .w = header->w,
            .h = header->h,
            .src_is_copy = path,
        };

        if(glyph.src != NULL) {
            if(lv_array_push_back(&dsc->glyphs, &glyph) == LV_RESULT_OK) id = cnt;
            else if(path) lv_free((void *)glyph.src);
        }
    }
    lv_mutex_unlock(&dsc->glyphs_lock);

    if(id == LV_FONT_GLYPH_ID_NONE) LV_LOG_WARN("Out of memory, the image can't be used as a glyph");
    return id;
}

static bool is_path(const void * src)
{
    if(lv_image_src_get_type(src) != LV_IMAGE_SRC_FILE) return false;

#if LV_USE_FS_MEMFS
    /*It's an `lv_fs_path_ex_t`, which has more data after the string*/
    if(*(const char *)src == LV_FS_MEMFS_LETTER) return false;
#endif

    return true;
}

#endif /*LV_USE_IMGFONT*/
