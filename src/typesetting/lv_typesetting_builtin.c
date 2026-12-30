/**
 * @file lv_typesetting_builtin.c
 * The built-in engine: each character is one glyph and Arabic characters are replaced with their forms.
 */

/*********************
 *      INCLUDES
 *********************/

#include "lv_typesetting_private.h"

#if LV_USE_TYPESETTING == LV_TYPESETTING_BUILTIN

#include "../font/lv_font_private.h"
#include "../misc/lv_bidi_private.h"
#include "../misc/lv_text_ap.h"

/*********************
 *      DEFINES
 *********************/

/**********************
 *      TYPEDEFS
 **********************/

/**********************
 *  STATIC PROTOTYPES
 **********************/

static bool add_character(lv_typesetting_shape_state_t * ts, const lv_font_t * font, uint32_t character,
                          uint32_t character_right, uint32_t text_index);

/**********************
 *  STATIC VARIABLES
 **********************/

/**********************
 *      MACROS
 **********************/

/**********************
 *   GLOBAL FUNCTIONS
 **********************/

void lv_typesetting_engine_init(void)
{
}

void lv_typesetting_engine_deinit(void)
{
}

lv_result_t lv_typesetting_engine_init_font(lv_font_t * font, const lv_font_ttf_src_t * ttf_src)
{
    LV_CHECK_ARG(font != NULL, return LV_RESULT_INVALID);
    LV_UNUSED(ttf_src);

    /*`get_character_glyph` has everything this engine needs*/
    font->typeset_data = NULL;
    return LV_RESULT_OK;
}

void lv_typesetting_engine_deinit_font(lv_font_t * font)
{
    LV_CHECK_ARG(font != NULL, return);
    LV_UNUSED(font);
}

lv_result_t lv_typesetting_engine_shape_part(lv_typesetting_shape_state_t * ts, const lv_typesetting_part_t * part)
{
    LV_ASSERT(ts != NULL);
    LV_ASSERT(part != NULL);

    const uint32_t end = part->start + part->len;
    const uint32_t glyph_start = ts->glyph_cnt;
    uint32_t i = part->start;

    /*The character on the left in a right to left text, needed for kerning*/
    uint32_t character_prev = 0;
    if(part->is_rtl && i > 0) {
        uint32_t prev = i;
        character_prev = lv_text_encoded_prev(part->text, &prev);
    }

#if LV_TYPESETTING_BUILTIN_ARABIC
    lv_text_ap_state_t ap_state;
    lv_text_ap_state_init(&ap_state, part->text, part->start, end, part->text_end);
#endif

    uint32_t next = i;
    uint32_t character_next = i < end ? lv_text_encoded_next(part->text, &next) : 0;

    while(i < end) {
        const uint32_t text_index = i;
        uint32_t character = character_next;
        i = next;
        if(i == text_index) break;
        character_next = i < part->text_end ? lv_text_encoded_next(part->text, &next) : 0;

#if LV_TYPESETTING_BUILTIN_ARABIC
        if(!lv_text_ap_shape_letter(&ap_state, &character, i)) continue;
#endif

        uint32_t character_right;
        if(part->is_rtl) {
#if LV_TYPESETTING_BUILTIN_BIDI
            character = lv_bidi_get_mirrored(character);
#endif
            character_right = character_prev;
            character_prev = character;
        }
        else {
            const uint32_t kerning_end = part->is_line_end ? end : part->text_end;
            character_right = i < kerning_end ? character_next : 0;
        }

        if(!add_character(ts, part->font, character, character_right, text_index)) return LV_RESULT_INVALID;
    }

    if(part->is_rtl) lv_typesetting_reverse_glyphs(ts, glyph_start);

    return LV_RESULT_OK;
}

bool lv_typesetting_engine_get_ligature_caret(const lv_font_t * font, uint32_t glyph_id, bool is_rtl,
                                              uint32_t caret_index, uint32_t caret_cnt, int32_t * x_64)
{
    LV_UNUSED(font);
    LV_UNUSED(glyph_id);
    LV_UNUSED(is_rtl);
    LV_UNUSED(caret_index);
    LV_UNUSED(caret_cnt);
    LV_UNUSED(x_64);
    return false;
}

/**********************
 *   STATIC FUNCTIONS
 **********************/

static bool add_character(lv_typesetting_shape_state_t * ts, const lv_font_t * font, uint32_t character,
                          uint32_t character_right, uint32_t text_index)
{
    lv_typesetting_glyph_t * glyph = lv_typesetting_add_glyph(ts);
    if(glyph == NULL) return false;

    glyph->x_64 = 0;
    glyph->y_64 = 0;
    glyph->text_index = text_index;

    if(lv_text_is_marker(character)) {
        glyph->font = font;
        glyph->glyph_id = LV_FONT_GLYPH_ID_NONE;
        glyph->adv_w_64 = 0;
        return true;
    }

    lv_font_character_glyph_t character_glyph;
    lv_font_get_character_glyph_internal(font, &character_glyph, character, character_right);
    glyph->font = character_glyph.resolved_font;
    glyph->glyph_id = character_glyph.glyph_id;
    glyph->adv_w_64 = lv_typesetting_px_to_64(character_glyph.adv_w);

    return true;
}

#endif /*LV_USE_TYPESETTING == LV_TYPESETTING_BUILTIN*/
