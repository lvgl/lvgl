/**
 * @file lv_typesetting.c
 * Breaks a text into lines.
 * The selected engine only shapes parts of text.
 */

/*********************
 *      INCLUDES
 *********************/

#include "lv_typesetting_private.h"
#include "../misc/lv_bidi_private.h"

/*********************
 *      DEFINES
 *********************/

#define GLYPH_CAPACITY_MIN  8
#define GLYPH_CAPACITY_FIRST_MAX  128
#define RUN_CAPACITY_MIN    8

/**********************
 *      TYPEDEFS
 **********************/

/** The end of the current line, to be able to drop what was added after it*/
typedef struct {
    uint32_t glyph_cnt;             /**< Number of glyphs in the line*/
    uint32_t run_cnt;               /**< Number of runs in the line*/
    lv_text_cmd_state_t cmd_state;  /**< State of the recolor command at the end of the line*/
} line_mark_t;

typedef enum {
    ADD_OK,                         /**< The text is added to the line*/
    ADD_NEEDS_BIDI,                 /**< Found a right to left character, so start the line again with bidi*/
    ADD_NO_MEMORY,                  /**< Out of memory*/
} add_result_t;

/**********************
 *  STATIC PROTOTYPES
 **********************/

static add_result_t lay_out_line(lv_typesetting_shape_state_t * ts, uint32_t start, lv_typesetting_line_t * line);
static bool is_followed_by_punctuation(const char * text, uint32_t word_end, uint32_t text_end);
static add_result_t add_text(lv_typesetting_shape_state_t * ts, uint32_t start, uint32_t end, int32_t * width_64);
static void join_runs_before(lv_typesetting_shape_state_t * ts, uint32_t run_index);
static uint32_t get_first_glyph_capacity(const lv_typesetting_shape_state_t * ts);
static bool shape_line_end(lv_typesetting_shape_state_t * ts);
static line_mark_t get_mark(const lv_typesetting_shape_state_t * ts);
static void go_back_to_mark(lv_typesetting_shape_state_t * ts, const line_mark_t * mark);
static int32_t get_glyphs_width_64(const lv_typesetting_shape_state_t * ts, uint32_t glyph_start);

/**********************
 *  STATIC VARIABLES
 **********************/

/**********************
 *      MACROS
 **********************/

#define IS_NEW_LINE(c)  ((c) == '\n' || (c) == '\r')

/**********************
 *   GLOBAL FUNCTIONS
 **********************/

void lv_typesetting_attributes_init(lv_typesetting_attributes_t * attributes)
{
    LV_CHECK_ARG(attributes != NULL, return);

    lv_memzero(attributes, sizeof(lv_typesetting_attributes_t));
    attributes->max_width = LV_COORD_MAX;
    attributes->text_length = LV_TEXT_LEN_MAX;
    attributes->align = LV_TEXT_ALIGN_AUTO;
    attributes->base_dir = LV_BASE_DIR_AUTO;
}

void lv_typesetting_shape_begin(lv_typesetting_shape_state_t * ts, const char * text, const lv_font_t * font,
                                const lv_typesetting_attributes_t * attributes)
{
    LV_CHECK_ARG(ts != NULL, return);
    lv_memzero(ts, sizeof(lv_typesetting_shape_state_t));
    ts->finished = 1; /*If there is an arg error, consider it finished*/
    LV_CHECK_ARG(text != NULL, return);
    LV_CHECK_ARG(font != NULL, return);
    LV_CHECK_ARG(attributes != NULL, return);

    ts->finished = 0;
    ts->text = text;
    ts->font = font;
    ts->attributes = *attributes;
    ts->cmd_state = LV_TEXT_CMD_STATE_WAIT;
    if(attributes->text_length == LV_TEXT_LEN_MAX) ts->text_end = (uint32_t)lv_strlen(text);
    else ts->text_end = (uint32_t)lv_strnlen(text, attributes->text_length);

    if(attributes->flags & (LV_TEXT_FLAG_EXPAND | LV_TEXT_FLAG_FIT)) ts->attributes.max_width = INT32_MAX;

#if LV_TYPESETTING_HAS_BIDI
    if(ts->attributes.base_dir != LV_BASE_DIR_LTR && ts->attributes.base_dir != LV_BASE_DIR_RTL) {
        ts->attributes.base_dir = lv_bidi_detect_base_dir_n(text, ts->text_end,
                                                            ts->attributes.flags & LV_TEXT_FLAG_RECOLOR);
    }
#else
    ts->attributes.base_dir = LV_BASE_DIR_LTR;
#endif
}

void lv_typesetting_shape_go_to(lv_typesetting_shape_state_t * ts, uint32_t text_index)
{
    LV_CHECK_ARG(ts != NULL, return);
    LV_CHECK_ARG(text_index <= ts->text_end, return);
    if(ts->text == NULL) return;

    lv_text_cmd_state_t cmd_state = LV_TEXT_CMD_STATE_WAIT;
    if(ts->attributes.flags & LV_TEXT_FLAG_RECOLOR) {
        uint32_t i = 0;
        while(i < text_index) lv_text_is_cmd(&cmd_state, lv_text_encoded_next(ts->text, &i));
    }

    ts->cmd_state = cmd_state;
    ts->pos = text_index;
    ts->finished = 0;
}

bool lv_typesetting_shape_line(lv_typesetting_shape_state_t * ts, lv_typesetting_line_t * line)
{
    LV_CHECK_ARG(ts != NULL, return false);
    LV_CHECK_ARG(line != NULL, return false);

    lv_memzero(line, sizeof(lv_typesetting_line_t));
    if(ts->finished) return false;

    uint32_t start = ts->pos;
    uint8_t cmd_state = ts->cmd_state;

    /*A text without right to left characters is the most common, and it is simpler to lay out.
     *If there is one in the line start the line again.*/
    ts->bidi = ts->attributes.base_dir == LV_BASE_DIR_RTL;
    add_result_t res = lay_out_line(ts, start, line);
    if(res == ADD_NEEDS_BIDI) {
        ts->bidi = 1;
        ts->cmd_state = cmd_state;
        res = lay_out_line(ts, start, line);
    }

    if(res != ADD_OK) {
        LV_LOG_WARN("Not enough memory to lay out the text");
        ts->finished = 1;
        return false;
    }

    /*There is one more line if the text ends with a new line*/
    if(ts->pos >= ts->text_end) {
        ts->finished = ts->pos == start || !IS_NEW_LINE(ts->text[ts->pos - 1]);
    }

    return true;
}

void lv_typesetting_shape_end(lv_typesetting_shape_state_t * ts)
{
    LV_CHECK_ARG(ts != NULL, return);

    lv_free(ts->glyphs);
    lv_free(ts->runs);
    lv_memzero(ts, sizeof(lv_typesetting_shape_state_t));
    ts->finished = 1;
}

lv_typesetting_glyph_t * lv_typesetting_add_glyph(lv_typesetting_shape_state_t * ts)
{
    LV_ASSERT(ts != NULL);

    if(ts->glyph_cnt == ts->glyph_capacity) {
        uint32_t capacity = ts->glyph_capacity ? ts->glyph_capacity * 2 : get_first_glyph_capacity(ts);
        lv_typesetting_glyph_t * glyphs = lv_realloc(ts->glyphs, capacity * sizeof(lv_typesetting_glyph_t));
        if(glyphs == NULL) return NULL;
        ts->glyphs = glyphs;
        ts->glyph_capacity = capacity;
    }

    return &ts->glyphs[ts->glyph_cnt++];
}

void lv_typesetting_reverse_glyphs(lv_typesetting_shape_state_t * ts, uint32_t glyph_start)
{
    LV_ASSERT(ts != NULL);

    uint32_t left = glyph_start;
    uint32_t right = ts->glyph_cnt;
    while(left + 1 < right) {
        right--;
        lv_typesetting_glyph_t tmp = ts->glyphs[left];
        ts->glyphs[left] = ts->glyphs[right];
        ts->glyphs[right] = tmp;
        left++;
    }
}

bool lv_typesetting_add_run(lv_typesetting_shape_state_t * ts, uint32_t start, uint32_t end, lv_base_dir_t dir,
                            bool is_line_end)
{
    LV_ASSERT(ts != NULL);

    if(ts->run_cnt == ts->run_capacity) {
        uint32_t capacity = LV_MAX(ts->run_capacity * 2, RUN_CAPACITY_MIN);
        lv_typesetting_run_t * runs = lv_realloc(ts->runs, capacity * sizeof(lv_typesetting_run_t));
        if(runs == NULL) return false;
        ts->runs = runs;
        ts->run_capacity = capacity;
    }

    lv_typesetting_part_t part;
    part.font = ts->font;
    part.text = ts->text;
    part.text_end = ts->text_end;
    part.start = start;
    part.len = end - start;
    part.letter_space = ts->attributes.letter_space;
    part.is_rtl = dir == LV_BASE_DIR_RTL;
    part.is_line_end = is_line_end;

    const uint32_t glyph_start = ts->glyph_cnt;
    if(lv_typesetting_engine_shape_part(ts, &part) != LV_RESULT_OK) return false;

    lv_typesetting_run_t * run = &ts->runs[ts->run_cnt++];
    run->text_start = start;
    run->text_len = end - start;
    run->char_start = 0;
    run->glyph_start = glyph_start;
    run->glyph_cnt = ts->glyph_cnt - glyph_start;
    run->x_64 = 0;
    run->width_64 = get_glyphs_width_64(ts, glyph_start);
    run->is_rtl = part.is_rtl;
    run->is_neutral = dir == LV_BASE_DIR_NEUTRAL;
    run->is_placed = 0;

    return true;
}

/**********************
 *   STATIC FUNCTIONS
 **********************/

static line_mark_t get_mark(const lv_typesetting_shape_state_t * ts)
{
    line_mark_t mark = {ts->glyph_cnt, ts->run_cnt, (lv_text_cmd_state_t)ts->cmd_state};
    return mark;
}

static void go_back_to_mark(lv_typesetting_shape_state_t * ts, const line_mark_t * mark)
{
    ts->glyph_cnt = mark->glyph_cnt;
    ts->run_cnt = mark->run_cnt;
    ts->cmd_state = mark->cmd_state;
}

/**
 * Estimate how many glyphs a line has, so that the glyphs rarely have to be reallocated.
 */
static uint32_t get_first_glyph_capacity(const lv_typesetting_shape_state_t * ts)
{
    uint32_t capacity = LV_MIN(ts->text_end - ts->pos, GLYPH_CAPACITY_FIRST_MAX);

    /*With most fonts a character is wider than the 40% of the line height on average*/
    const int32_t max_width = ts->attributes.max_width;
    if(ts->font->line_height > 0 && max_width > 0 && max_width < LV_COORD_MAX) {
        const uint32_t fitting_cnt = (uint32_t)(max_width / ts->font->line_height) * 5 / 2;
        capacity = LV_MIN(capacity, fitting_cnt);
    }

    return LV_MAX(capacity, GLYPH_CAPACITY_MIN);
}

/**
 * Lay out the line starting at `start` and set `ts->pos` to the start of the next one
 */
static add_result_t lay_out_line(lv_typesetting_shape_state_t * ts, uint32_t start, lv_typesetting_line_t * line)
{
    const char * text = ts->text;
    const uint32_t end = ts->text_end;
    const int32_t letter_space_64 = lv_typesetting_px_to_64(ts->attributes.letter_space);
    const bool recolor = ts->attributes.flags & LV_TEXT_FLAG_RECOLOR;

    uint32_t pos = start;
    int32_t remaining_64 = lv_typesetting_px_to_64(ts->attributes.max_width);
    int32_t hanging_width_64 = 0;   /*White space at the end can hang out of the line*/
    int32_t width_64 = 0;
    bool explicit_new_line = false;
    add_result_t res;

    ts->glyph_cnt = 0;
    ts->run_cnt = 0;

    while(pos < end) {
        if(IS_NEW_LINE(text[pos])) {
            if(pos == start && text[pos] == '\r' && pos + 1 < end && text[pos + 1] == '\n') pos++;
            pos++;
            explicit_new_line = true;
            break;
        }

        /*`remaining_64` can be negative because the last letter space can hang out too*/
        if(pos != start && remaining_64 >= 0 && remaining_64 <= hanging_width_64) break;

        const line_mark_t mark = get_mark(ts);
        uint32_t part_end = lv_typesetting_get_next_break(text, pos, end, recolor, mark.cmd_state);
        int32_t part_width_64;
        res = add_text(ts, pos, part_end, &part_width_64);
        if(res != ADD_OK) return res;

        /*A space counts only if something follows it in the same line*/
        if(text[part_end - 1] == ' ') {
            hanging_width_64 += part_width_64;
            pos = part_end;
            join_runs_before(ts, mark.run_cnt);
            continue;
        }

        bool is_cut = false;
        while(part_width_64 - letter_space_64 > remaining_64 - hanging_width_64) {
            uint32_t cut = lv_typesetting_cut_word(ts, mark.run_cnt, remaining_64 - hanging_width_64, pos == start);
            go_back_to_mark(ts, &mark);
            is_cut = true;
            if(cut >= part_end) cut = pos; /*Can't happen, but never loop forever*/

            /*Add at least one character to each line*/
            bool is_forced = cut <= pos;
            if(is_forced) {
                if(pos != start) break;
                cut = lv_typesetting_get_next_break(text, pos, end, recolor, mark.cmd_state);
                lv_text_cmd_state_t cmd_state = mark.cmd_state;
                uint32_t i = pos;
                uint32_t next = pos;
                while(recolor && next < cut && lv_text_is_cmd(&cmd_state, lv_text_encoded_next(text, &next))) i = next;
                cut = LV_MIN(cut, lv_typesetting_get_next_cursor_pos(text, i));
            }

            res = add_text(ts, pos, cut, &part_width_64);
            if(res != ADD_OK) return res;
            part_end = cut;
            if(is_forced) break;
        }

        if(is_cut && ts->run_cnt == mark.run_cnt) break;

        /*Move the word to the next line together with the punctuation after it*/
        const bool can_move = pos != start && !(ts->attributes.flags & LV_TEXT_FLAG_BREAK_ALL);
        if(!is_cut && can_move && is_followed_by_punctuation(text, part_end, end)) {
            const line_mark_t word_mark = get_mark(ts);
            int32_t punctuation_width_64;
            res = add_text(ts, part_end, part_end + 1, &punctuation_width_64);
            if(res != ADD_OK) return res;

            if(part_width_64 + punctuation_width_64 - letter_space_64 > remaining_64 - hanging_width_64) {
                go_back_to_mark(ts, &mark);
                break;
            }
            go_back_to_mark(ts, &word_mark);
        }

        width_64 += hanging_width_64 + part_width_64;
        remaining_64 -= hanging_width_64 + part_width_64;
        hanging_width_64 = 0;
        pos = part_end;
        join_runs_before(ts, mark.run_cnt);
        if(is_cut) break;
    }

    /*Skip the spaces where the line was broken*/
    if(!explicit_new_line && pos < end && text[pos] == ' ') {
        uint32_t spaces_end = pos;
        while(spaces_end < end && text[spaces_end] == ' ') spaces_end++;

        int32_t spaces_width_64;
        res = add_text(ts, pos, spaces_end, &spaces_width_64);
        if(res != ADD_OK) return res;
        hanging_width_64 += spaces_width_64;
        pos = spaces_end;
    }
    else if(!explicit_new_line && pos < end) {
        if(!shape_line_end(ts)) return ADD_NO_MEMORY;
    }

    lv_typesetting_place_runs(ts, start, pos, hanging_width_64);

    line->text_start = start;
    line->text_len = pos - start;
    /*There is no letter space after the last character*/
    line->width = width_64 > 0 ? lv_typesetting_64_to_px_ceil(width_64 - letter_space_64) : 0;
    line->glyphs = ts->glyphs;
    line->glyph_cnt = ts->glyph_cnt;
    ts->pos = pos;

    return ADD_OK;
}

/**
 * Tell whether there is a break character other than a space right after a word
 */
static bool is_followed_by_punctuation(const char * text, uint32_t word_end, uint32_t text_end)
{
    if(word_end >= text_end || text[word_end] == ' ' || !lv_text_is_break_char((uint8_t)text[word_end])) return false;

    uint32_t last = word_end;
    uint32_t character = lv_text_encoded_prev(text, &last);
    return !lv_text_is_break_char(character) && !lv_text_is_a_word(character);
}

/**
 * Add the visible characters of a text to the line. Split it where the direction changes.
 */
static add_result_t add_text(lv_typesetting_shape_state_t * ts, uint32_t start, uint32_t end, int32_t * width_64)
{
    const bool recolor = ts->attributes.flags & LV_TEXT_FLAG_RECOLOR;
    uint32_t run_index = ts->run_cnt;
    lv_text_cmd_state_t cmd_state = (lv_text_cmd_state_t)ts->cmd_state;
    lv_base_dir_t run_dir = LV_BASE_DIR_LTR;
    uint32_t run_start = start;
    uint32_t i = start;

    while(i < end) {
        /*In most texts there is nothing to do with the ASCII characters*/
        if(!recolor && !ts->bidi) {
            while(i < end && (uint8_t)ts->text[i] < 0x80) i++;
            if(i >= end) break;
        }

        uint32_t next = i;
        uint32_t character = lv_text_encoded_next(ts->text, &next);
        if(next == i || next > end) next = end;

        bool is_hidden = recolor && lv_text_is_cmd(&cmd_state, character);
        lv_base_dir_t dir = run_dir;
#if LV_TYPESETTING_HAS_BIDI
        if(ts->bidi) dir = lv_bidi_get_letter_dir(character);
        else if(character >= 0x0590 && lv_bidi_get_letter_dir(character) == LV_BASE_DIR_RTL) {
            return ADD_NEEDS_BIDI;
        }
#endif

        if(run_start < i && (is_hidden || dir != run_dir || dir == LV_BASE_DIR_NEUTRAL)) {
            if(!lv_typesetting_add_run(ts, run_start, i, run_dir, false)) return ADD_NO_MEMORY;
            run_start = i;
        }

        if(is_hidden) run_start = next;
        run_dir = dir;
        i = next;
    }

    if(run_start < end && !lv_typesetting_add_run(ts, run_start, end, run_dir, false)) return ADD_NO_MEMORY;

    ts->cmd_state = cmd_state;
    *width_64 = 0;
    for(; run_index < ts->run_cnt; run_index++) *width_64 += ts->runs[run_index].width_64;

    return ADD_OK;
}

/**
 * Once a part is accepted, join the two runs before it. So there are only a few runs in a line with one
 * direction, and the last one is still separate for `shape_line_end()`.
 * @param run_index    index of the first run of the accepted part
 */
static void join_runs_before(lv_typesetting_shape_state_t * ts, uint32_t run_index)
{
    if(ts->bidi || run_index < 2 || run_index >= ts->run_cnt) return;

    lv_typesetting_run_t * run = &ts->runs[run_index - 1];
    lv_typesetting_run_t * run_prev = run - 1;

    /*There can be a hidden recolor command between them*/
    if(run_prev->text_start + run_prev->text_len != run->text_start) return;

    run_prev->text_len += run->text_len;
    run_prev->glyph_cnt += run->glyph_cnt;
    run_prev->width_64 += run->width_64;

    ts->run_cnt--;
    *run = run[1];
    uint32_t i;
    for(i = run_index; i < ts->run_cnt; i++) ts->runs[i] = ts->runs[i + 1];
}

/**
 * Shape the last run of a line again, as it was kerned with a character which got into the next line.
 * The width of the line is not updated, because LVGL has always measured and aligned the lines
 * with this kerning.
 */
static bool shape_line_end(lv_typesetting_shape_state_t * ts)
{
    if(ts->run_cnt == 0) return true;

    /*The kerning of right to left characters depends only on the characters before them*/
    const lv_typesetting_run_t run = ts->runs[ts->run_cnt - 1];
    if(run.is_rtl) return true;

    ts->run_cnt--;
    ts->glyph_cnt = run.glyph_start;
    return lv_typesetting_add_run(ts, run.text_start, run.text_start + run.text_len,
                                  run.is_neutral ? LV_BASE_DIR_NEUTRAL : LV_BASE_DIR_LTR, true);
}

static int32_t get_glyphs_width_64(const lv_typesetting_shape_state_t * ts, uint32_t glyph_start)
{
    int32_t width_64 = 0;
    uint32_t i;
    for(i = glyph_start; i < ts->glyph_cnt; i++) width_64 += lv_typesetting_get_glyph_width_64(ts, &ts->glyphs[i]);

    return width_64;
}

