/**
 * @file lv_text_ap.h
 *
 */

#ifndef LV_TEXT_AP_H
#define LV_TEXT_AP_H

#ifdef __cplusplus
extern "C" {
#endif

/*********************
 *      INCLUDES
 *********************/

#include "../lvgl_public.h"

#if LV_TYPESETTING_HAS_ARABIC

/*********************
 *      DEFINES
 *********************/


/**********************
 *      TYPEDEFS
 **********************/

/** State of shaping a text letter by letter*/
typedef struct {
    const char * txt;       /**< The whole text*/
    uint32_t end;           /**< Only the letters before this byte index are shaped*/
    uint32_t txt_end;       /**< Don't look at the text from this byte index*/
    bool prev_joins;        /**< The last letter joins to the one after it*/
    bool alef_taken;        /**< The last lam took the next alef into its ligature*/
} lv_text_ap_state_t;

/**********************
 * GLOBAL PROTOTYPES
 **********************/

/**
 * Calculate the number of bytes required to store the Arabic/Persian
 * processed version of a UTF-8 string, excluding the null terminator.
 * Analogous to strlen() but accounts for character form substitutions
 * (e.g. initial, medial, final, isolated forms).
 *
 * @param txt  Null-terminated UTF-8 input string. Must not be NULL.
 * @return     Number of bytes in the processed output, excluding '\0'.
 *             Allocate (lv_text_ap_strlen(txt) + 1) bytes for the output buffer.
 */
size_t lv_text_ap_strlen(const char * txt);

/**
 * Process a UTF-8 string and replace Arabic/Persian characters with their
 * correct contextual forms (isolated, initial, medial, final) based on
 * their position within each word.
 *
 * The output buffer must be pre-allocated with at least
 * (lv_text_ap_strlen(txt) + 1) bytes.
 *
 * @param txt      Null-terminated UTF-8 input string.
 * @param txt_out  Output buffer to write the processed UTF-8 string into.
 *                 Must not overlap with @p txt.
 *
 * Returns early if @p txt or @p txt_out are null
 *
 * @note Non-Arabic/Persian characters are copied to the output unchanged.
 */
void lv_text_ap_proc(const char * txt, char * txt_out);

/**
 * Prepare for shaping a text letter by letter with `lv_text_ap_shape_letter()`
 * @param state    the state to initialize
 * @param txt      the whole text
 * @param start    byte index of the first letter to shape. The letters before it can join to it.
 * @param end      byte index after the last letter to shape. The letters after it can join to it.
 * @param txt_end  byte index where the text ends. `end` and `txt_end` can be `UINT32_MAX` to use it until the '\0'
 */
void lv_text_ap_state_init(lv_text_ap_state_t * state, const char * txt, uint32_t start, uint32_t end,
                           uint32_t txt_end);

/**
 * Shape the next letter. Must be called for each letter one after the other.
 * @param state     the state of the shaping
 * @param letter    the letter from the text. It will be replaced with its form.
 * @param next_pos  byte index after the letter
 * @return          false: the letter is already part of the previous one (lam-alef), so skip it
 */
bool lv_text_ap_shape_letter(lv_text_ap_state_t * state, uint32_t * letter, uint32_t next_pos);

/**********************
 *      MACROS
 **********************/

#endif // LV_TYPESETTING_HAS_ARABIC

#ifdef __cplusplus
} /*extern "C"*/
#endif

#endif /*LV_TEXT_AP_H*/
