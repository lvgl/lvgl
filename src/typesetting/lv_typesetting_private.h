/**
 * @file lv_typesetting_private.h
 *
 */

#ifndef LV_TYPESETTING_PRIVATE_H
#define LV_TYPESETTING_PRIVATE_H

#ifdef __cplusplus
extern "C" {
#endif

/*********************
 *      INCLUDES
 *********************/

#include "../lvgl_public.h"
#include "../misc/lv_text_private.h"

/*********************
 *      DEFINES
 *********************/

/**********************
 *      TYPEDEFS
 **********************/

/** Glyphs next to each other in a line with the same direction. The runs are stored in the order of the text.
 * The fields ending with `_64` are in 1/64 pixels.*/
typedef struct _lv_typesetting_run_t {
    uint32_t text_start;        /**< Byte index of the first character of the run in the text*/
    uint32_t text_len;          /**< Bytes in the run*/
    uint32_t char_start;        /**< Index of the first character in the line. Set only if the line needs bidi*/
    uint32_t glyph_start;       /**< Index of the first glyph of the run in the glyphs of the line*/
    uint32_t glyph_cnt;         /**< Number of glyphs in the run*/
    int32_t x_64;               /**< Left side of the run from the start of the line. Known when the line is ready*/
    int32_t width_64;           /**< With a letter space after each character*/
    uint8_t is_rtl : 1;         /**< 1: right to left text, e.g. Arabic*/
    uint8_t is_neutral : 1;     /**< One character whose direction depends on the text around it, e.g. a space*/
    uint8_t is_placed : 1;      /**< 1: `x_64` is already set*/
} lv_typesetting_run_t;

/** The part of the text which an engine has to shape. Its characters have the same direction.*/
typedef struct {
    const lv_font_t * font;     /**< The font to use. Its fallback fonts can be used too*/
    const char * text;          /**< The whole text, as the characters around the part can affect it*/
    uint32_t text_end;          /**< Byte index of the end of the whole text*/
    uint32_t start;             /**< Byte index of the first character of the part*/
    uint32_t len;               /**< Bytes in the part*/
    int32_t letter_space;       /**< Only for information, the caller adds it*/
    bool is_rtl;                /**< true: right to left text, e.g. Arabic*/
    bool is_line_end;           /**< true: the character after the part is in the next line, so don't kern with it*/
} lv_typesetting_part_t;

/** Position of a character in a line, rounded to whole pixels*/
typedef struct {
    int32_t x;                  /**< Left side of the character from the start of the line*/
    int32_t width;              /**< Width of the character*/
    bool is_rtl;                /**< true: the character is written from right to left*/
} lv_typesetting_character_pos_t;

/**********************
 * GLOBAL PROTOTYPES
 **********************/

/*------------------------------
 * Implemented by each engine
 *-----------------------------*/

/**
 * Initialize the engine
 */
void lv_typesetting_engine_init(void);

/**
 * Free the resources of the engine
 */
void lv_typesetting_engine_deinit(void);

/**
 * Shape a part of text and add its glyphs with `lv_typesetting_add_glyph()` from left to right.
 * `x_64` and `y_64` are only the offsets of the glyph, the caller adds the pen position.
 * @param ts        the typesetting state to add the glyphs to
 * @param part      the text to shape
 * @return          LV_RESULT_OK: success; LV_RESULT_INVALID: out of memory
 */
lv_result_t lv_typesetting_engine_shape_part(lv_typesetting_shape_state_t * ts, const lv_typesetting_part_t * part);

/**
 * Get where the cursor can stop inside a ligature if the font tells it
 * @param font          the font of the glyph
 * @param glyph_id      the glyph of the ligature
 * @param is_rtl        true: the ligature is in a right to left text
 * @param caret_index   index of the stop from left to right
 * @param caret_cnt     number of stops needed in the ligature
 * @param x_64          store the distance from the left side of the glyph here, in 1/64 pixels
 * @return              true: success; false: the font doesn't have so many stops for this glyph
 */
bool lv_typesetting_engine_get_ligature_caret(const lv_font_t * font, uint32_t glyph_id, bool is_rtl,
                                              uint32_t caret_index, uint32_t caret_cnt, int32_t * x_64);

/*------------------------------
 * Used by the engines
 *-----------------------------*/

/**
 * Add a glyph to the current line
 * @param ts        the typesetting state
 * @return          the new, uninitialized glyph or NULL if out of memory
 */
lv_typesetting_glyph_t * lv_typesetting_add_glyph(lv_typesetting_shape_state_t * ts);

/**
 * Reverse the order of the last glyphs of the current line
 * @param ts            the typesetting state
 * @param glyph_start   index of the first glyph to move
 */
void lv_typesetting_reverse_glyphs(lv_typesetting_shape_state_t * ts, uint32_t glyph_start);

/*------------------------------
 * Text helpers
 *-----------------------------*/

/**
 * Collect the break characters to find them quickly
 */
void lv_typesetting_break_init(void);

/**
 * Get the next position where the text can be broken
 * @param text          the text
 * @param start         byte index to start from. Can't be a new line character
 * @param end           byte index of the end of the text
 * @param recolor       true: skip the recolor commands
 * @param cmd_state     state of the recolor command at `start`
 * @return              byte index of the break. Always larger than `start`
 */
uint32_t lv_typesetting_get_next_break(const char * text, uint32_t start, uint32_t end, bool recolor,
                                       lv_text_cmd_state_t cmd_state);

/**
 * Get the start of the characters which can't be separated from the given one.
 * E.g. the Thai "กี" is the "ก" consonant (3 bytes) and the "ี" vowel above it (3 bytes). A cursor can't stop
 * between them, so the result is 0 with any `text_index` from 0 to 5. In a Latin text it is the character itself.
 * @param text          the text
 * @param text_index    byte index of a character
 * @return              byte index of the first character of the unit
 */
uint32_t lv_typesetting_get_unit_start(const char * text, uint32_t text_index);

/*------------------------------
 * Build a line
 *-----------------------------*/

/**
 * Shape a text with one direction and add it to the line
 * @param ts            the typesetting state
 * @param start         byte index of the start of the text
 * @param end           byte index of the end of the text
 * @param dir           the direction of the text
 * @param is_line_end   true: the character after the text is in the next line
 * @return              true: success; false: out of memory
 */
bool lv_typesetting_add_run(lv_typesetting_shape_state_t * ts, uint32_t start, uint32_t end, lv_base_dir_t dir,
                            bool is_line_end);

/**
 * Find where to cut a word which doesn't fit
 * @param ts            the typesetting state. The word is already added to the line
 * @param run_start     index of the first run of the word
 * @param max_width_64  the available width in 1/64 pixels. The word must be wider than this
 * @param break_all     true: the word is the first in the line, so it must be cut
 * @return              byte index of the cut, or 0 if nothing should be added to the line
 */
uint32_t lv_typesetting_cut_word(const lv_typesetting_shape_state_t * ts, uint32_t run_start, int32_t max_width_64,
                                 bool break_all);

/**
 * Put the runs of the line in visual order and set the final position of the glyphs
 * @param ts                the typesetting state
 * @param line_start        byte index of the start of the line
 * @param line_end          byte index of the end of the line
 * @param hanging_width_64  width of the white space which hangs out of the line, in 1/64 pixels
 */
void lv_typesetting_place_runs(lv_typesetting_shape_state_t * ts, uint32_t line_start, uint32_t line_end,
                               int32_t hanging_width_64);

/**
 * Convert pixels to 1/64 pixels. The values which don't fit into the result are limited, e.g. `LV_COORD_MAX`.
 */
static inline int32_t lv_typesetting_px_to_64(int32_t px)
{
    return LV_CLAMP(INT32_MIN / 64, px, INT32_MAX / 64) * 64;
}

/**
 * Convert a width in 1/64 pixels to pixels and round it up, so that the text surely fits into it
 */
static inline int32_t lv_typesetting_64_to_px_ceil(int32_t width_64)
{
    return (width_64 + 63) >> 6;
}

/**
 * Get how much a glyph moves the pen in 1/64 pixels, with the letter space
 */
static inline int32_t lv_typesetting_get_glyph_width_64(const lv_typesetting_shape_state_t * ts,
                                                        const lv_typesetting_glyph_t * glyph)
{
    return glyph->adv_w_64 > 0 ? glyph->adv_w_64 + ts->attributes.letter_space * 64 : 0;
}

/*------------------------------
 * Positions in a line
 *-----------------------------*/

/**
 * Get the position of a character in the last line got with `lv_typesetting_shape_line()`
 * @param ts            the typesetting state
 * @param line          the line
 * @param text_index    byte index of a character. Without glyph (e.g. new line) the position has no width.
 * @param pos           store the position here
 */
void lv_typesetting_line_get_character_pos(const lv_typesetting_shape_state_t * ts, const lv_typesetting_line_t * line,
                                           uint32_t text_index, lv_typesetting_character_pos_t * pos);

/**
 * Get the character at a horizontal position in the last line got with `lv_typesetting_shape_line()`
 * @param ts            the typesetting state
 * @param line          the line
 * @param x             the position from the start of the line
 * @param is_rtl        @nullable true: the character is written from right to left
 * @return              byte index of the character. After the line it's the end of the line without the new line
 *                      character, or the last character of the line if the text continues in the next line.
 */
uint32_t lv_typesetting_line_get_index_at(const lv_typesetting_shape_state_t * ts, const lv_typesetting_line_t * line,
                                          int32_t x, bool * is_rtl);

/**
 * Convert a position measured in the order of the text to the real position in the line.
 * They differ only in the lines with right to left text.
 * @param ts            the typesetting state
 * @param x             width of the text before the position, counted from the first character of the line
 * @return              the position to use with `lv_typesetting_line_get_index_at()`
 */
int32_t lv_typesetting_line_text_order_to_x(const lv_typesetting_shape_state_t * ts, int32_t x);

/**
 * Get the end of a line without its new line character
 * @param ts            the typesetting state
 * @param line          the line
 * @return              byte index of the end
 */
uint32_t lv_typesetting_line_get_end(const lv_typesetting_shape_state_t * ts, const lv_typesetting_line_t * line);

/**
 * Get where a line starts according to the alignment
 * @param align         the alignment. LV_TEXT_ALIGN_AUTO means left
 * @param width         the width of the area
 * @param line_width    the width of the line
 * @return              x coordinate of the line in the area
 */
static inline int32_t lv_typesetting_align_line(lv_text_align_t align, int32_t width, int32_t line_width)
{
    if(align == LV_TEXT_ALIGN_CENTER) return (width - line_width) / 2;
    if(align == LV_TEXT_ALIGN_RIGHT) return width - line_width;
    return 0;
}

/**********************
 *      MACROS
 **********************/

#ifdef __cplusplus
} /*extern "C"*/
#endif

#endif /*LV_TYPESETTING_PRIVATE_H*/
