/**
 * @file lv_typesetting_harfbuzz.c
 * The HarfBuzz engine: supports all the scripts if the font is made from a TTF file.
 */

/*********************
 *      INCLUDES
 *********************/

#include "lv_typesetting_harfbuzz_private.h"

#if LV_USE_TYPESETTING == LV_TYPESETTING_HARFBUZZ

#include "../core/lv_global.h"
#include "../font/lv_font_private.h"
#include <hb-ot.h>

/*********************
 *      DEFINES
 *********************/

#define FEATURE_CNT_MAX     3

#define state_ptr LV_GLOBAL_DEFAULT()->typesetting_harfbuzz

/**********************
 *      TYPEDEFS
 **********************/

/** Characters of a part with the same font and script*/
typedef struct {
    const lv_font_t * font;     /**< NULL if no font has the characters*/
    hb_script_t script;         /**< The writing system, e.g. Latin or Arabic. HarfBuzz shapes them differently*/
    uint32_t start;             /**< Byte index of the first character in the text*/
    uint32_t end;               /**< Byte index of the end of the last character in the text*/
} segment_t;

/**********************
 *  STATIC PROTOTYPES
 **********************/

static void get_segment(const lv_typesetting_part_t * part, uint32_t start, segment_t * segment);
static const lv_font_t * find_font(const lv_font_t * font, uint32_t character);
static bool font_has_character(const lv_font_t * font, uint32_t character);
static bool is_joined_to_previous(const lv_font_t * font, uint32_t character);
static bool shape_segment(lv_typesetting_shape_state_t * ts, const lv_typesetting_part_t * part,
                          const segment_t * segment);
static bool add_missing_characters(lv_typesetting_shape_state_t * ts, const lv_typesetting_part_t * part,
                                   const segment_t * segment);
static void set_character_glyph(lv_typesetting_glyph_t * glyph, const lv_font_t * font, uint32_t character,
                                uint32_t character_right);
static uint32_t get_character_right(const lv_typesetting_part_t * part, const segment_t * segment,
                                    const hb_glyph_info_t * infos,
                                    uint32_t info_cnt, uint32_t i);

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
    struct _lv_typesetting_harfbuzz_t * state = lv_zalloc(sizeof(struct _lv_typesetting_harfbuzz_t));
    LV_ASSERT_MALLOC(state);
    if(state == NULL) return;

    lv_mutex_init(&state->lock);
    lv_typesetting_engine_hb_lists_init(state);
    state->buffer = hb_buffer_create();
    state->character_funcs = lv_typesetting_engine_hb_character_funcs_create();
    state_ptr = state;
}

void lv_typesetting_engine_deinit(void)
{
    struct _lv_typesetting_harfbuzz_t * state = state_ptr;
    if(state == NULL) return;

    lv_typesetting_engine_hb_character_font_remove_all();
    if(!lv_ll_is_empty(&state->faces)) LV_LOG_WARN("There are fonts which are not deleted");
    hb_font_funcs_destroy(state->character_funcs);
    hb_buffer_destroy(state->buffer);
    lv_mutex_delete(&state->lock);
    lv_free(state);
    state_ptr = NULL;
}

lv_result_t lv_typesetting_engine_init_font(lv_font_t * font, const lv_font_ttf_src_t * ttf_src)
{
    LV_CHECK_ARG(font != NULL, return LV_RESULT_INVALID);

    /*Without a TTF file the characters are shaped with `get_character_glyph`*/
    font->typeset_data = NULL;
    if(ttf_src == NULL) return LV_RESULT_OK;
    LV_CHECK_ARG(ttf_src->path != NULL || ttf_src->data != NULL, return LV_RESULT_INVALID);

    lv_hb_ttf_font_t * ttf_font = lv_malloc(sizeof(lv_hb_ttf_font_t));
    if(ttf_font == NULL) return LV_RESULT_INVALID;

    struct _lv_typesetting_harfbuzz_t * state = lv_typesetting_engine_hb_get_state();
    lv_mutex_lock(&state->lock);
    ttf_font->face = lv_typesetting_engine_hb_face_acquire(ttf_src);
    lv_mutex_unlock(&state->lock);
    if(ttf_font->face == NULL) {
        lv_free(ttf_font);
        return LV_RESULT_INVALID;
    }

    ttf_font->hb_font = hb_font_create(lv_typesetting_engine_hb_face_get(ttf_font->face));
    const int scale = (int)ttf_src->size * (1 << LV_HB_SCALE_SHIFT);
    hb_font_set_scale(ttf_font->hb_font, scale, scale);
    if(ttf_src->weight > 0) {
        hb_font_set_variation(ttf_font->hb_font, HB_OT_TAG_VAR_AXIS_WEIGHT, (float)ttf_src->weight);
    }
    hb_font_make_immutable(ttf_font->hb_font);

    font->typeset_data = ttf_font;
    return LV_RESULT_OK;
}

void lv_typesetting_engine_deinit_font(lv_font_t * font)
{
    LV_CHECK_ARG(font != NULL, return);

    struct _lv_typesetting_harfbuzz_t * state = lv_typesetting_engine_hb_get_state();
    lv_mutex_lock(&state->lock);
    lv_hb_ttf_font_t * ttf_font = font->typeset_data;
    if(ttf_font) {
        hb_font_destroy(ttf_font->hb_font);
        lv_typesetting_engine_hb_face_release(ttf_font->face);
        lv_free(ttf_font);
        font->typeset_data = NULL;
    }
    else {
        lv_typesetting_engine_hb_character_font_remove(font);
    }
    lv_mutex_unlock(&state->lock);
}

lv_result_t lv_typesetting_engine_shape_part(lv_typesetting_shape_state_t * ts, const lv_typesetting_part_t * part)
{
    LV_ASSERT(ts != NULL);
    LV_ASSERT(part != NULL);

    struct _lv_typesetting_harfbuzz_t * state = lv_typesetting_engine_hb_get_state();
    const uint32_t glyph_start = ts->glyph_cnt;
    const uint32_t end = part->start + part->len;
    bool success = true;

    lv_mutex_lock(&state->lock);
    segment_t segment;
    uint32_t i;
    for(i = part->start; i < end && success; i = segment.end) {
        get_segment(part, i, &segment);
        if(segment.font) success = shape_segment(ts, part, &segment);
        else success = add_missing_characters(ts, part, &segment);
    }
    lv_mutex_unlock(&state->lock);

    if(!success) return LV_RESULT_INVALID;

    /*The glyphs were added in the order of the text*/
    if(part->is_rtl) lv_typesetting_reverse_glyphs(ts, glyph_start);

    return LV_RESULT_OK;
}

bool lv_typesetting_engine_get_ligature_caret(const lv_font_t * font, uint32_t glyph_id, bool is_rtl,
                                              uint32_t caret_index, uint32_t caret_cnt, int32_t * x_64)
{
    LV_ASSERT(font != NULL);
    LV_ASSERT(x_64 != NULL);
    if(font->typeset_data == NULL) return false;

    struct _lv_typesetting_harfbuzz_t * state = lv_typesetting_engine_hb_get_state();
    hb_position_t caret = 0;
    unsigned int found_cnt = 1;
    lv_mutex_lock(&state->lock);
    hb_font_t * hb_font = lv_typesetting_engine_hb_get_font(font);
    uint32_t font_caret_cnt = hb_ot_layout_get_ligature_carets(hb_font, is_rtl ? HB_DIRECTION_RTL : HB_DIRECTION_LTR,
                                                               glyph_id, caret_index, &found_cnt, &caret);
    lv_mutex_unlock(&state->lock);
    if(font_caret_cnt != caret_cnt || found_cnt != 1) return false;

    *x_64 = caret;
    return true;
}

struct _lv_typesetting_harfbuzz_t * lv_typesetting_engine_hb_get_state(void)
{
    LV_ASSERT(state_ptr != NULL);
    return state_ptr;
}

/**********************
 *   STATIC FUNCTIONS
 **********************/

/**
 * Get the characters from `start` which can be shaped together
 */
static void get_segment(const lv_typesetting_part_t * part, uint32_t start, segment_t * segment)
{
    hb_unicode_funcs_t * unicode_funcs = hb_unicode_funcs_get_default();
    const uint32_t end = part->start + part->len;
    segment->font = NULL;
    segment->script = HB_SCRIPT_COMMON;
    segment->start = start;

    uint32_t i = start;
    while(i < end) {
        uint32_t next = i;
        uint32_t character = lv_text_encoded_next(part->text, &next);
        if(next == i || next > end) next = end;

        /*Spaces, punctuation and combining marks belong to any script*/
        const hb_script_t script = hb_unicode_script(unicode_funcs, character);
        if(script != HB_SCRIPT_COMMON && script != HB_SCRIPT_INHERITED && script != HB_SCRIPT_UNKNOWN) {
            if(segment->script == HB_SCRIPT_COMMON) segment->script = script;
            else if(segment->script != script) break;
        }

        const bool is_first = i == start;
        if(is_first || segment->font == NULL || !is_joined_to_previous(segment->font, character)) {
            const lv_font_t * font = find_font(part->font, character);
            if(is_first) segment->font = font;
            else if(segment->font != font) break;
        }

        i = next;
    }
    segment->end = i;
}

/**
 * Find the first font in the fallback chain which has a character
 */
static const lv_font_t * find_font(const lv_font_t * font, uint32_t character)
{
    /*New lines, tabs, etc. have no glyph*/
    if(character < 0x20) return NULL;

    const lv_font_t * f;
    for(f = font; f; f = f->fallback) {
        if(font_has_character(f, character)) return f;
    }

    /*HarfBuzz can replace or hide the invisible characters which are not in the font*/
    return lv_text_is_marker(character) ? font : NULL;
}

static bool font_has_character(const lv_font_t * font, uint32_t character)
{
    hb_font_t * hb_font = lv_typesetting_engine_hb_get_font(font);
    hb_codepoint_t glyph;
    return hb_font && hb_font_get_nominal_glyph(hb_font, character, &glyph);
}

/**
 * Keep the marks and the joiners in the same segment with their character, even if another font would have them too
 */
static bool is_joined_to_previous(const lv_font_t * font, uint32_t character)
{
    if(character < 0x20) return false;
    if(lv_text_is_marker(character)) return true;

    switch(hb_unicode_general_category(hb_unicode_funcs_get_default(), character)) {
        case HB_UNICODE_GENERAL_CATEGORY_SPACING_MARK:
        case HB_UNICODE_GENERAL_CATEGORY_ENCLOSING_MARK:
        case HB_UNICODE_GENERAL_CATEGORY_NON_SPACING_MARK: {
                const bool is_variation_selector = (character >= 0xFE00 && character <= 0xFE0F) ||
                                                   (character >= 0xE0100 && character <= 0xE01EF);
                return is_variation_selector || font_has_character(font, character);
            }
        default:
            return false;
    }
}

static bool shape_segment(lv_typesetting_shape_state_t * ts, const lv_typesetting_part_t * part,
                          const segment_t * segment)
{
    hb_buffer_t * buffer = lv_typesetting_engine_hb_get_state()->buffer;
    hb_buffer_clear_contents(buffer);
    /*Give the whole text because the characters around the segment can affect it*/
    const int segment_len = (int)(segment->end - segment->start);
#if LV_TXT_ENC == LV_TXT_ENC_ASCII
    hb_buffer_add_latin1(buffer, (const uint8_t *)part->text, (int)part->text_end, segment->start, segment_len);
#else
    hb_buffer_add_utf8(buffer, part->text, (int)part->text_end, segment->start, segment_len);
#endif
    hb_buffer_set_direction(buffer, part->is_rtl ? HB_DIRECTION_RTL : HB_DIRECTION_LTR);
    hb_buffer_set_script(buffer, segment->script);

    hb_feature_t features[FEATURE_CNT_MAX];
    uint32_t feature_cnt = 0;
    const bool has_kerning = part->font->kerning != LV_FONT_KERNING_NONE;
    if(!has_kerning) hb_feature_from_string("-kern", -1, &features[feature_cnt++]);
    if(part->letter_space != 0) {
        /*The characters of a ligature couldn't be moved away from each other*/
        hb_feature_from_string("-liga", -1, &features[feature_cnt++]);
        hb_feature_from_string("-clig", -1, &features[feature_cnt++]);
    }

    hb_shape(lv_typesetting_engine_hb_get_font(segment->font), buffer, features, feature_cnt);
    if(!hb_buffer_allocation_successful(buffer)) {
        /*Get rid of the error for the next time*/
        hb_buffer_reset(buffer);
        return false;
    }

    unsigned int glyph_cnt;
    const hb_glyph_info_t * infos = hb_buffer_get_glyph_infos(buffer, &glyph_cnt);
    const hb_glyph_position_t * positions = hb_buffer_get_glyph_positions(buffer, NULL);

    uint32_t i;
    for(i = 0; i < glyph_cnt; i++) {
        const uint32_t glyph_index = part->is_rtl ? glyph_cnt - i - 1 : i;
        const hb_glyph_position_t * position = &positions[glyph_index];

        lv_typesetting_glyph_t * glyph = lv_typesetting_add_glyph(ts);
        if(glyph == NULL) return false;

        glyph->font = segment->font;
        glyph->glyph_id = infos[glyph_index].codepoint;
        glyph->text_index = infos[glyph_index].cluster;
        /*Because of `LV_HB_SCALE_SHIFT` HarfBuzz uses 1/64 pixels too*/
        glyph->x_64 = position->x_offset;
        glyph->y_64 = -position->y_offset;
        glyph->adv_w_64 = position->x_advance;

        /*Without a TTF file the glyphs are still characters*/
        if(segment->font->typeset_data == NULL) {
            uint32_t character_right = has_kerning ? get_character_right(part, segment, infos, glyph_cnt, glyph_index) : 0;
            set_character_glyph(glyph, segment->font, infos[glyph_index].codepoint, character_right);
        }
    }

    return true;
}

/**
 * Add placeholders for the characters which are not in any font
 */
static bool add_missing_characters(lv_typesetting_shape_state_t * ts, const lv_typesetting_part_t * part,
                                   const segment_t * segment)
{
    uint32_t i = segment->start;
    while(i < segment->end) {
        lv_typesetting_glyph_t * glyph = lv_typesetting_add_glyph(ts);
        if(glyph == NULL) return false;

        lv_memzero(glyph, sizeof(lv_typesetting_glyph_t));
        glyph->text_index = i;
        glyph->glyph_id = LV_FONT_GLYPH_ID_NONE;

        const uint32_t i_prev = i;
        const uint32_t character = lv_text_encoded_next(part->text, &i);
        if(i == i_prev) i = segment->end;

        if(lv_text_is_marker(character)) {
            glyph->font = part->font;
        }
        else {
            lv_font_character_glyph_t character_glyph;
            lv_font_get_character_glyph_internal(part->font, &character_glyph, character, 0);
            glyph->font = character_glyph.resolved_font;
            glyph->glyph_id = character_glyph.glyph_id;
            glyph->adv_w_64 = lv_typesetting_px_to_64(character_glyph.adv_w);
        }
    }

    return true;
}

/**
 * Replace the character with the ID of its glyph and add the kerning
 */
static void set_character_glyph(lv_typesetting_glyph_t * glyph, const lv_font_t * font, uint32_t character,
                                uint32_t character_right)
{
    lv_font_character_glyph_t out;
    lv_memzero(&out, sizeof(out));
    glyph->glyph_id = font->get_character_glyph(font, &out, character, 0) ? out.glyph_id : LV_FONT_GLYPH_ID_NONE;

    /*HarfBuzz already set the width, for example the marks have no width*/
    if(glyph->adv_w_64 == 0 || character_right == 0) return;

    const int32_t adv_w = out.adv_w;
    if(font->get_character_glyph(font, &out, character, character_right)) {
        glyph->glyph_id = out.glyph_id;
        glyph->adv_w_64 += lv_typesetting_px_to_64(out.adv_w - adv_w);
    }
}

/**
 * Get the character on the right side of a glyph, which is needed for the kerning
 */
static uint32_t get_character_right(const lv_typesetting_part_t * part, const segment_t * segment,
                                    const hb_glyph_info_t * infos,
                                    uint32_t info_cnt, uint32_t i)
{
    if(i + 1 < info_cnt) return infos[i + 1].codepoint;

    if(part->is_rtl) {
        uint32_t prev = segment->start;
        return prev > 0 ? lv_text_encoded_prev(part->text, &prev) : 0;
    }

    const uint32_t kerning_end = part->is_line_end ? part->start + part->len : part->text_end;
    return segment->end < kerning_end ? lv_text_encoded_next(&part->text[segment->end], NULL) : 0;
}

#endif /*LV_USE_TYPESETTING == LV_TYPESETTING_HARFBUZZ*/
