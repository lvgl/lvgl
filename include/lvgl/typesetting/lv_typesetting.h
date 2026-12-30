/**
 * @file lv_typesetting.h
 *
 */

#ifndef LV_TYPESETTING_H
#define LV_TYPESETTING_H

#ifdef __cplusplus
extern "C" {
#endif

/*********************
 *      INCLUDES
 *********************/
#include "../config/lv_conf_internal.h"
#include "../lv_types.h"
#include "../core/lv_area.h"
#include "../font/lv_bidi.h"
#include "../font/lv_font.h"
#include "../font/lv_text.h"

/*********************
 *      DEFINES
 *********************/

/**********************
 *      TYPEDEFS
 **********************/

/** How to lay out a text. Set the defaults with `lv_typesetting_attributes_init()`*/
typedef struct {
    int32_t letter_space;       /**< Extra space after each character*/
    int32_t line_space;         /**< Space between the lines*/
    int32_t max_width;          /**< Break the lines to fit this width*/
    uint32_t text_length;       /**< Use only this many bytes of the text. By default the whole text is used*/
    lv_text_flag_t flags;       /**< Tells how to break the lines, e.g. `LV_TEXT_FLAG_BREAK_ALL`. Default: none*/
    lv_text_align_t align;      /**< Used only by the functions which work with positions in the text*/
    lv_base_dir_t base_dir;     /**< Main direction of the text. By default it's detected from the text*/
} lv_typesetting_attributes_t;

/** A glyph of a line. A shaped text is composed of these.
 * The fields ending with `_64` are in 1/64 pixels. Use `lv_typesetting_64_to_px()` to convert them.*/
typedef struct {
    const lv_font_t * font;     /**< The font which has the glyph, or NULL if no font has it*/
    uint32_t glyph_id;          /**< ID of the glyph in `font`, or `LV_FONT_GLYPH_ID_NONE` if there is nothing to draw*/
    int32_t x_64;               /**< Pen position from the start of the line*/
    int32_t y_64;               /**< Offset from the base line. Positive values mean downwards*/
    int32_t adv_w_64;           /**< Advance width without the letter space*/
    uint32_t text_index;        /**< Byte index of the first character of the glyph in the text*/
} lv_typesetting_glyph_t;

/** A line of the text*/
typedef struct {
    uint32_t text_start;        /**< Byte index of the first character of the line*/
    uint32_t text_len;          /**< Bytes in the line, with the new line character and the spaces at the end*/
    int32_t width;              /**< Width in px without the spaces at the end, rounded up*/
    const lv_typesetting_glyph_t * glyphs;  /**< The glyphs of the line. Valid until the next `lv_typesetting_...` call*/
    uint32_t glyph_cnt;         /**< Number of glyphs in `glyphs`*/
} lv_typesetting_line_t;

struct _lv_typesetting_run_t;

/** The state of a typesetting process. All the fields are private.*/
typedef struct {
    const char * text;                      /**< The text to lay out. Not copied*/
    const lv_font_t * font;                 /**< The font of the text. Its fallback fonts are used too*/
    lv_typesetting_attributes_t attributes; /**< Copy of the attributes, with the detected base direction*/
    lv_typesetting_glyph_t * glyphs;        /**< The glyphs of the current line, from left to right in each run*/
    struct _lv_typesetting_run_t * runs;    /**< The runs of the current line, in the order of the text*/
    uint32_t glyph_cnt;                     /**< Number of glyphs in the current line*/
    uint32_t glyph_capacity;                /**< Number of glyphs which fit into the memory allocated for `glyphs`*/
    uint32_t run_cnt;                       /**< Number of runs in the current line*/
    uint32_t run_capacity;                  /**< Number of runs which fit into the memory allocated for `runs`*/
    uint32_t text_end;                      /**< Byte index of the end of the text*/
    uint32_t pos;                           /**< Byte index of the start of the next line*/
    uint8_t cmd_state;                      /**< State of the recolor command at `pos`, an `lv_text_cmd_state_t`*/
    uint8_t bidi : 1;                       /**< 1: the current line has right to left text, so its runs are reordered*/
    uint8_t finished : 1;                   /**< 1: there are no more lines*/
} lv_typesetting_shape_state_t;

/**********************
 * GLOBAL PROTOTYPES
 **********************/

/**
 * Initialize the attributes with their default values.
 * The lines are not limited in width, and the direction and the alignment depend on the text.
 * @param attributes    the attributes to initialize
 */
void lv_typesetting_attributes_init(lv_typesetting_attributes_t * attributes);

/**
 * Start shaping the lines of a text. Call `lv_typesetting_shape_end()` when ready.
 * @param ts            the typesetting state to initialize
 * @param text          the text. Must stay valid until `lv_typesetting_shape_end()`
 * @param font          the font of the text
 * @param attributes    describes how to lay out the text. Copied, so it can be a local variable
 */
void lv_typesetting_shape_begin(lv_typesetting_shape_state_t * ts, const char * text, const lv_font_t * font,
                                const lv_typesetting_attributes_t * attributes);

/**
 * Go to a line whose start is already known, instead of shaping all the lines before it.
 * The next `lv_typesetting_shape_line()` call shapes this line.
 * @param ts            the typesetting state
 * @param text_index    byte index of the first character of the line. It's the `text_start` which
 *                      `lv_typesetting_shape_line()` gave for the line earlier. With any other index the
 *                      line starts there too, so the text can be broken into different lines.
 */
void lv_typesetting_shape_go_to(lv_typesetting_shape_state_t * ts, uint32_t text_index);

/**
 * Find the end of the next line, and shape the line.
 * An empty text has one empty line, and there is an empty line after a new line at the end of the text.
 * @param ts            the typesetting state
 * @param line          store the line here
 * @return              true: `line` is filled; false: there are no more lines
 */
bool lv_typesetting_shape_line(lv_typesetting_shape_state_t * ts, lv_typesetting_line_t * line);

/**
 * Free the resources used by the typesetting
 * @param ts            the typesetting state
 */
void lv_typesetting_shape_end(lv_typesetting_shape_state_t * ts);

/**
 * Get the size of a text
 * @param size          store the size here
 * @param text          the text to measure
 * @param font          the font of the text
 * @param attributes    describes how to lay out the text
 */
void lv_typesetting_get_size(lv_point_t * size, const char * text, const lv_font_t * font,
                             const lv_typesetting_attributes_t * attributes);

/**
 * Get the box of a character. Its height is the line height.
 * Characters which can't be separated (e.g. a Thai consonant with its vowel) have the same box.
 * At the end of the text the box has no width, that is `x2 = x1 - 1`.
 * @param box           store the box here, relative to the top left corner of the text
 * @param is_rtl        @nullable true: the character is written from right to left,
 *                      so the cursor before it is on the right edge of the box
 * @param text          the text
 * @param font          the font of the text
 * @param attributes    describes how to lay out the text
 * @param text_index    byte index of the character
 */
void lv_typesetting_get_character_box(lv_area_t * box, bool * is_rtl, const char * text, const lv_font_t * font,
                                      const lv_typesetting_attributes_t * attributes, uint32_t text_index);

/**
 * Get the character at a point
 * @param text          the text
 * @param font          the font of the text
 * @param attributes    describes how to lay out the text
 * @param point         a point relative to the top left corner of the text
 * @param is_rtl        @nullable true: the character is written from right to left
 * @return              byte index of the character. After the line it's the end of the line,
 *                      or the last character of the line if the text continues in the next line.
 */
uint32_t lv_typesetting_get_index_at(const char * text, const lv_font_t * font,
                                     const lv_typesetting_attributes_t * attributes, const lv_point_t * point,
                                     bool * is_rtl);

/**
 * Get the next position where the cursor can stop.
 * Characters which can't be separated are skipped together.
 * It depends only on the text, so nothing is laid out, and no font is needed.
 * @param text          the text
 * @param text_index    byte index of the current position
 * @return              byte index of the next position
 */
uint32_t lv_typesetting_get_next_cursor_pos(const char * text, uint32_t text_index);

/**
 * Get the previous position where the cursor can stop.
 * Characters which can't be separated are skipped together.
 * @param text          the text
 * @param text_index    byte index of the current position
 * @return              byte index of the previous position
 */
uint32_t lv_typesetting_get_prev_cursor_pos(const char * text, uint32_t text_index);

/**
 * Let the typesetting engine add its own data to a font. Font engines call it when they create a font.
 * @param font          the font
 * @param ttf_src       @nullable the TTF file of the font, or NULL if it is not made from a plain TTF file
 * @return              LV_RESULT_OK: success; LV_RESULT_INVALID: failed to process the TTF file.
 *                      In this case the text is shaped only with `font->get_character_glyph`.
 */
lv_result_t lv_typesetting_engine_init_font(lv_font_t * font, const lv_font_ttf_src_t * ttf_src);

/**
 * Free the data added by `lv_typesetting_engine_init_font()`. Font engines call it when they delete a font.
 * @param font          the font
 */
void lv_typesetting_engine_deinit_font(lv_font_t * font);

/**
 * Convert a glyph's position or width to pixels
 * @param value_64      the value in 1/64 pixels
 * @return              the value rounded to the closest pixel
 */
static inline int32_t lv_typesetting_64_to_px(int32_t value_64)
{
    return (value_64 + 32) >> 6;
}

/**********************
 *      MACROS
 **********************/

#ifdef __cplusplus
} /*extern "C"*/
#endif

#endif /*LV_TYPESETTING_H*/
