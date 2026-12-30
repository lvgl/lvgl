/**
 * @file lv_bidi.c
 *
 */

/*********************
 *      INCLUDES
 *********************/

#include "lv_bidi_private.h"
#include "lv_text_private.h"

#if LV_TYPESETTING_HAS_BIDI

/*********************
 *      DEFINES
 *********************/
#define LV_BIDI_BRACKET_DEPTH   4

// Highest bit of the 16-bit pos_conv value specifies whether this pos is RTL or not
#define GET_POS(x) LV_BIDI_GET_POS(x)
#define IS_RTL_POS(x) LV_BIDI_IS_RTL_POS(x)
#define SET_RTL_POS(x, is_rtl) (GET_POS(x) | ((is_rtl)? 0x8000: 0))

/**********************
 *      TYPEDEFS
 **********************/
typedef struct {
    uint32_t bracket_pos;
    lv_base_dir_t dir;
} bracket_stack_t;

typedef struct {
    bracket_stack_t br_stack[LV_BIDI_BRACKET_DEPTH];
    uint8_t br_stack_p;
} lv_bidi_ctx_t;

/**********************
 *  STATIC PROTOTYPES
 **********************/

static uint32_t lv_bidi_get_next_paragraph(const char * txt);
static bool lv_bidi_letter_is_weak(uint32_t letter);
static bool lv_bidi_is_digit_separator(const char * txt, uint32_t pos, uint32_t letter, uint32_t next_letter);
static bool lv_bidi_letter_is_rtl(uint32_t letter);
static bool lv_bidi_letter_is_neutral(uint32_t letter);
static bool lv_bidi_letter_is_symbol(uint32_t letter);

static lv_base_dir_t get_next_run(lv_bidi_ctx_t * ctx, const char * txt, lv_base_dir_t base_dir, uint32_t max_len,
                                  uint32_t * len,
                                  uint16_t  * pos_conv_len);
static void rtl_reverse(char * dest, const char * src, uint32_t len, uint16_t * pos_conv_out, uint16_t pos_conv_rd_base,
                        uint16_t pos_conv_len);
static lv_base_dir_t bracket_process(lv_bidi_ctx_t * ctx, const char * txt, uint32_t next_pos, uint32_t len,
                                     uint32_t letter,
                                     lv_base_dir_t base_dir);
static void fill_pos_conv(uint16_t * out, uint16_t len, uint16_t index);
static uint32_t get_txt_len(const char * txt, uint32_t max_len, uint32_t * byte_len);

/**********************
 *  STATIC VARIABLES
 **********************/
static const uint8_t bracket_left[] = {"<({["};
static const uint8_t bracket_right[] = {">)}]"};
static const char * custom_neutrals = NULL;

/**********************
 *      MACROS
 **********************/

/**********************
 *   GLOBAL FUNCTIONS
 **********************/

void lv_bidi_process(const char * str_in, char * str_out, lv_base_dir_t base_dir)
{
    if(base_dir == LV_BASE_DIR_AUTO) base_dir = lv_bidi_detect_base_dir(str_in);

    uint32_t par_start = 0;
    uint32_t par_len;

    while(str_in[par_start] == '\n' || str_in[par_start] == '\r') {
        str_out[par_start] = str_in[par_start];
        par_start ++;
    }

    while(str_in[par_start] != '\0') {
        par_len = lv_bidi_get_next_paragraph(&str_in[par_start]);
        lv_bidi_process_paragraph(&str_in[par_start], &str_out[par_start], par_len, base_dir, NULL, 0);
        par_start += par_len;

        while(str_in[par_start] == '\n' || str_in[par_start] == '\r') {
            str_out[par_start] = str_in[par_start];
            par_start ++;
        }
    }

    str_out[par_start] = '\0';
}

lv_base_dir_t lv_bidi_detect_base_dir(const char * txt)
{
    return lv_bidi_detect_base_dir_n(txt, UINT32_MAX, false);
}

lv_base_dir_t lv_bidi_detect_base_dir_n(const char * txt, uint32_t len, bool recolor)
{
    const lv_base_dir_t dir = lv_bidi_get_first_strong_dir(txt, len, recolor);
    return dir == LV_BASE_DIR_AUTO ? LV_BASE_DIR_LTR : dir;
}

lv_base_dir_t lv_bidi_get_first_strong_dir(const char * txt, uint32_t len, bool recolor)
{
    lv_text_cmd_state_t cmd_state = LV_TEXT_CMD_STATE_WAIT;
    uint32_t i = 0;
    while(i < len && txt[i] != '\0') {
        const uint32_t letter = lv_text_encoded_next(txt, &i);
        if(i > len) break;  /*Only a part of the last character is in the text*/
        if(recolor && lv_text_is_cmd(&cmd_state, letter)) continue;
        const lv_base_dir_t dir = lv_bidi_get_letter_dir(letter);
        if(dir == LV_BASE_DIR_RTL) return LV_BASE_DIR_RTL;
        if(dir == LV_BASE_DIR_LTR && !lv_bidi_letter_is_symbol(letter)) return LV_BASE_DIR_LTR;
    }

    return LV_BASE_DIR_AUTO;
}

uint16_t lv_bidi_get_logical_pos(const char * str_in, char ** bidi_txt, uint32_t len, lv_base_dir_t base_dir,
                                 uint32_t visual_pos, bool * is_rtl)
{
    uint32_t pos_conv_len = get_txt_len(str_in, len, NULL);
    char * buf = lv_malloc(len + 1);
    if(buf == NULL) return (uint16_t) -1;

    uint16_t * pos_conv_buf = lv_malloc(pos_conv_len * sizeof(uint16_t));
    if(pos_conv_buf == NULL) {
        lv_free(buf);
        return (uint16_t) -1;
    }

    if(bidi_txt) *bidi_txt = buf;

    lv_bidi_process_paragraph(str_in, bidi_txt ? *bidi_txt : NULL, len, base_dir, pos_conv_buf, pos_conv_len);

    if(is_rtl) *is_rtl = IS_RTL_POS(pos_conv_buf[visual_pos]);

    if(bidi_txt == NULL) lv_free(buf);
    uint16_t res = GET_POS(pos_conv_buf[visual_pos]);
    lv_free(pos_conv_buf);
    return res;
}

uint16_t lv_bidi_get_visual_pos(const char * str_in, char ** bidi_txt, uint16_t len, lv_base_dir_t base_dir,
                                uint32_t logical_pos, bool * is_rtl)
{
    uint32_t pos_conv_len = get_txt_len(str_in, len, NULL);
    char * buf = lv_malloc(len + 1);
    if(buf == NULL) return (uint16_t) -1;

    uint16_t * pos_conv_buf = lv_malloc(pos_conv_len * sizeof(uint16_t));
    if(pos_conv_buf == NULL) {
        lv_free(buf);
        return (uint16_t) -1;
    }

    if(bidi_txt) *bidi_txt = buf;

    lv_bidi_process_paragraph(str_in, bidi_txt ? *bidi_txt : NULL, len, base_dir, pos_conv_buf, pos_conv_len);

    for(uint32_t i = 0; i < pos_conv_len; i++) {
        if(GET_POS(pos_conv_buf[i]) == logical_pos) {

            if(is_rtl) *is_rtl = IS_RTL_POS(pos_conv_buf[i]);
            lv_free(pos_conv_buf);

            if(bidi_txt == NULL) lv_free(buf);
            return (uint16_t)i;
        }
    }
    lv_free(pos_conv_buf);
    if(bidi_txt == NULL) lv_free(buf);
    return (uint16_t) -1;
}

void lv_bidi_process_paragraph(const char * str_in, char * str_out, uint32_t len, lv_base_dir_t base_dir,
                               uint16_t * pos_conv_out, uint16_t pos_conv_len)
{
    uint32_t run_len = 0;
    lv_base_dir_t run_dir;
    uint32_t rd = 0;
    uint32_t wr;
    uint16_t pos_conv_run_len = 0;
    uint16_t pos_conv_rd = 0;
    uint16_t pos_conv_wr;

    /*A trailing partial or invalid character can't be processed and would make the byte
     *and character counts inconsistent, so drop its bytes and zero them in the output*/
    uint32_t aligned_len;
    get_txt_len(str_in, len, &aligned_len);
    if(str_out) lv_memzero(&str_out[aligned_len], len - aligned_len + 1);
    len = aligned_len;

    if(base_dir == LV_BASE_DIR_AUTO) base_dir = lv_bidi_detect_base_dir(str_in);
    if(base_dir == LV_BASE_DIR_RTL) {
        wr = len;
        pos_conv_wr = pos_conv_len;
    }
    else {
        wr = 0;
        pos_conv_wr = 0;
    }

    lv_base_dir_t dir = base_dir;

    /*Empty the bracket stack*/
    lv_bidi_ctx_t ctx;
    lv_memzero(&ctx, sizeof(ctx));

    /*Process neutral chars in the beginning*/
    while(rd < len) {
        uint32_t letter = lv_text_encoded_next(str_in, &rd);
        pos_conv_rd++;
        dir = lv_bidi_get_letter_dir(letter);
        if(dir == LV_BASE_DIR_NEUTRAL) bracket_process(&ctx, str_in, rd, len, letter, base_dir);
        else if(dir != LV_BASE_DIR_WEAK) break;
    }

    if(rd && str_in[rd] != '\0' && rd < len) {
        lv_text_encoded_prev(str_in, &rd);
        pos_conv_rd--;
    }

    if(rd) {
        if(base_dir == LV_BASE_DIR_LTR) {
            if(str_out) {
                lv_memcpy(&str_out[wr], str_in, rd);
                wr += rd;
            }
            if(pos_conv_out) {
                fill_pos_conv(&pos_conv_out[pos_conv_wr], pos_conv_rd, 0);
                pos_conv_wr += pos_conv_rd;
            }
        }
        else {
            wr -= rd;
            pos_conv_wr -= pos_conv_rd;
            rtl_reverse(str_out ? &str_out[wr] : NULL, str_in, rd, pos_conv_out ? &pos_conv_out[pos_conv_wr] : NULL, 0,
                        pos_conv_rd);
        }
    }

    /*Get and process the runs*/

    while(rd < len && str_in[rd]) {
        run_dir = get_next_run(&ctx, &str_in[rd], base_dir, len - rd, &run_len, &pos_conv_run_len);

        if(base_dir == LV_BASE_DIR_LTR) {
            if(run_dir == LV_BASE_DIR_LTR) {
                if(str_out) lv_memcpy(&str_out[wr], &str_in[rd], run_len);
                if(pos_conv_out) fill_pos_conv(&pos_conv_out[pos_conv_wr], pos_conv_run_len, pos_conv_rd);
            }
            else rtl_reverse(str_out ? &str_out[wr] : NULL, &str_in[rd], run_len, pos_conv_out ? &pos_conv_out[pos_conv_wr] : NULL,
                                 pos_conv_rd, pos_conv_run_len);
            wr += run_len;
            pos_conv_wr += pos_conv_run_len;
        }
        else {
            wr -= run_len;
            pos_conv_wr -= pos_conv_run_len;
            if(run_dir == LV_BASE_DIR_LTR) {
                if(str_out) lv_memcpy(&str_out[wr], &str_in[rd], run_len);
                if(pos_conv_out) fill_pos_conv(&pos_conv_out[pos_conv_wr], pos_conv_run_len, pos_conv_rd);
            }
            else rtl_reverse(str_out ? &str_out[wr] : NULL, &str_in[rd], run_len, pos_conv_out ? &pos_conv_out[pos_conv_wr] : NULL,
                                 pos_conv_rd, pos_conv_run_len);
        }

        rd += run_len;
        pos_conv_rd += pos_conv_run_len;
    }
}


void lv_bidi_set_custom_neutrals_static(const char * neutrals)
{
    custom_neutrals = neutrals;
}

lv_base_dir_t lv_bidi_get_letter_dir(uint32_t letter)
{
    if(lv_bidi_letter_is_rtl(letter)) return LV_BASE_DIR_RTL;
    if(lv_bidi_letter_is_neutral(letter)) return LV_BASE_DIR_NEUTRAL;
    if(lv_bidi_letter_is_weak(letter)) return LV_BASE_DIR_WEAK;

    return LV_BASE_DIR_LTR;
}

uint32_t lv_bidi_get_mirrored(uint32_t letter)
{
    uint8_t i;
    for(i = 0; bracket_left[i] != '\0'; i++) {
        if(letter == bracket_left[i]) return bracket_right[i];
    }

    for(i = 0; bracket_right[i] != '\0'; i++) {
        if(letter == bracket_right[i]) return bracket_left[i];
    }

    return letter;
}

/**********************
 *   STATIC FUNCTIONS
 **********************/

/**
 * Get the next paragraph from a text
 * @param txt the text to process
 * @return the length of the current paragraph in byte count
 */
static uint32_t lv_bidi_get_next_paragraph(const char * txt)
{
    uint32_t i = 0;

    lv_text_encoded_next(txt, &i);

    while(txt[i] != '\0' && txt[i] != '\n' && txt[i] != '\r') {
        lv_text_encoded_next(txt, &i);
    }

    return i;
}

/**
 * Tell whether a character is weak or not
 * @param letter a Unicode character
 * @return true/false
 */
static bool lv_bidi_letter_is_weak(uint32_t letter)
{
    return (letter >= '0' && letter <= '9') ||
           (letter >= 0x0660 && letter <= 0x0669) ||
           (letter >= 0x06F0 && letter <= 0x06F9);
}
/**
 * Tell whether a ':' or '/' is between two digits, e.g. in 12:45 or 2024/05/15
 * @param txt         the text
 * @param pos         byte index of `letter` in `txt`
 * @param letter      the letter to check
 * @param next_letter the letter after `letter`
 * @return true/false
 */
static bool lv_bidi_is_digit_separator(const char * txt, uint32_t pos, uint32_t letter, uint32_t next_letter)
{
    if(letter != ':' && letter != '/') return false;
    if(pos == 0 || lv_bidi_letter_is_weak(next_letter) == false) return false;

    uint32_t prev_pos = pos;
    return lv_bidi_letter_is_weak(lv_text_encoded_prev(txt, &prev_pos));
}
/**
 * Tell whether a character is RTL or not
 * @param letter a Unicode character
 * @return true/false
 */
static bool lv_bidi_letter_is_rtl(uint32_t letter)
{
    /* Digits remain weak even when they share the Arabic RTL block. */
    if(lv_bidi_letter_is_weak(letter)) return false;

    if(letter == 0x202E) return true;               /*Unicode of LV_BIDI_RLO*/

    /*Check for Persian and Arabic characters [https://en.wikipedia.org/wiki/Arabic_script_in_Unicode]*/
    if(letter >= 0x600 && letter <= 0x6FF) return true;
    if(letter >= 0xFB50 && letter <= 0xFDFF) return true;
    if(letter >= 0xFE70 && letter <= 0xFEFF) return true;

    /*Check for Hebrew characters [https://en.wikipedia.org/wiki/Unicode_and_HTML_for_the_Hebrew_alphabet]*/
    if(letter >= 0x590 && letter <= 0x5FF) return true;
    if(letter >= 0xFB1D && letter <= 0xFB4F) return true;

    return false;
}

/**
 * Tell whether a character is neutral or not
 * @param letter a Unicode character
 * @return true/false
 */
static bool lv_bidi_letter_is_neutral(uint32_t letter)
{
    uint16_t i;
    const char * neutrals = " \t\n\r.,:;'\"`!?%/\\-=()[]{}<>@#&$|";
    if(custom_neutrals) {
        neutrals = custom_neutrals;
    }

    for(i = 0; neutrals[i] != '\0'; i++) {
        if(letter == (uint32_t)neutrals[i]) return true;
    }

    return false;
}

/**
 * Tell whether a character is a symbol, which says nothing about the direction of the text.
 * E.g. a bullet or an icon before a Hebrew text.
 * @param letter a Unicode character
 * @return true/false
 */
static bool lv_bidi_letter_is_symbol(uint32_t letter)
{
    if(letter < 0x80) return !((letter >= 'a' && letter <= 'z') || (letter >= 'A' && letter <= 'Z'));
    if(letter < 0xC0) return letter != 0xAA && letter != 0xB5 && letter != 0xBA;   /*Keep the letters: ª µ º*/

    return letter == 0xD7 || letter == 0xF7 ||          /*Multiplication and division signs*/
           (letter >= 0x0300 && letter <= 0x036F) ||    /*Combining marks*/
           (letter >= 0xFE00 && letter <= 0xFE0F) ||    /*Variation selectors, e.g. after an emoji*/
           (letter >= 0x2000 && letter <= 0x2BFF) ||    /*Punctuation, arrows, math and other symbols*/
           (letter >= 0x3000 && letter <= 0x3003) ||    /*CJK space and punctuation*/
           (letter >= 0x3008 && letter <= 0x3020) ||    /*CJK brackets*/
           (letter >= 0xE000 && letter <= 0xF8FF) ||    /*Private use, e.g. `LV_SYMBOL_...`*/
           (letter >= 0x1F000 && letter <= 0x1FAFF);    /*Emojis*/
}

static uint32_t get_txt_len(const char * txt, uint32_t max_len, uint32_t * byte_len)
{
    uint32_t len = 0;
    uint32_t i   = 0;

    while(i < max_len) {
        uint32_t next = i;
        if(lv_text_encoded_next(txt, &next) == 0 || next > max_len) break;
        i = next;
        len++;
    }

    if(byte_len) *byte_len = i;

    return len;
}

static void fill_pos_conv(uint16_t * out, uint16_t len, uint16_t index)
{
    uint16_t i;
    for(i = 0; i < len; i++) {
        out[i] = SET_RTL_POS(index, false);
        index++;
    }
}

static lv_base_dir_t get_next_run(lv_bidi_ctx_t * ctx, const char * txt, lv_base_dir_t base_dir, uint32_t max_len,
                                  uint32_t * len,
                                  uint16_t  * pos_conv_len)
{
    uint32_t i = 0;
    uint32_t letter;

    uint16_t pos_conv_i = 0;

    letter = lv_text_encoded_next(txt, NULL);
    lv_base_dir_t dir = lv_bidi_get_letter_dir(letter);
    if(dir == LV_BASE_DIR_NEUTRAL)  dir = bracket_process(ctx, txt, 0, max_len, letter, base_dir);

    /*Find the first strong char. Skip the neutrals*/
    while(dir == LV_BASE_DIR_NEUTRAL || dir == LV_BASE_DIR_WEAK) {
        letter = lv_text_encoded_next(txt, &i);

        pos_conv_i++;
        dir = lv_bidi_get_letter_dir(letter);
        if(dir == LV_BASE_DIR_NEUTRAL)  dir = bracket_process(ctx, txt, i, max_len, letter, base_dir);

        if(dir == LV_BASE_DIR_LTR || dir == LV_BASE_DIR_RTL)  break;

        if(i >= max_len || txt[i] == '\0' || txt[i] == '\n' || txt[i] == '\r') {
            *len = i;
            *pos_conv_len = pos_conv_i;
            return base_dir;
        }
    }

    lv_base_dir_t run_dir = dir;

    uint32_t i_prev = i;
    uint32_t i_last_strong = i;
    uint16_t pos_conv_i_prev = pos_conv_i;
    uint16_t pos_conv_i_last_strong = pos_conv_i;

    /*Find the next char which has different direction*/
    lv_base_dir_t next_dir = base_dir;
    while(i_prev < max_len && txt[i] != '\0' && txt[i] != '\n' && txt[i] != '\r') {
        letter = lv_text_encoded_next(txt, &i);
        pos_conv_i++;
        next_dir  = lv_bidi_get_letter_dir(letter);
        if(next_dir == LV_BASE_DIR_NEUTRAL)  next_dir = bracket_process(ctx, txt, i, max_len, letter, base_dir);

        if(next_dir == LV_BASE_DIR_WEAK) {
            if(run_dir == LV_BASE_DIR_RTL) {
                if(base_dir == LV_BASE_DIR_RTL) {
                    next_dir = LV_BASE_DIR_LTR;
                }
            }
        }

        /*New dir found?*/
        if((next_dir == LV_BASE_DIR_RTL || next_dir == LV_BASE_DIR_LTR) && next_dir != run_dir) {
            /*Include neutrals if `run_dir == base_dir`*/
            if(run_dir == base_dir) {
                *len = i_prev;
                *pos_conv_len = pos_conv_i_prev;
            }
            /*Exclude neutrals if `run_dir != base_dir`*/
            else {
                *len = i_last_strong;
                *pos_conv_len = pos_conv_i_last_strong;
            }

            return run_dir;
        }

        if(next_dir != LV_BASE_DIR_NEUTRAL) {
            i_last_strong = i;
            pos_conv_i_last_strong = pos_conv_i;
        }

        i_prev = i;
        pos_conv_i_prev = pos_conv_i;
    }

    /*Handle end of of string. Apply `base_dir` on trailing neutrals*/

    /*Include neutrals if `run_dir == base_dir`*/
    if(run_dir == base_dir) {
        *len = i_prev;
        *pos_conv_len = pos_conv_i_prev;
    }
    /*Exclude neutrals if `run_dir != base_dir`*/
    else {
        *len = i_last_strong;
        *pos_conv_len = pos_conv_i_last_strong;
    }

    return run_dir;
}

static void rtl_reverse(char * dest, const char * src, uint32_t len, uint16_t * pos_conv_out, uint16_t pos_conv_rd_base,
                        uint16_t pos_conv_len)
{
    uint32_t i = len;
    uint32_t wr = 0;
    uint16_t pos_conv_i = pos_conv_len;
    uint16_t pos_conv_wr = 0;

    while(i) {
        uint32_t letter = lv_text_encoded_prev(src, &i);
        uint16_t pos_conv_letter = --pos_conv_i;

        /*Keep weak letters (numbers) as LTR*/
        if(lv_bidi_letter_is_weak(letter)) {
            uint32_t last_weak = i + lv_text_encoded_size(&src[i]);
            uint32_t first_weak = i;
            uint16_t pos_conv_last_weak = pos_conv_i;
            uint16_t pos_conv_first_weak = pos_conv_i;
            uint32_t next_letter = letter;  /*The letter after `letter`, already part of the number*/
            while(i) {
                letter = lv_text_encoded_prev(src, &i);
                pos_conv_i--;

                /*No need to call `char_change_to_pair` because there not such chars here*/

                /*Finish on non-weak char*/
                /*but treat number and currency related chars as weak*/
                if(lv_bidi_letter_is_weak(letter) == false && letter != '.' && letter != ',' && letter != '$' && letter != '%' &&
                   lv_bidi_is_digit_separator(src, i, letter, next_letter) == false) {
                    lv_text_encoded_next(src, &i);   /*Rewind one letter*/
                    pos_conv_i++;
                    first_weak = i;
                    pos_conv_first_weak = pos_conv_i;
                    break;
                }
                next_letter = letter;
            }
            if(i == 0) {
                first_weak = 0;
                pos_conv_first_weak = 0;
            }

            if(dest) lv_memcpy(&dest[wr], &src[first_weak], last_weak - first_weak);
            if(pos_conv_out) fill_pos_conv(&pos_conv_out[pos_conv_wr], pos_conv_last_weak - pos_conv_first_weak + 1,
                                               pos_conv_rd_base + pos_conv_first_weak);
            wr += last_weak - first_weak;
            pos_conv_wr += pos_conv_last_weak - pos_conv_first_weak + 1;
        }

        /*Simply store in reversed order*/
        else {
            uint32_t letter_size = lv_text_encoded_size((const char *)&src[i]);

            if(wr + letter_size > len) break;

            /*Swap arithmetical symbols*/
            if(letter_size == 1) {
                uint32_t new_letter = lv_bidi_get_mirrored(letter);
                if(dest) dest[wr] = (uint8_t)new_letter;
                if(pos_conv_out) pos_conv_out[pos_conv_wr] = SET_RTL_POS(pos_conv_rd_base + pos_conv_letter, true);
                wr++;
                pos_conv_wr++;
            }
            /*Just store the letter*/
            else {
                if(dest) lv_memcpy(&dest[wr], &src[i], letter_size);
                if(pos_conv_out) pos_conv_out[pos_conv_wr] = SET_RTL_POS(pos_conv_rd_base + pos_conv_i, true);
                wr += letter_size;
                pos_conv_wr++;
            }
        }
    }
}

static lv_base_dir_t bracket_process(lv_bidi_ctx_t * ctx, const char * txt, uint32_t next_pos, uint32_t len,
                                     uint32_t letter,
                                     lv_base_dir_t base_dir)
{
    lv_base_dir_t bracket_dir = LV_BASE_DIR_NEUTRAL;

    uint8_t i;
    /*Is the letter an opening bracket?*/
    for(i = 0; bracket_left[i] != '\0'; i++) {
        if(bracket_left[i] == letter) {
            /*If so find its matching closing bracket.
             *If a char with base dir. direction is found then the brackets will have `base_dir` direction*/
            uint32_t txt_i = next_pos;
            while(txt_i < len) {
                uint32_t letter_next = lv_text_encoded_next(txt, &txt_i);
                if(letter_next == bracket_right[i]) {
                    /*Closing bracket found*/
                    break;
                }
                else {
                    /*Save the dir*/
                    lv_base_dir_t letter_dir = lv_bidi_get_letter_dir(letter_next);
                    if(letter_dir == base_dir) {
                        bracket_dir = base_dir;
                    }
                }
            }

            /*There were no matching closing bracket*/
            if(txt_i > len)  return LV_BASE_DIR_NEUTRAL;

            /*There where a strong char with base dir in the bracket so the dir is found.*/
            if(bracket_dir != LV_BASE_DIR_NEUTRAL && bracket_dir != LV_BASE_DIR_WEAK) break;

            /*If there were no matching strong chars in the brackets then check the previous chars*/
            txt_i = next_pos;
            if(txt_i) lv_text_encoded_prev(txt, &txt_i);
            while(txt_i > 0) {
                uint32_t letter_next = lv_text_encoded_prev(txt, &txt_i);
                lv_base_dir_t letter_dir = lv_bidi_get_letter_dir(letter_next);
                if(letter_dir == LV_BASE_DIR_LTR || letter_dir == LV_BASE_DIR_RTL) {
                    bracket_dir = letter_dir;
                    break;
                }
            }

            /*There where a previous strong char which can be used*/
            if(bracket_dir != LV_BASE_DIR_NEUTRAL) break;

            /*There were no strong chars before the bracket, so use the base dir.*/
            if(txt_i == 0) bracket_dir = base_dir;

            break;
        }
    }

    /*The letter was an opening bracket*/
    if(bracket_left[i] != '\0') {

        if(bracket_dir == LV_BASE_DIR_NEUTRAL || ctx->br_stack_p == LV_BIDI_BRACKET_DEPTH) return LV_BASE_DIR_NEUTRAL;

        ctx->br_stack[ctx->br_stack_p].bracket_pos = i;
        ctx->br_stack[ctx->br_stack_p].dir = bracket_dir;

        ctx->br_stack_p++;
        return bracket_dir;
    }
    else if(ctx->br_stack_p > 0) {
        /*Is the letter a closing bracket of the last opening?*/
        if(letter == bracket_right[ctx->br_stack[ctx->br_stack_p - 1].bracket_pos]) {
            bracket_dir = ctx->br_stack[ctx->br_stack_p - 1].dir;
            ctx->br_stack_p--;
            return bracket_dir;
        }
    }

    return LV_BASE_DIR_NEUTRAL;
}

#endif /*LV_TYPESETTING_HAS_BIDI*/
