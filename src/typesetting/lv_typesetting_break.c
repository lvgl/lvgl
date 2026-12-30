/**
 * @file lv_typesetting_break.c
 * Tells where a text can be broken and where a cursor can stop in it.
 */

/*********************
 *      INCLUDES
 *********************/

#include "lv_typesetting_private.h"
#include "../core/lv_global.h"

/*********************
 *      DEFINES
 *********************/

#define ZERO_WIDTH_SPACE        0x200B
#define ZERO_WIDTH_JOINER       0x200D
#define DEVANAGARI_VIRAMA       0x094D

#define break_chars LV_GLOBAL_DEFAULT()->typesetting_break_chars

/**********************
 *      TYPEDEFS
 **********************/

/** Unicode characters next to each other*/
typedef struct {
    uint32_t first;     /**< The first character of the range*/
    uint32_t last;      /**< The last character of the range. It belongs to the range too*/
} character_range_t;

/**********************
 *  STATIC PROTOTYPES
 **********************/

static uint32_t find_cut(const lv_typesetting_shape_state_t * ts, uint32_t run_start, int32_t max_width_64);
static bool is_in_ranges(uint32_t character, const character_range_t * ranges, uint32_t range_cnt);
static bool can_break_between(uint32_t character, uint32_t character_next);
static bool is_conjunct(const char * text, uint32_t consonant_pos);

/**********************
 *  STATIC VARIABLES
 **********************/

/*A line can be broken between almost any two Chinese or Japanese characters, but there are exceptions:
 *e.g. a full stop can't be the first in a line, and an opening bracket can't be the last.
 *LineBreak.txt is a data file of the Unicode standard (https://www.unicode.org/Public/17.0.0/ucd/LineBreak.txt).
 *It gives a line breaking class to each character, these tables are collected from that.*/

/*Can't be the first in a line: closing brackets, full stops, small kana, etc.
 *CL, EX and NS classes of the CJK blocks in LineBreak.txt of Unicode 17.0*/
static const character_range_t cjk_no_line_start[] = {
    {0x3001, 0x3002}, {0x3005, 0x3005}, {0x3009, 0x3009}, {0x300B, 0x300B}, {0x300D, 0x300D}, {0x300F, 0x300F},
    {0x3011, 0x3011}, {0x3015, 0x3015}, {0x3017, 0x3017}, {0x3019, 0x3019}, {0x301B, 0x301C}, {0x301E, 0x301F},
    {0x303B, 0x303C}, {0x309B, 0x309E}, {0x30A0, 0x30A0}, {0x30FB, 0x30FB}, {0x30FD, 0x30FE}, {0xFF01, 0xFF01},
    {0xFF09, 0xFF09}, {0xFF0C, 0xFF0C}, {0xFF0E, 0xFF0E}, {0xFF1A, 0xFF1B}, {0xFF1F, 0xFF1F}, {0xFF3D, 0xFF3D},
    {0xFF5D, 0xFF5D}, {0xFF60, 0xFF61}, {0xFF63, 0xFF65}, {0xFF9E, 0xFF9F},
};

/*Can't be the last in a line: opening brackets and quotation marks.
 *OP class of the CJK blocks in LineBreak.txt of Unicode 17.0*/
static const character_range_t cjk_no_line_end[] = {
    {0x3008, 0x3008}, {0x300A, 0x300A}, {0x300C, 0x300C}, {0x300E, 0x300E}, {0x3010, 0x3010}, {0x3014, 0x3014},
    {0x3016, 0x3016}, {0x3018, 0x3018}, {0x301A, 0x301A}, {0x301D, 0x301D}, {0xFF08, 0xFF08}, {0xFF3B, 0xFF3B},
    {0xFF5B, 0xFF5B}, {0xFF5F, 0xFF5F}, {0xFF62, 0xFF62},
};

/*Characters which belong to the one before them, limited to the scripts LVGL supports*/
static const character_range_t extending[] = {
    {0x0300, 0x036F},   /*Combining diacritical marks*/
    {0x0591, 0x05BD}, {0x05BF, 0x05BF}, {0x05C1, 0x05C2}, {0x05C4, 0x05C5}, {0x05C7, 0x05C7},   /*Hebrew*/
    {0x0610, 0x061A}, {0x064B, 0x065F}, {0x0670, 0x0670}, {0x06D6, 0x06DC}, {0x06DF, 0x06E4},   /*Arabic*/
    {0x06E7, 0x06E8}, {0x06EA, 0x06ED},
    {0x0900, 0x0903}, {0x093A, 0x093C}, {0x093E, 0x094F}, {0x0951, 0x0957}, {0x0962, 0x0963},   /*Devanagari*/
    {0x0E31, 0x0E31}, {0x0E33, 0x0E3A}, {0x0E47, 0x0E4E},   /*Thai*/
    {0x200C, 0x200D},   /*Zero width (non-)joiner*/
    {0x3099, 0x309A},   /*Combining kana voiced sound marks*/
    {0xFE00, 0xFE0F},   /*Variation selectors*/
};

/**********************
 *      MACROS
 **********************/

#define IS_IN_RANGES(character, ranges)    is_in_ranges(character, ranges, sizeof(ranges) / sizeof((ranges)[0]))
#define IS_ASCII_BREAK_CHAR(character)     ((break_chars[(character) >> 5] >> ((character) & 0x1F)) & 1)

/**********************
 *   GLOBAL FUNCTIONS
 **********************/

void lv_typesetting_break_init(void)
{
    lv_memzero(break_chars, sizeof(break_chars));

    const char * c;
    for(c = LV_TXT_BREAK_CHARS; *c != '\0'; c++) {
        const uint8_t character = (uint8_t) * c;
        if(character < 0x80) break_chars[character >> 5] |= 1U << (character & 0x1F);
    }
}

uint32_t lv_typesetting_get_next_break(const char * text, uint32_t start, uint32_t end, bool recolor,
                                       lv_text_cmd_state_t cmd_state)
{
    LV_ASSERT(text != NULL);

    uint32_t i = start;
    bool has_visible = false;

    while(i < end) {
        /*This runs for each character of the text, so avoid decoding the ASCII ones*/
        uint32_t character_end = i + 1;
        uint32_t character = (uint8_t)text[i];
        const bool is_ascii = character < 0x80;
        if(!is_ascii) {
            character_end = i;
            character = lv_text_encoded_next(text, &character_end);
        }

        if(recolor && lv_text_is_cmd(&cmd_state, character)) {
            i = character_end;
            continue;
        }

        /*A word never contains a new line and a break character is always alone*/
        if(character == '\n' || character == '\r') break;
        if(is_ascii ? IS_ASCII_BREAK_CHAR(character) : lv_text_is_break_char(character)) {
            if(!has_visible) i = character_end;
            break;
        }

        has_visible = true;
        i = character_end;

        /*The characters which allow a break are above 0x0800, in UTF-8 their first byte is at least 0xE0*/
        if(i < end && (character >= 0x0800 || (uint8_t)text[i] >= 0xE0)) {
            if(can_break_between(character, lv_text_encoded_next(&text[i], NULL))) break;
        }
    }

    return LV_MIN(i, end);
}

uint32_t lv_typesetting_get_unit_start(const char * text, uint32_t text_index)
{
    LV_ASSERT(text != NULL);

    while(text_index > 0) {
        uint32_t character = lv_text_encoded_next(&text[text_index], NULL);
        /*Latin characters are the most common*/
        if(character < 0x0300) break;
        if(!IS_IN_RANGES(character, extending) && !is_conjunct(text, text_index)) break;

        uint32_t prev = text_index;
        uint32_t character_prev = lv_text_encoded_prev(text, &prev);
        if(character_prev <= ' ' || prev == text_index) break;
        text_index = prev;
    }

    return text_index;
}

uint32_t lv_typesetting_get_next_cursor_pos(const char * text, uint32_t text_index)
{
    LV_CHECK_ARG(text != NULL, return 0);

    if(text[text_index] == '\0') return text_index;

    uint32_t start = text_index;
    do {
        lv_text_encoded_next(text, &text_index);
    } while(text[text_index] != '\0' && lv_typesetting_get_unit_start(text, text_index) <= start);

    return text_index;
}

uint32_t lv_typesetting_get_prev_cursor_pos(const char * text, uint32_t text_index)
{
    LV_CHECK_ARG(text != NULL, return 0);

    if(text_index == 0) return 0;

    lv_text_encoded_prev(text, &text_index);
    return lv_typesetting_get_unit_start(text, text_index);
}

uint32_t lv_typesetting_cut_word(const lv_typesetting_shape_state_t * ts, uint32_t run_start, int32_t max_width_64,
                                 bool break_all)
{
    LV_ASSERT(ts != NULL);

    const uint32_t word_start = ts->runs[run_start].text_start;
    uint32_t cut = lv_typesetting_get_unit_start(ts->text, find_cut(ts, run_start, max_width_64));
    if(ts->attributes.flags & LV_TEXT_FLAG_BREAK_ALL) break_all = true;

    return break_all && cut > word_start ? cut : 0;
}

/**********************
 *   STATIC FUNCTIONS
 **********************/

/**
 * Find the first character which doesn't fit. The text must be wider than `max_width_64`.
 */
static uint32_t find_cut(const lv_typesetting_shape_state_t * ts, uint32_t run_start, int32_t max_width_64)
{
    const int32_t letter_space_64 = lv_typesetting_px_to_64(ts->attributes.letter_space);
    int32_t width_64 = 0;
    uint32_t i;
    for(i = run_start; i < ts->run_cnt; i++) {
        const lv_typesetting_run_t * run = &ts->runs[i];
        uint32_t j;
        for(j = 0; j < run->glyph_cnt; j++) {
            /*Follow the order of the text*/
            uint32_t glyph_index = run->is_rtl ? run->glyph_cnt - j - 1 : j;
            const lv_typesetting_glyph_t * glyph = &ts->glyphs[run->glyph_start + glyph_index];

            width_64 += lv_typesetting_get_glyph_width_64(ts, glyph);
            if(width_64 - letter_space_64 > max_width_64) return glyph->text_index;
        }
    }

    return 0;
}

static bool is_in_ranges(uint32_t character, const character_range_t * ranges, uint32_t range_cnt)
{
    uint32_t i;
    for(i = 0; i < range_cnt; i++) {
        if(character < ranges[i].first) return false;
        if(character <= ranges[i].last) return true;
    }

    return false;
}

static bool can_break_between(uint32_t character, uint32_t character_next)
{
    /*The most common characters are all below the ones which allow a break*/
    if(character < ZERO_WIDTH_SPACE && character_next < ZERO_WIDTH_SPACE) return false;
    if(character == ZERO_WIDTH_SPACE) return true;
    if(!lv_text_is_a_word(character) && !lv_text_is_a_word(character_next)) return false;

    return !IS_IN_RANGES(character, cjk_no_line_end) && !IS_IN_RANGES(character_next, cjk_no_line_start) &&
           !IS_IN_RANGES(character_next, extending);
}

/**
 * Tell whether a consonant is joined to the consonant before it with a virama.
 * In Devanagari (e.g. Hindi) every consonant has an "a" sound after it. The virama is a sign which removes
 * this sound, and joins the consonant with the next one: "ka" + virama + "ssa" is drawn as one shape, "kssa".
 */
static bool is_conjunct(const char * text, uint32_t consonant_pos)
{
    uint32_t character = lv_text_encoded_next(&text[consonant_pos], NULL);
    bool is_consonant = (character >= 0x0915 && character <= 0x0939) || (character >= 0x0958 && character <= 0x095F) ||
                        (character >= 0x0978 && character <= 0x097F);
    if(!is_consonant || consonant_pos == 0) return false;

    uint32_t prev = lv_text_encoded_prev(text, &consonant_pos);
    if(prev == ZERO_WIDTH_JOINER && consonant_pos > 0) prev = lv_text_encoded_prev(text, &consonant_pos);

    return prev == DEVANAGARI_VIRAMA;
}
