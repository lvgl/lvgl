/**
 * @file lv_draw_label_private.h
 *
 */

#ifndef LV_DRAW_LABEL_PRIVATE_H
#define LV_DRAW_LABEL_PRIVATE_H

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

struct _lv_draw_glyph_dsc_t {
    /** Depends on `format` field, it could be image source or draw buf of bitmap or vector data. */
    const void * glyph_data;
    lv_font_glyph_format_t format;     /**< Tells how to draw the glyph. NONE: draw a placeholder */
    const lv_area_t * glyph_coords;    /**< Where to draw the bounding box of the glyph */
    const lv_area_t * bg_coords;       /**< Area of the character with the line height, e.g. to draw its background */
    const lv_font_t * font;            /**< The font that has the glyph. NULL if no font has it */
    uint32_t glyph_id;                 /**< ID of the glyph in `font` */
    const lv_font_glyph_box_t * glyph_box; /**< Size, position and format of the glyph */
    lv_font_bitmap_dsc_t * bitmap_dsc; /**< Pass it to `lv_font_get_glyph_bitmap()` to get the bitmap */
    lv_color_t color;                  /**< Color of the glyph */
    lv_opa_t opa;                      /**< Opacity of the glyph */
    lv_color_t outline_stroke_color;   /**< Color of the line drawn around the glyph. Only for vector glyphs */
    lv_opa_t outline_stroke_opa;       /**< Opacity of the line drawn around the glyph */
    int32_t outline_stroke_width;      /**< Width of the line drawn around the glyph. 0: no line */
    int32_t rotation;                  /**< Rotation in 0.1 degree unit */
    lv_point_t pivot;         /**< Rotation pivot point associated with total glyph including line_height */

    /** Reused for all the glyphs through `bitmap_dsc->draw_buf`. Don't use it directly, use `glyph_data` instead.
     * The draw unit has to destroy it after the last glyph. */
    lv_draw_buf_t * shared_draw_buf;
};

/** Draws one glyph of a label, see `lv_draw_unit_draw_glyph_internal()` for the parameters*/
typedef void (*lv_draw_label_glyph_cb_t)(lv_layer_t * layer, const lv_area_t * clip_area, lv_draw_glyph_dsc_t * dsc,
                                         const lv_point_t * pos, const lv_font_t * base_font,
                                         lv_draw_glyph_cb_t cb, void * user_data);

/**********************
 * GLOBAL PROTOTYPES
 **********************/

/**
 * Same as `lv_draw_unit_draw_letter` but without argument checks.
 * @param layer         the target layer
 * @param clip_area     the clip area
 * @param dsc           pointer to the glyph descriptor
 * @param pos           position of the letter
 * @param font          the font of the letter
 * @param letter        the Unicode code point of the letter
 * @param cb            callback to render the glyph
 * @param user_data     passed to cb as is
 */
void lv_draw_unit_draw_letter_internal(lv_layer_t * layer, const lv_area_t * clip_area, lv_draw_glyph_dsc_t * dsc,
                                       const lv_point_t * pos, const lv_font_t * font, uint32_t letter,
                                       lv_draw_glyph_cb_t cb, void * user_data);

/**
 * Draw the character or the glyph of a letter descriptor.
 * @param layer         the target layer
 * @param clip_area     the clip area
 * @param dsc           pointer to the glyph descriptor. Its font and glyph ID are set by this function.
 * @param letter_dsc    the letter to draw
 * @param coords        the coordinates which the draw unit got for the letter
 * @param cb            callback to render the glyph
 * @param user_data     passed to cb as is
 */
void lv_draw_unit_draw_letter_dsc_internal(lv_layer_t * layer, const lv_area_t * clip_area, lv_draw_glyph_dsc_t * dsc,
                                           const lv_draw_letter_dsc_t * letter_dsc, const lv_area_t * coords,
                                           lv_draw_glyph_cb_t cb, void * user_data);

/**
 * Draw the glyph set in `dsc->font` and `dsc->glyph_id`.
 * @param layer         the target layer
 * @param clip_area     the clip area
 * @param dsc           pointer to the glyph descriptor. If `dsc->font` is NULL a placeholder is drawn.
 * @param pos           position of the glyph
 * @param base_font     the font whose line height and base line position the glyph
 * @param cb            callback to render the glyph
 * @param user_data     passed to cb as is
 */
void lv_draw_unit_draw_glyph_internal(lv_layer_t * layer, const lv_area_t * clip_area, lv_draw_glyph_dsc_t * dsc,
                                      const lv_point_t * pos, const lv_font_t * base_font,
                                      lv_draw_glyph_cb_t cb, void * user_data);

/**
 * Same as `lv_draw_label_iterate_characters` but the glyphs are drawn by a custom function
 * instead of `lv_draw_unit_draw_glyph_internal`.
 * @param layer         the target layer
 * @param clip_area     the clip area
 * @param dsc           pointer to draw descriptor
 * @param coords        coordinates of the label
 * @param glyph_cb      called for each glyph. It gets `cb` and `user_data` too.
 * @param cb            called directly to fill the background of the selection and to draw the lines of the decoration
 * @param user_data     passed to the callbacks as is
 */
void lv_draw_label_iterate_glyphs_internal(lv_layer_t * layer, const lv_area_t * clip_area,
                                           const lv_draw_label_dsc_t * dsc, const lv_area_t * coords,
                                           lv_draw_label_glyph_cb_t glyph_cb, lv_draw_glyph_cb_t cb, void * user_data);

/**********************
 *      MACROS
 **********************/

#ifdef __cplusplus
} /*extern "C"*/
#endif

#endif /*LV_DRAW_LABEL_PRIVATE_H*/
