/**
 * @file lv_typesetting_line_cache.h
 * Remembers where the lines of a text start, so that the visible lines of a long text can be found quickly.
 */

#ifndef LV_TYPESETTING_LINE_CACHE_H
#define LV_TYPESETTING_LINE_CACHE_H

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

/** What is remembered about a line*/
typedef struct {
    uint32_t text_start;    /**< Byte index of the first character of the line*/
    int32_t width;          /**< Width in px without the spaces at the end*/
} lv_typesetting_cached_line_t;

struct _lv_typesetting_line_cache_t {
    lv_typesetting_cached_line_t * lines;   /**< All the lines of the text*/
    uint32_t line_cnt;                      /**< Number of lines. 0: the cache is not valid*/
    const lv_font_t * font;                 /**< The font the lines were made with*/
    lv_typesetting_attributes_t attributes; /**< The attributes the lines were made with*/
};

/**********************
 * GLOBAL PROTOTYPES
 **********************/

/**
 * Create an empty cache
 * @return              the new cache or NULL if out of memory
 */
lv_typesetting_line_cache_t * lv_typesetting_line_cache_create(void);

/**
 * Delete a cache
 * @param cache         @nullable the cache to delete
 */
void lv_typesetting_line_cache_delete(lv_typesetting_line_cache_t * cache);

/**
 * Drop the lines. Has to be called when the text has changed.
 * @param cache         @nullable the cache
 */
void lv_typesetting_line_cache_invalidate(lv_typesetting_line_cache_t * cache);

/**
 * Find the lines of a text again if the cache is not valid or was made with other attributes
 * @param cache         the cache
 * @param text          the text
 * @param font          the font of the text
 * @param attributes    describes how to lay out the text
 * @return              LV_RESULT_OK: the cache can be used; LV_RESULT_INVALID: out of memory
 */
lv_result_t lv_typesetting_line_cache_update(lv_typesetting_line_cache_t * cache, const char * text,
                                             const lv_font_t * font, const lv_typesetting_attributes_t * attributes);

/**
 * Tell whether the lines are the same as `lv_typesetting_shape_line()` would give
 * @param cache         @nullable the cache
 * @param font          the font of the text
 * @param attributes    describes how to lay out the text
 * @return              true: the cache can be used
 */
bool lv_typesetting_line_cache_is_valid(const lv_typesetting_line_cache_t * cache, const lv_font_t * font,
                                        const lv_typesetting_attributes_t * attributes);

/**
 * Get the size of the text. The cache must be valid.
 * @param cache         the cache
 * @param size          store the size here
 */
void lv_typesetting_line_cache_get_size(const lv_typesetting_line_cache_t * cache, lv_point_t * size);

/**
 * Get which line has a character. The cache must be valid.
 * @param cache         the cache
 * @param text_index    byte index of the character
 * @return              index of the line
 */
uint32_t lv_typesetting_line_cache_find(const lv_typesetting_line_cache_t * cache, uint32_t text_index);

/**********************
 *      MACROS
 **********************/

#ifdef __cplusplus
} /*extern "C"*/
#endif

#endif /*LV_TYPESETTING_LINE_CACHE_H*/
