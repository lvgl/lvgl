/**
 * @file lv_typesetting_harfbuzz_private.h
 *
 */

#ifndef LV_TYPESETTING_HARFBUZZ_PRIVATE_H
#define LV_TYPESETTING_HARFBUZZ_PRIVATE_H

#ifdef __cplusplus
extern "C" {
#endif

/*********************
 *      INCLUDES
 *********************/

#include "lv_typesetting_private.h"

#if LV_USE_TYPESETTING == LV_TYPESETTING_HARFBUZZ

#include "../osal/lv_os_private.h"

/*********************
 *      DEFINES
 *********************/

/** Make HarfBuzz use 1/64 pixels, like the `_64` fields of `lv_typesetting_glyph_t`*/
#define LV_HB_SCALE_SHIFT   6

/**********************
 *      TYPEDEFS
 **********************/

struct _lv_hb_face_t;

/*HarfBuzz's types. `hb.h` is not included, so that the users of `lvgl_private.h` don't need it.*/
struct hb_buffer_t;
struct hb_face_t;
struct hb_font_funcs_t;
struct hb_font_t;

/** `lv_font_t::typeset_data` of the fonts made from a TTF file*/
typedef struct {
    struct _lv_hb_face_t * face;    /**< The parsed TTF file. It can be shared with other fonts*/
    struct hb_font_t * hb_font;     /**< The face with the size and the weight of this font*/
} lv_hb_ttf_font_t;

/** The state of the HarfBuzz engine*/
struct _lv_typesetting_harfbuzz_t {
    lv_mutex_t lock;                /**< The draw threads can lay out texts too*/
    struct hb_buffer_t * buffer;    /**< HarfBuzz gets the text and returns the glyphs in it. Reused for all texts*/
    struct hb_font_funcs_t * character_funcs;   /**< To shape the fonts without a TTF file*/
    lv_ll_t faces;                  /**< The parsed TTF files, shared by the fonts with different sizes*/
    lv_ll_t character_fonts;        /**< The fonts without a TTF file. Built-in fonts are constant, so
                                      *  they can't store it in `typeset_data`*/
};

/**********************
 * GLOBAL PROTOTYPES
 **********************/

/**
 * Get the state of the engine
 * @return  the state
 */
struct _lv_typesetting_harfbuzz_t * lv_typesetting_engine_hb_get_state(void);

/**
 * Initialize the lists of the faces and fonts
 * @param state     the state of the engine
 */
void lv_typesetting_engine_hb_lists_init(struct _lv_typesetting_harfbuzz_t * state);

/**
 * Parse a TTF file, or get it from the list if another font has already parsed it. The caller has to hold the lock.
 * @param ttf_src   describes the TTF file
 * @return          the face or NULL if it can't be parsed
 */
struct _lv_hb_face_t * lv_typesetting_engine_hb_face_acquire(const lv_font_ttf_src_t * ttf_src);

/**
 * Tell that a font doesn't use the face anymore. The caller has to hold the lock.
 * @param face      the face
 */
void lv_typesetting_engine_hb_face_release(struct _lv_hb_face_t * face);

/**
 * Get the parsed TTF file
 * @param face      the face
 * @return          the HarfBuzz face
 */
struct hb_face_t * lv_typesetting_engine_hb_face_get(const struct _lv_hb_face_t * face);

/**
 * Create the functions which make HarfBuzz use `lv_font_t::get_character_glyph`
 * @return          the functions
 */
struct hb_font_funcs_t * lv_typesetting_engine_hb_character_funcs_create(void);

/**
 * Get the HarfBuzz font of a font. The caller has to hold the lock while using it.
 * @param font      any font
 * @return          the HarfBuzz font or NULL if out of memory. Without a TTF file its glyph IDs are the
 *                  Unicode characters
 */
struct hb_font_t * lv_typesetting_engine_hb_get_font(const lv_font_t * font);

/**
 * Forget a font without a TTF file. The caller has to hold the lock.
 * @param font      the font
 */
void lv_typesetting_engine_hb_character_font_remove(const lv_font_t * font);

/**
 * Forget all the fonts without a TTF file
 */
void lv_typesetting_engine_hb_character_font_remove_all(void);

/**********************
 *      MACROS
 **********************/

#endif /*LV_USE_TYPESETTING == LV_TYPESETTING_HARFBUZZ*/

#ifdef __cplusplus
} /*extern "C"*/
#endif

#endif /*LV_TYPESETTING_HARFBUZZ_PRIVATE_H*/
