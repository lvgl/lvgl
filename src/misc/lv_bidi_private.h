/**
 * @file lv_bidi_private.h
 *
 */

#ifndef LV_BIDI_PRIVATE_H
#define LV_BIDI_PRIVATE_H

#ifdef __cplusplus
extern "C" {
#endif

/*********************
 *      INCLUDES
 *********************/

#include "../lvgl_public.h"
#if LV_TYPESETTING_HAS_BIDI

/*********************
 *      DEFINES
 *********************/

/*The items of `pos_conv_out` store the logical position and the direction of a character*/
#define LV_BIDI_POS_MAX         0x7FFF
#define LV_BIDI_GET_POS(x)      ((x) & 0x7FFF)
#define LV_BIDI_IS_RTL_POS(x)   (((x) & 0x8000) != 0)

/**********************
 *      TYPEDEFS
 **********************/

/**********************
 * GLOBAL PROTOTYPES
 **********************/

/**
 * Convert a text to get the characters in the correct visual order according to
 * Unicode Bidirectional Algorithm
 * @param str_in the text to process
 * @param str_out store the result here. Has the be `strlen(str_in)` length
 * @param base_dir `LV_BASE_DIR_LTR` or `LV_BASE_DIR_RTL`
 */
void lv_bidi_process(const char * str_in, char * str_out, lv_base_dir_t base_dir);

/**
 * Auto-detect the base direction of a text.
 * It's the direction of the first letter. Digits, punctuation and symbols are skipped.
 * If there are no letters it's `LV_BASE_DIR_LTR`.
 * @param txt the text to process
 * @return `LV_BASE_DIR_LTR` or `LV_BASE_DIR_RTL`
 */
lv_base_dir_t lv_bidi_detect_base_dir(const char * txt);

/**
 * Same as `lv_bidi_detect_base_dir()` but checks only the first `len` bytes
 * @param txt the text to process
 * @param len the number of bytes to check
 * @param recolor true: skip the recolor commands, e.g. "#ff0000 "
 * @return `LV_BASE_DIR_LTR` or `LV_BASE_DIR_RTL`
 */
lv_base_dir_t lv_bidi_detect_base_dir_n(const char * txt, uint32_t len, bool recolor);

/**
 * Same as `lv_bidi_detect_base_dir_n()` but also tells if there are no letters
 * @param txt the text to process
 * @param len the number of bytes to check
 * @param recolor true: skip the recolor commands, e.g. "#ff0000 "
 * @return `LV_BASE_DIR_LTR` or `LV_BASE_DIR_RTL`, or `LV_BASE_DIR_AUTO` if there are no letters
 */
lv_base_dir_t lv_bidi_get_first_strong_dir(const char * txt, uint32_t len, bool recolor);

/**
 * Get the direction of a character
 * @param letter a Unicode character
 * @return `LV_BASE_DIR_RTL/LTR/WEAK/NEUTRAL`
 */
lv_base_dir_t lv_bidi_get_letter_dir(uint32_t letter);

/**
 * Get the pair of a bracket, which is used if the bracket is in a right to left text
 * @param letter a Unicode character
 * @return the opposite bracket, or `letter` if it is not a bracket
 */
uint32_t lv_bidi_get_mirrored(uint32_t letter);

/**
 * Get the logical position of a character in a line
 * @param str_in the input string. Can be only one line.
 * @param bidi_txt internally the text is bidi processed which buffer can be get here.
 * If not required anymore has to freed with `lv_free()`
 * Can be `NULL` is unused
 * @param len length of the line in character count
 * @param base_dir base direction of the text: `LV_BASE_DIR_LTR` or `LV_BASE_DIR_RTL`
 * @param visual_pos the visual character position which logical position should be get
 * @param is_rtl tell the char at `visual_pos` is RTL or LTR context
 * @return the logical character position
 */
uint16_t lv_bidi_get_logical_pos(const char * str_in, char ** bidi_txt, uint32_t len, lv_base_dir_t base_dir,
                                 uint32_t visual_pos, bool * is_rtl);

/**
 * Get the visual position of a character in a line
 * @param str_in the input string. Can be only one line.
 * @param bidi_txt internally the text is bidi processed which buffer can be get here.
 * If not required anymore has to freed with `lv_free()`
 * Can be `NULL` is unused
 * @param len length of the line in character count
 * @param base_dir base direction of the text: `LV_BASE_DIR_LTR` or `LV_BASE_DIR_RTL`
 * @param logical_pos the logical character position which visual position should be get
 * @param is_rtl tell the char at `logical_pos` is RTL or LTR context
 * @return the visual character position
 */
uint16_t lv_bidi_get_visual_pos(const char * str_in, char ** bidi_txt, uint16_t len, lv_base_dir_t base_dir,
                                uint32_t logical_pos, bool * is_rtl);

/**
 * Bidi process a paragraph of text
 * @param str_in the string to process
 * @param str_out store the result here
 * @param len length of the text
 * @param base_dir base dir of the text
 * @param pos_conv_out an `uint16_t` array to store the related logical position of the character.
 * Can be `NULL` is unused
 * @param pos_conv_len length of `pos_conv_out` in element count
 */
void lv_bidi_process_paragraph(const char * str_in, char * str_out, uint32_t len, lv_base_dir_t base_dir,
                               uint16_t * pos_conv_out, uint16_t pos_conv_len);



#endif /*LV_TYPESETTING_HAS_BIDI*/

/**
 * Internal implementation of @ref lv_bidi_calculate_align
 */
static inline void lv_bidi_calculate_align_internal(lv_text_align_t * align, lv_base_dir_t * base_dir,
                                                    const char * txt, bool recolor)
{
#if LV_TYPESETTING_HAS_BIDI
    LV_ASSERT(align != NULL);
    LV_ASSERT(base_dir != NULL);
    LV_ASSERT(txt != NULL);
    if(*base_dir == LV_BASE_DIR_AUTO) *base_dir = lv_bidi_detect_base_dir_n(txt, UINT32_MAX, recolor);

    if(*align == LV_TEXT_ALIGN_AUTO) {
        if(*base_dir == LV_BASE_DIR_RTL) *align = LV_TEXT_ALIGN_RIGHT;
        else *align = LV_TEXT_ALIGN_LEFT;
    }
#else
    LV_UNUSED(txt);
    LV_UNUSED(recolor);
    LV_UNUSED(base_dir);
    LV_ASSERT(align != NULL);
    if(*align == LV_TEXT_ALIGN_AUTO) * align = LV_TEXT_ALIGN_LEFT;
#endif
}

/**********************
 *      MACROS
 **********************/
#ifdef __cplusplus
} /*extern "C"*/
#endif

#endif /*LV_BIDI_PRIVATE_H*/
