/**
 * @file lv_font.h
 *
 */

#ifndef LV_FONT_H
#define LV_FONT_H

#ifdef __cplusplus
extern "C" {
#endif

/*********************
 *      INCLUDES
 *********************/
#include "../config/lv_conf_internal.h"
#include "../lv_types.h"
#include "lv_symbol_def.h"
#include "../draw/lv_draw_buf.h"
#include "../core/lv_area.h"

/*********************
 *      DEFINES
 *********************/

/** The glyph of a character that is known by the font but has nothing to draw. E.g. a control character.*/
#define LV_FONT_GLYPH_ID_NONE UINT32_MAX

/**********************
 *      TYPEDEFS
 **********************/

/*------------------
 * General types
 *-----------------*/

/** The font format.*/
typedef enum {
    LV_FONT_GLYPH_FORMAT_NONE   = 0, /**< Maybe not visible*/

    /**< Legacy simple formats*/
    LV_FONT_GLYPH_FORMAT_A1     = 0x01, /**< 1 bit per pixel*/
    LV_FONT_GLYPH_FORMAT_A2     = 0x02, /**< 2 bit per pixel*/
    LV_FONT_GLYPH_FORMAT_A3     = 0x03, /**< 3 bit per pixel*/
    LV_FONT_GLYPH_FORMAT_A4     = 0x04, /**< 4 bit per pixel*/
    LV_FONT_GLYPH_FORMAT_A8     = 0x08, /**< 8 bit per pixel*/

    LV_FONT_GLYPH_FORMAT_IMAGE  = 0x19, /**< Image format*/

    /**< Advanced formats*/
    LV_FONT_GLYPH_FORMAT_VECTOR = 0x1A, /**< Vectorial format*/
    LV_FONT_GLYPH_FORMAT_SVG    = 0x1B, /**< SVG format*/
    LV_FONT_GLYPH_FORMAT_CUSTOM = 0xFF, /**< Custom format*/
} lv_font_glyph_format_t;


/** Tells which glyph belongs to a character and how wide it is. It's used to measure and lay out texts.*/
typedef struct {
    const lv_font_t * resolved_font;  /**< Pointer to a font where the glyph was actually found after handling fallbacks*/
    uint32_t glyph_id;  /**< Identifies the glyph in `resolved_font`. In TTF fonts it's the glyph index of the TTF file*/
    uint16_t adv_w;     /**< The glyph needs this space. Draw the next glyph after this width.*/
    uint8_t is_placeholder: 1;      /**< Glyph is missing. But placeholder will still be displayed*/
} lv_font_character_glyph_t;

/** Size, position and format of the image of a glyph. It's used to prepare for drawing the glyph.*/
typedef struct {
    lv_font_glyph_format_t format;  /**< Format of the image*/
    uint16_t box_w;                 /**< Width of the image in pixels*/
    uint16_t box_h;                 /**< Height of the image in pixels*/
    int16_t ofs_x;                  /**< Distance of the image's left side from the pen position*/
    int16_t ofs_y;                  /**< Distance of the image's bottom from the base line (< 0: below the base line)*/
    uint16_t stride;                /**< Bytes in each line of the raw bitmap. 0: no padding at the end of the lines*/
} lv_font_glyph_box_t;

/** Used to get the image of a glyph. Initialize it to zero, and set the fields marked with "Set by the caller".*/
typedef struct {
    /** Set by the caller to a buffer with `box_w` x `box_h` size where the font can render the glyph.
     * Can be NULL if the font returns its own data. @nullable */
    lv_draw_buf_t * draw_buf;

    void * cache_entry;     /**< Set by the font if the glyph has to be released after drawing. Used by the font's cache*/

    /** Set by the caller. True: get the bitmap as it is stored in the font, e.g. in A4 format.
     * False: get an A8 or ARGB8888 image, or the data of the not bitmap formats*/
    bool raw;
} lv_font_bitmap_dsc_t;

/** The TTF file a font is made from. Set the defaults with `lv_font_ttf_src_init()`*/
typedef struct {
    const char * path;          /**< Path of the file, or NULL if the font is in the memory*/
    bool is_os_path;            /**< true: open `path` with the OS; false: open it with `lv_fs`*/
    const void * data;          /**< The file in the memory, or NULL if `path` is set*/
    size_t data_size;           /**< Size of `data` in bytes*/
    uint32_t face_index;        /**< Index of the font in the file*/
    uint32_t size;              /**< Font size in pixels*/
    int32_t weight;             /**< Weight of a variable font, or 0 to use the default*/
} lv_font_ttf_src_t;

/** The bitmaps might be upscaled by 3 to achieve subpixel rendering.*/
typedef enum {
    LV_FONT_SUBPX_NONE,
    LV_FONT_SUBPX_HOR,
    LV_FONT_SUBPX_VER,
    LV_FONT_SUBPX_BOTH,
} lv_font_subpx_t;

/** Adjust letter spacing for specific character pairs.*/
typedef enum {
    LV_FONT_KERNING_NORMAL,
    LV_FONT_KERNING_NONE,
} lv_font_kerning_t;

/** Describe the properties of a font*/
struct _lv_font_t {
    const void * dsc;               /**< Store implementation specific or run_time data or caching here*/
    const lv_font_t * fallback;     /**< Fallback font for missing glyph. Resolved recursively */
    void * user_data;               /**< Custom user data for font.*/
    void * typeset_data;            /**< Data of the typesetting engine. Set by `lv_typesetting_engine_init_font()`*/

    /** Tell which glyph belongs to a character. Used to measure and lay out texts.
     *
     * Fills the ID and the advance width of the glyph corresponding to `character` in `font`.
     * `character_next` is provided for kerning. The implementation may adjust `out->adv_w`
     * based on the following character. Pass 0 if there is no next character.
     *
     * @param font              the font to query
     * @param out               store the result here. `resolved_font` is set by the caller.
     * @param character         Unicode code point of the character to look up
     * @param character_next    Unicode code point of the following character, or 0 if none
     * @return                  true if the glyph was found, false otherwise
     */
    bool (*get_character_glyph)(const lv_font_t * font, lv_font_character_glyph_t * out,
                                uint32_t character, uint32_t character_next);

    /** Get the size, position and format of a glyph, without rendering it. Used to prepare for drawing.
     *
     * The glyph is identified only by its ID, as it might come from a text shaping library
     * and not from `get_character_glyph`.
     *
     * @param font          the font that has the glyph
     * @param glyph_id      ID of the glyph in `font`
     * @param box           store the result here. All fields are zero when it's called.
     *                      Leave it like that if there is nothing to draw.
     */
    void (*get_glyph_box)(const lv_font_t * font, uint32_t glyph_id, lv_font_glyph_box_t * box);

    /** Get the draw data of a glyph from a font. Used to draw the glyph.
      *
      * The draw data is an opaque pointer. Its concrete type and interpretation depend on
      * the format returned by `get_glyph_box`, and on `dsc->raw`.
      *
      * For legacy bitmap formats (e.g. A1/A2/A3/A4/A8), the implementation may either:
      *  - decode/decompress into the caller-provided `dsc->draw_buf` and return a pointer to
      *    that draw buffer (typically an `lv_draw_buf_t *`), or
      *  - return a pointer to font-internal bitmap storage.
      *
      * For non-bitmap formats (e.g. `LV_FONT_GLYPH_FORMAT_IMAGE`, vector/outline/SVG,
      * or custom formats), the implementation typically ignores `dsc->draw_buf` and returns
      * a format-specific object (such as an image source or `lv_vector_path_t *`).
      *
      * The caller must always treat the return value as the authoritative glyph draw
      * data and interpret it according to the format. Do not assume the data was
      * written into `dsc->draw_buf` or that it is always an alpha bitmap. The returned
      * pointer is only valid until `release_glyph` is called.
      *
      * @param font          the font that has the glyph
      * @param glyph_id      ID of the glyph in `font`
      * @param dsc           the buffer to render to, and whether the raw bitmap is needed.
      *                      `dsc->cache_entry` may be set by this call to track an internal
      *                      cache entry that must later be released via `release_glyph`.
      * @param ifc           the interface to create the glyph's draw buffer with, if the
      *                      implementation creates one.
      * @return              pointer to glyph draw data appropriate for the format of the glyph,
      *                      or NULL on failure
      */
    const void * (*get_glyph_bitmap)(const lv_font_t * font, uint32_t glyph_id, lv_font_bitmap_dsc_t * dsc,
                                     const lv_draw_buf_interface_t * ifc);

    /** Release any resources acquired during `get_glyph_bitmap`.
     *
     * Must be called after the glyph bitmap is no longer needed. Releases any internal
     * cache entry stored in `dsc->cache_entry` by the font implementation.
     * Calling this with a `dsc` whose `cache_entry` is NULL must be treated as a no-op.
     *
     * @param font          the font that owns the glyph
     * @param dsc           bitmap descriptor to release
     */
    void (*release_glyph)(const lv_font_t * font, lv_font_bitmap_dsc_t * dsc);

    /*Pointer to the font in a font pack (must have the same line height)*/
    int32_t line_height;            /**< The real line height where any text fits*/
    int32_t base_line;              /**< Base line measured from the bottom of the line_height*/
    int32_t cap_height;             /**< Cap height of the font*/
    int32_t x_height;               /**< x-height of the font*/

    uint8_t subpx   : 2;            /**< An element of `lv_font_subpx_t`*/
    uint8_t kerning : 1;            /**< An element of `lv_font_kerning_t`*/
    uint8_t static_bitmap : 1;      /**< The font will be used as static bitmap */

    int8_t underline_position;      /**< Distance between the top of the underline and base line (< 0 means below the base line)*/
    int8_t underline_thickness;     /**< Thickness of the underline*/
};

struct _lv_font_class_t {
    lv_font_t * (*create_cb)(const lv_font_info_t * info, const void * src); /**< Font creation callback function*/
    void (*delete_cb)(lv_font_t * font);    /**< Font deletion callback function*/
    void * (*dup_src_cb)(const void * src); /**< Font source duplication callback function*/
    void (*free_src_cb)(void * src);        /**< Font source free callback function*/
};

struct _lv_font_info_t {
    const char * name;               /**< Font name, used to distinguish different font resources*/
    const lv_font_class_t * class_p; /**< Font backend implementation*/
    uint32_t size;                   /**< Font size in pixel*/
    uint32_t render_mode;            /**< Font rendering mode, see `lv_freetype_font_render_mode_t`*/
    uint32_t style;                  /**< Font style, see `lv_freetype_font_style_t`*/
    int32_t weight;                  /**< Font weight for variable fonts (range 1-2000, CSS-like values 100-900; 0 = default: 400 normal, 700 if bold style) */
    lv_font_kerning_t kerning;       /**< Font kerning, see `lv_font_kerning_t`*/
    uint32_t face_index;             /**< Face index in a font collection (e.g. TTC), 0 for single-face files*/
};

/**********************
 * GLOBAL PROTOTYPES
 **********************/

/**
 * Get the glyph and the advance width of a character. The fallback fonts are checked too.
 * @param font              pointer to font
 * @param out               store the result here
 * @param character         a Unicode code point
 * @param character_next    the next character after `character`. Used for kerning. 0: no next character
 * @return                  true: the glyph was found;
 *                          false: no font has the character, `out` describes the placeholder to draw
 */
bool lv_font_get_character_glyph(const lv_font_t * font, lv_font_character_glyph_t * out, uint32_t character,
                                 uint32_t character_next);

/**
 * Get the size, the position and the format of a glyph without rendering it.
 * @param font          the font that has the glyph, i.e. `resolved_font` of `lv_font_character_glyph_t`
 * @param glyph_id      ID of the glyph in `font`
 * @param box           store the result here. All fields are zero if there is nothing to draw.
 */
void lv_font_get_glyph_box(const lv_font_t * font, uint32_t glyph_id, lv_font_glyph_box_t * box);

/**
 * Return with the bitmap of a glyph.
 * If `dsc->raw` is false, it converts the normal fonts to A8 format in a draw_buf with
 * LV_DRAW_BUF_ALIGN and LV_DRAW_BUF_STRIDE_ALIGN
 * @param font          the font that has the glyph, i.e. `resolved_font` of `lv_font_character_glyph_t`
 * @param glyph_id      ID of the glyph in `font`
 * @param dsc           a bitmap descriptor initialized to zero.
 *                      Set `dsc->draw_buf` to a draw buffer that can be used to store the bitmap of the glyph.
 *                      Its size is given by `lv_font_get_glyph_box()`.
 *                      Fonts returning an image source do not use it.
 * @param ifc           the interface to create the glyph's draw buffer with. For a glyph drawn on a
 *                      display, use `lv_display_get_draw_buf_interface()`. If only the CPU reads it,
 *                      use `lv_draw_buf_get_cpu_interface()`.
 * @return              pointer to the glyph's data.
 *                      It can be a draw buffer for bitmap fonts or an image source for imgfonts.
 */
const void * lv_font_get_glyph_bitmap(const lv_font_t * font, uint32_t glyph_id, lv_font_bitmap_dsc_t * dsc,
                                      const lv_draw_buf_interface_t * ifc);


/**
 * Return the bitmap as it is. It works only if the font stores the bitmap in
 * a non-volatile memory.
 * @param font          the font that has the glyph, i.e. `resolved_font` of `lv_font_character_glyph_t`
 * @param glyph_id      ID of the glyph in `font`
 * @return              the bitmap as it is. It doesn't need to be released.
 */
const void * lv_font_get_glyph_static_bitmap(const lv_font_t * font, uint32_t glyph_id);

/**
 * Release the bitmap of a font.
 * @param font          the font passed to `lv_font_get_glyph_bitmap()`
 * @param dsc           the bitmap descriptor passed to `lv_font_get_glyph_bitmap()`
 */
void lv_font_glyph_release_draw_data(const lv_font_t * font, lv_font_bitmap_dsc_t * dsc);

/**
 * Get the width of a character's glyph with kerning
 * @param font              pointer to a font
 * @param character         a Unicode code point
 * @param character_next    the next character after `character`. Used for kerning
 * @return the width of the glyph
 */
uint16_t lv_font_get_glyph_width(const lv_font_t * font, uint32_t character, uint32_t character_next);

/**
 * Get the line height of a font. All characters fit into this height
 * @param font      pointer to a font
 * @return the height of a font
 */
int32_t lv_font_get_line_height(const lv_font_t * font);

/**
 * Configure the use of kerning information stored in a font
 * @param font    pointer to a font
 * @param kerning `LV_FONT_KERNING_NORMAL` (default) or `LV_FONT_KERNING_NONE`
 */
void lv_font_set_kerning(lv_font_t * font, lv_font_kerning_t kerning);

/**
 * Get the default font, defined by LV_FONT_DEFAULT
 * @return  return      pointer to the default font
 */
const lv_font_t * lv_font_get_default(void);

/**
 * Compare font information.
 * @param ft_info_1 font information 1.
 * @param ft_info_2 font information 2.
 * @return return true if the fonts are equal.
 */
bool lv_font_info_is_equal(const lv_font_info_t * ft_info_1, const lv_font_info_t * ft_info_2);

/**
 * Checks if a font has a static rendering bitmap.
 * @param font    pointer to a font
 * @return return true if the font has a bitmap generated for static rendering.
 */
bool lv_font_has_static_bitmap(const lv_font_t * font);

/**
 * Initialize a TTF source with its default values: no file, first font in the file, default weight
 * @param src           the TTF source to initialize
 */
void lv_font_ttf_src_init(lv_font_ttf_src_t * src);

/**********************
 *      MACROS
 **********************/

#define LV_FONT_DECLARE(font_name) LV_ATTRIBUTE_EXTERN_DATA extern const lv_font_t font_name;

#if LV_FONT_MONTSERRAT_8
LV_FONT_DECLARE(lv_font_montserrat_8)
#endif

#if LV_FONT_MONTSERRAT_10
LV_FONT_DECLARE(lv_font_montserrat_10)
#endif

#if LV_FONT_MONTSERRAT_12
LV_FONT_DECLARE(lv_font_montserrat_12)
#endif

#if LV_FONT_MONTSERRAT_14
LV_FONT_DECLARE(lv_font_montserrat_14)
#endif

#if LV_FONT_MONTSERRAT_16
LV_FONT_DECLARE(lv_font_montserrat_16)
#endif

#if LV_FONT_MONTSERRAT_18
LV_FONT_DECLARE(lv_font_montserrat_18)
#endif

#if LV_FONT_MONTSERRAT_20
LV_FONT_DECLARE(lv_font_montserrat_20)
#endif

#if LV_FONT_MONTSERRAT_22
LV_FONT_DECLARE(lv_font_montserrat_22)
#endif

#if LV_FONT_MONTSERRAT_24
LV_FONT_DECLARE(lv_font_montserrat_24)
#endif

#if LV_FONT_MONTSERRAT_26
LV_FONT_DECLARE(lv_font_montserrat_26)
#endif

#if LV_FONT_MONTSERRAT_28
LV_FONT_DECLARE(lv_font_montserrat_28)
#endif

#if LV_FONT_MONTSERRAT_30
LV_FONT_DECLARE(lv_font_montserrat_30)
#endif

#if LV_FONT_MONTSERRAT_32
LV_FONT_DECLARE(lv_font_montserrat_32)
#endif

#if LV_FONT_MONTSERRAT_34
LV_FONT_DECLARE(lv_font_montserrat_34)
#endif

#if LV_FONT_MONTSERRAT_36
LV_FONT_DECLARE(lv_font_montserrat_36)
#endif

#if LV_FONT_MONTSERRAT_38
LV_FONT_DECLARE(lv_font_montserrat_38)
#endif

#if LV_FONT_MONTSERRAT_40
LV_FONT_DECLARE(lv_font_montserrat_40)
#endif

#if LV_FONT_MONTSERRAT_42
LV_FONT_DECLARE(lv_font_montserrat_42)
#endif

#if LV_FONT_MONTSERRAT_44
LV_FONT_DECLARE(lv_font_montserrat_44)
#endif

#if LV_FONT_MONTSERRAT_46
LV_FONT_DECLARE(lv_font_montserrat_46)
#endif

#if LV_FONT_MONTSERRAT_48
LV_FONT_DECLARE(lv_font_montserrat_48)
#endif

#if LV_FONT_MONTSERRAT_28_COMPRESSED
LV_FONT_DECLARE(lv_font_montserrat_28_compressed)
#endif

#if LV_FONT_DEJAVU_16_PERSIAN_HEBREW
LV_FONT_DECLARE(lv_font_dejavu_16_persian_hebrew)
#endif

#if LV_FONT_SOURCE_HAN_SANS_SC_14_CJK
LV_FONT_DECLARE(lv_font_source_han_sans_sc_14_cjk)
#endif

#if LV_FONT_SOURCE_HAN_SANS_SC_16_CJK
LV_FONT_DECLARE(lv_font_source_han_sans_sc_16_cjk)
#endif

#if LV_FONT_UNSCII_8
LV_FONT_DECLARE(lv_font_unscii_8)
#endif

#if LV_FONT_UNSCII_16
LV_FONT_DECLARE(lv_font_unscii_16)
#endif

/*Declare the custom (user defined) fonts*/
#ifdef LV_FONT_CUSTOM_DECLARE
LV_FONT_CUSTOM_DECLARE
#endif

#ifdef __cplusplus
} /*extern "C"*/
#endif

#endif /*LV_FONT_H*/
