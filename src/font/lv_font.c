/**
 * @file lv_font.c
 *
 */

/*********************
 *      INCLUDES
 *********************/

#include "lv_font_private.h"
#include "../misc/lv_text_private.h"
#include "../misc/lv_utils.h"

/*********************
 *      DEFINES
 *********************/

/**********************
 *      TYPEDEFS
 **********************/

/**********************
 *  STATIC PROTOTYPES
 **********************/

/**********************
 *  STATIC VARIABLES
 **********************/

/**********************
 *  GLOBAL VARIABLES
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

void lv_font_get_glyph_box(const lv_font_t * font, uint32_t glyph_id, lv_font_glyph_box_t * box)
{
    LV_CHECK_ARG(font != NULL, return);
    LV_CHECK_ARG(box != NULL, return);

    lv_font_get_glyph_box_internal(font, glyph_id, box);
}

void lv_font_get_glyph_box_internal(const lv_font_t * font, uint32_t glyph_id, lv_font_glyph_box_t * box)
{
    LV_ASSERT(font != NULL);
    LV_ASSERT(box != NULL);

    /*Called for each glyph, and it's faster than `lv_memzero`*/
    *box = (lv_font_glyph_box_t) {
        0
    };
    if(glyph_id == LV_FONT_GLYPH_ID_NONE) return;

    font->get_glyph_box(font, glyph_id, box);
}

const void * lv_font_get_glyph_bitmap(const lv_font_t * font, uint32_t glyph_id, lv_font_bitmap_dsc_t * dsc,
                                      const lv_draw_buf_interface_t * ifc)
{
    LV_CHECK_ARG(font != NULL, return NULL);
    LV_CHECK_ARG(dsc != NULL, return NULL);
    LV_CHECK_ARG(ifc != NULL, return NULL);

    return lv_font_get_glyph_bitmap_internal(font, glyph_id, dsc, ifc);
}

const void * lv_font_get_glyph_bitmap_internal(const lv_font_t * font, uint32_t glyph_id, lv_font_bitmap_dsc_t * dsc,
                                               const lv_draw_buf_interface_t * ifc)
{
    LV_ASSERT(font != NULL);
    LV_ASSERT(dsc != NULL);
    LV_ASSERT(ifc != NULL);

    if(glyph_id == LV_FONT_GLYPH_ID_NONE) return NULL;

    return font->get_glyph_bitmap(font, glyph_id, dsc, ifc);
}

const void * lv_font_get_glyph_static_bitmap(const lv_font_t * font, uint32_t glyph_id)
{
    LV_CHECK_ARG(font != NULL, return NULL);
    return lv_font_get_glyph_static_bitmap_internal(font, glyph_id);
}

const void * lv_font_get_glyph_static_bitmap_internal(const lv_font_t * font, uint32_t glyph_id)
{
    LV_ASSERT(font != NULL);

    if(font->static_bitmap == 0) {
        LV_LOG_WARN("Requesting static bitmap of a non-static bitmap of %p font", (void *)font);
        return NULL;
    }

    if(glyph_id == LV_FONT_GLYPH_ID_NONE) return NULL;

    /*A static bitmap is not copied to a draw buffer*/
    lv_font_bitmap_dsc_t dsc = { .raw = true };
    /*The bitmap is in the font, `dsc` has no part of it*/
    /* cppcheck-suppress returnDanglingLifetime */
    return font->get_glyph_bitmap(font, glyph_id, &dsc, lv_draw_buf_get_cpu_interface());
}

void lv_font_glyph_release_draw_data(const lv_font_t * font, lv_font_bitmap_dsc_t * dsc)
{
    LV_CHECK_ARG(font != NULL, return);
    LV_CHECK_ARG(dsc != NULL, return);
    lv_font_glyph_release_draw_data_internal(font, dsc);
}

void lv_font_glyph_release_draw_data_internal(const lv_font_t * font, lv_font_bitmap_dsc_t * dsc)
{
    LV_ASSERT(dsc != NULL);
    if(!dsc->cache_entry) {
        return;
    }

    if(font != NULL && font->release_glyph) {
        font->release_glyph(font, dsc);
    }
}

bool lv_font_get_character_glyph(const lv_font_t * font, lv_font_character_glyph_t * out, uint32_t character,
                                 uint32_t character_next)
{

    LV_CHECK_ARG(out != NULL, return false);
    LV_CHECK_ARG(font != NULL, return false);
    return lv_font_get_character_glyph_internal(font, out, character, character_next);
}

bool lv_font_get_character_glyph_internal(const lv_font_t * font, lv_font_character_glyph_t * out, uint32_t character,
                                          uint32_t character_next)
{

    LV_ASSERT(out != NULL);
    LV_ASSERT(font != NULL);

#if LV_USE_FONT_PLACEHOLDER
    const lv_font_t * placeholder_font = NULL;
#endif
    const lv_font_t * f = font;
    const bool has_kerning = f->kerning != LV_FONT_KERNING_NONE;

    /*Called for each character, and it's faster than `lv_memzero`*/
    *out = (lv_font_character_glyph_t) {
        0
    };

    while(f) {
        bool found = f->get_character_glyph(f, out, character,
                                            has_kerning ? character_next : 0);
        if(found) {
            if(!out->is_placeholder) {
                out->resolved_font = f;
                return true;
            }
#if LV_USE_FONT_PLACEHOLDER
            else if(placeholder_font == NULL) {
                placeholder_font = f;
            }
#endif
        }
        f = f->fallback;
    }

#if LV_USE_FONT_PLACEHOLDER
    if(placeholder_font != NULL) {
        placeholder_font->get_character_glyph(placeholder_font, out, character,
                                              has_kerning ? character_next : 0);
        out->resolved_font = placeholder_font;
        return true;
    }
#endif

#if LV_USE_FONT_PLACEHOLDER
    out->adv_w = font->line_height / 2 + 2;
#else
    out->adv_w = 0;
#endif

    out->resolved_font = NULL;
    out->glyph_id = LV_FONT_GLYPH_ID_NONE;
    out->is_placeholder = true;

    return false;
}

uint16_t lv_font_get_glyph_width(const lv_font_t * font, uint32_t character, uint32_t character_next)
{
    LV_CHECK_ARG(font != NULL, return 0);
    return lv_font_get_glyph_width_internal(font, character, character_next);
}

uint16_t lv_font_get_glyph_width_internal(const lv_font_t * font, uint32_t character, uint32_t character_next)
{
    LV_ASSERT(font != NULL);
    lv_font_character_glyph_t g;

    /*Return zero if the character is a marker*/
    if(lv_text_is_marker(character)) return 0;

    lv_font_get_character_glyph_internal(font, &g, character, character_next);

    return g.adv_w;
}

void lv_font_set_kerning(lv_font_t * font, lv_font_kerning_t kerning)
{
    LV_CHECK_ARG(font != NULL, return);
    font->kerning = kerning;
}

int32_t lv_font_get_line_height(const lv_font_t * font)
{
    LV_CHECK_ARG(font != NULL, return 0);

    return lv_font_get_line_height_internal(font);
}


const lv_font_t * lv_font_get_default(void)
{
    return LV_FONT_DEFAULT;
}

bool lv_font_info_is_equal(const lv_font_info_t * ft_info_1, const lv_font_info_t * ft_info_2)
{
    LV_CHECK_ARG(ft_info_1 != NULL, return false);
    LV_CHECK_ARG(ft_info_2 != NULL, return false);

    bool is_equal = (ft_info_1->size == ft_info_2->size
                     && ft_info_1->style == ft_info_2->style
                     && ft_info_1->render_mode == ft_info_2->render_mode
                     && ft_info_1->weight == ft_info_2->weight
                     && ft_info_1->face_index == ft_info_2->face_index
                     && ft_info_1->kerning == ft_info_2->kerning
                     && lv_strcmp(ft_info_1->name, ft_info_2->name) == 0);

    return is_equal;
}

bool lv_font_has_static_bitmap(const lv_font_t * font)
{
    LV_CHECK_ARG(font != NULL, return false);
    return lv_font_has_static_bitmap_internal(font);
}

void lv_font_ttf_src_init(lv_font_ttf_src_t * src)
{
    LV_CHECK_ARG(src != NULL, return);
    lv_memzero(src, sizeof(lv_font_ttf_src_t));
}

int32_t lv_font_glyph_compare(const lv_font_t * font_lhs, uint32_t glyph_id_lhs,
                              const lv_font_t * font_rhs, uint32_t glyph_id_rhs)
{
    if(font_lhs != font_rhs) {
        return (lv_uintptr_t)font_lhs > (lv_uintptr_t)font_rhs ? 1 : -1;
    }

    if(glyph_id_lhs == glyph_id_rhs) {
        return 0;
    }
    return glyph_id_lhs > glyph_id_rhs ? 1 : -1;
}

/**********************
 *   STATIC FUNCTIONS
 **********************/
