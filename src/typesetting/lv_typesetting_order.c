/**
 * @file lv_typesetting_order.c
 * Puts the runs of a line in visual order and sets the final position of the glyphs.
 */

/*********************
 *      INCLUDES
 *********************/

#include "lv_typesetting_private.h"
#include "../misc/lv_bidi_private.h"

/*********************
 *      DEFINES
 *********************/

/**********************
 *      TYPEDEFS
 **********************/

/**********************
 *  STATIC PROTOTYPES
 **********************/

static void place_run(lv_typesetting_shape_state_t * ts, lv_typesetting_run_t * run, int32_t x_64);
#if LV_TYPESETTING_HAS_BIDI
static bool place_runs_bidi(lv_typesetting_shape_state_t * ts, uint32_t line_start, uint32_t line_end,
                            int32_t hanging_width_64);
static void mirror_run(lv_typesetting_shape_state_t * ts, uint32_t run_index);
#endif

/**********************
 *  STATIC VARIABLES
 **********************/

/**********************
 *      MACROS
 **********************/

/**********************
 *   GLOBAL FUNCTIONS
 **********************/

void lv_typesetting_place_runs(lv_typesetting_shape_state_t * ts, uint32_t line_start, uint32_t line_end,
                               int32_t hanging_width_64)
{
    LV_ASSERT(ts != NULL);

#if LV_TYPESETTING_HAS_BIDI
    if(ts->bidi && place_runs_bidi(ts, line_start, line_end, hanging_width_64)) return;
#else
    LV_UNUSED(line_start);
    LV_UNUSED(line_end);
    LV_UNUSED(hanging_width_64);
#endif

    int32_t x_64 = 0;
    uint32_t i;
    for(i = 0; i < ts->run_cnt; i++) {
        place_run(ts, &ts->runs[i], x_64);
        x_64 += ts->runs[i].width_64;
    }
}

/**********************
 *   STATIC FUNCTIONS
 **********************/

/**
 * Set the final position of the glyphs in a run
 */
static void place_run(lv_typesetting_shape_state_t * ts, lv_typesetting_run_t * run, int32_t x_64)
{
    run->x_64 = x_64;
    run->is_placed = 1;

    lv_typesetting_glyph_t * glyph = &ts->glyphs[run->glyph_start];
    const lv_typesetting_glyph_t * last = glyph + run->glyph_cnt;
    for(; glyph < last; glyph++) {
        glyph->x_64 += x_64;
        x_64 += lv_typesetting_get_glyph_width_64(ts, glyph);
    }
}

#if LV_TYPESETTING_HAS_BIDI
/**
 * Put the runs of a line in visual order
 * @return true: ready; false: the line is too long or there is not enough memory
 */
static bool place_runs_bidi(lv_typesetting_shape_state_t * ts, uint32_t line_start, uint32_t line_end,
                            int32_t hanging_width_64)
{
    if(ts->run_cnt == 0) return true;

    const char * line_text = &ts->text[line_start];
    uint32_t line_len = line_end - line_start;
    uint32_t i;

    /*The runs have only the visible text. Leave out the recolor commands, else e.g. the "ff" of "#ff0000 "
     *would be a left to right text in the line.*/
    char * visible_text = NULL;
    if(ts->attributes.flags & LV_TEXT_FLAG_RECOLOR) {
        visible_text = lv_malloc(line_len + 1);
        if(visible_text == NULL) return false;
        line_len = 0;
        for(i = 0; i < ts->run_cnt; i++) {
            lv_memcpy(&visible_text[line_len], &ts->text[ts->runs[i].text_start], ts->runs[i].text_len);
            line_len += ts->runs[i].text_len;
        }
        visible_text[line_len] = '\0';
        line_text = visible_text;
    }

    while(line_len > 0 && (line_text[line_len - 1] == '\n' || line_text[line_len - 1] == '\r')) line_len--;

    /*Get where the runs start in characters*/
    uint32_t char_cnt = 0;
    uint32_t run_index = 0;
    uint32_t run_start = 0;
    i = 0;
    while(i < line_len) {
        if(run_index < ts->run_cnt && run_start == i) {
            ts->runs[run_index].char_start = char_cnt;
            run_start += ts->runs[run_index].text_len;
            run_index++;
        }
        /*`lv_bidi_process_paragraph()` stops at the first invalid character too*/
        if(lv_text_encoded_next(line_text, &i) == 0) break;
        char_cnt++;
    }
    /*The order won't have these runs, they are placed at the end*/
    for(; run_index < ts->run_cnt; run_index++) ts->runs[run_index].char_start = UINT32_MAX;

    uint16_t * order = char_cnt <= LV_BIDI_POS_MAX ? lv_malloc(char_cnt * sizeof(uint16_t)) : NULL;
    if(order == NULL) {
        lv_free(visible_text);
        return false;
    }
    lv_memset(order, 0xff, char_cnt * sizeof(uint16_t));
    lv_bidi_process_paragraph(line_text, NULL, line_len, ts->attributes.base_dir, order, (uint16_t)char_cnt);
    lv_free(visible_text);

    const bool base_is_rtl = ts->attributes.base_dir == LV_BASE_DIR_RTL;
    int32_t x_64 = base_is_rtl ? -hanging_width_64 : 0;
    for(i = 0; i < char_cnt; i++) {
        /*Find the last run which starts at or before the character*/
        uint32_t char_index = LV_BIDI_GET_POS(order[i]);
        uint32_t min = 0;
        uint32_t max = ts->run_cnt - 1;
        while(min < max) {
            uint32_t mid = (min + max + 1) / 2;
            if(ts->runs[mid].char_start <= char_index) min = mid;
            else max = mid - 1;
        }

        if(ts->runs[min].is_placed) continue;

        if(ts->runs[min].is_neutral && LV_BIDI_IS_RTL_POS(order[i])) mirror_run(ts, min);
        place_run(ts, &ts->runs[min], x_64);
        x_64 += ts->runs[min].width_64;
    }
    lv_free(order);

    /*Characters can be missing from the order if the text is not valid*/
    for(i = 0; i < ts->run_cnt; i++) {
        if(ts->runs[i].is_placed) continue;
        place_run(ts, &ts->runs[i], x_64);
        x_64 += ts->runs[i].width_64;
    }

    return true;
}

/**
 * Shape a neutral character again as it turned out to be right to left
 */
static void mirror_run(lv_typesetting_shape_state_t * ts, uint32_t run_index)
{
    ts->runs[run_index].is_rtl = 1;
    const lv_typesetting_run_t run_ori = ts->runs[run_index];

    uint32_t character = lv_text_encoded_next(&ts->text[run_ori.text_start], NULL);
    if(lv_bidi_get_mirrored(character) == character) return;

    const uint32_t glyph_cnt = ts->glyph_cnt;
    const uint32_t run_cnt = ts->run_cnt;
    if(lv_typesetting_add_run(ts, run_ori.text_start, run_ori.text_start + run_ori.text_len, LV_BASE_DIR_RTL,
                              false)) {
        /*The line was broken with the original width, so keep that*/
        const lv_typesetting_run_t * run_new = &ts->runs[ts->run_cnt - 1];
        if(run_new->glyph_cnt == 1 && run_ori.glyph_cnt == 1) {
            lv_typesetting_glyph_t * glyph = &ts->glyphs[run_ori.glyph_start];
            const int32_t adv_w_64 = glyph->adv_w_64;
            *glyph = ts->glyphs[run_new->glyph_start];
            glyph->adv_w_64 = adv_w_64;
        }
    }

    /*Drop the new run, it was needed only to get its glyph*/
    ts->glyph_cnt = glyph_cnt;
    ts->run_cnt = run_cnt;
}
#endif /*LV_TYPESETTING_HAS_BIDI*/
