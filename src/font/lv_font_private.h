/**
 * @file lv_font_private.h
 *
 */

#ifndef LV_FONT_PRIVATE_H
#define LV_FONT_PRIVATE_H

#ifdef __cplusplus
extern "C" {
#endif

/*********************
 *      INCLUDES
 *********************/
#include "../lvgl_public.h"

/*********************
 *      DEFINES
 *********************/

/**********************
 *      TYPEDEFS
 **********************/

/**********************
 * GLOBAL PROTOTYPES
 **********************/

/**
 * Compare two glyphs to use them as a key in a cache.
 * @param font_lhs      font of the first glyph
 * @param glyph_id_lhs  ID of the first glyph in its font
 * @param font_rhs      font of the second glyph
 * @param glyph_id_rhs  ID of the second glyph in its font
 * @return              0: they are the same; 1 or -1: they are different
 */
int32_t lv_font_glyph_compare(const lv_font_t * font_lhs, uint32_t glyph_id_lhs,
                              const lv_font_t * font_rhs, uint32_t glyph_id_rhs);

/*
 * Internal implementation of @ref lv_font_get_glyph_box
 */
void lv_font_get_glyph_box_internal(const lv_font_t * font, uint32_t glyph_id, lv_font_glyph_box_t * box);

/*
 * Internal implementation of @ref lv_font_get_glyph_bitmap
 */
const void * lv_font_get_glyph_bitmap_internal(const lv_font_t * font, uint32_t glyph_id, lv_font_bitmap_dsc_t * dsc,
                                               const lv_draw_buf_interface_t * ifc);

/*
 * Internal implementation of @ref lv_font_get_glyph_static_bitmap
 */
const void * lv_font_get_glyph_static_bitmap_internal(const lv_font_t * font, uint32_t glyph_id);

/*
 * Internal implementation of @ref lv_font_glyph_release_draw_data
 */
void lv_font_glyph_release_draw_data_internal(const lv_font_t * font, lv_font_bitmap_dsc_t * dsc);

/*
 * Internal implementation of @ref lv_font_get_character_glyph
 */
bool lv_font_get_character_glyph_internal(const lv_font_t * font, lv_font_character_glyph_t * out, uint32_t character,
                                          uint32_t character_next);

/*
 * Internal implementation of @ref lv_font_get_glyph_width
 */
uint16_t lv_font_get_glyph_width_internal(const lv_font_t * font, uint32_t character, uint32_t character_next);

/*
 * Internal implementation of @ref lv_font_get_line_height
 */
static inline int32_t lv_font_get_line_height_internal(const lv_font_t * font)
{
    LV_ASSERT(font);
    return font->line_height;
}

/*
 * Internal implementation of @ref lv_font_has_static_bitmap_internal
 */
static inline bool lv_font_has_static_bitmap_internal(const lv_font_t * font)
{
    LV_ASSERT(font);
    return font->static_bitmap;
}

/**********************
 *      MACROS
 **********************/

#ifdef __cplusplus
} /*extern "C"*/
#endif

#endif /*LV_FONT_PRIVATE_H*/

