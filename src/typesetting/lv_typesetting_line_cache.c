/**
 * @file lv_typesetting_line_cache.c
 */

/*********************
 *      INCLUDES
 *********************/

#include "lv_typesetting_line_cache.h"
#include "../font/lv_font_private.h"

/*********************
 *      DEFINES
 *********************/

#define LINE_CAPACITY_MIN   16

/**********************
 *      TYPEDEFS
 **********************/

/**********************
 *  STATIC PROTOTYPES
 **********************/

static int32_t get_max_width(const lv_typesetting_attributes_t * attributes);

/**********************
 *  STATIC VARIABLES
 **********************/

/**********************
 *      MACROS
 **********************/

/**********************
 *   GLOBAL FUNCTIONS
 **********************/

lv_typesetting_line_cache_t * lv_typesetting_line_cache_create(void)
{
    return lv_malloc_zeroed(sizeof(lv_typesetting_line_cache_t));
}

void lv_typesetting_line_cache_delete(lv_typesetting_line_cache_t * cache)
{
    if(cache == NULL) return;

    lv_free(cache->lines);
    lv_free(cache);
}

void lv_typesetting_line_cache_invalidate(lv_typesetting_line_cache_t * cache)
{
    if(cache == NULL) return;

    lv_free(cache->lines);
    cache->lines = NULL;
    cache->line_cnt = 0;
}

lv_result_t lv_typesetting_line_cache_update(lv_typesetting_line_cache_t * cache, const char * text,
                                             const lv_font_t * font, const lv_typesetting_attributes_t * attributes)
{
    LV_ASSERT(cache != NULL);
    LV_ASSERT(text != NULL);
    LV_ASSERT(font != NULL);
    LV_ASSERT(attributes != NULL);

    if(lv_typesetting_line_cache_is_valid(cache, font, attributes)) return LV_RESULT_OK;

    lv_typesetting_line_cache_invalidate(cache);
    cache->font = font;
    cache->attributes = *attributes;

    lv_typesetting_cached_line_t * lines = NULL;
    uint32_t line_cnt = 0;
    uint32_t capacity = 0;

    lv_typesetting_shape_state_t ts;
    lv_typesetting_line_t line;
    lv_typesetting_shape_begin(&ts, text, font, attributes);
    while(lv_typesetting_shape_line(&ts, &line)) {
        if(line_cnt == capacity) {
            uint32_t capacity_new = LV_MAX(capacity * 2, LINE_CAPACITY_MIN);
            lv_typesetting_cached_line_t * lines_new = lv_realloc(lines, capacity_new * sizeof(lv_typesetting_cached_line_t));
            if(lines_new == NULL) {
                line_cnt = 0;
                break;
            }
            lines = lines_new;
            capacity = capacity_new;
        }
        lines[line_cnt].text_start = line.text_start;
        lines[line_cnt].width = line.width;
        line_cnt++;
    }

    /*It is false also if the typesetting itself was out of memory*/
    const bool is_complete = line_cnt > 0 && ts.pos >= ts.text_end;
    lv_typesetting_shape_end(&ts);

    if(!is_complete) {
        LV_LOG_WARN("Not enough memory to cache the lines of the text");
        lv_free(lines);
        return LV_RESULT_INVALID;
    }

    /*Free the unused part*/
    lv_typesetting_cached_line_t * lines_fit = lv_realloc(lines, line_cnt * sizeof(lv_typesetting_cached_line_t));
    cache->lines = lines_fit ? lines_fit : lines;
    cache->line_cnt = line_cnt;

    return LV_RESULT_OK;
}

bool lv_typesetting_line_cache_is_valid(const lv_typesetting_line_cache_t * cache, const lv_font_t * font,
                                        const lv_typesetting_attributes_t * attributes)
{
    LV_ASSERT(attributes != NULL);
    if(cache == NULL || cache->line_cnt == 0) return false;

    /*The alignment and the direction don't affect where the lines are broken*/
    const lv_typesetting_attributes_t * cached = &cache->attributes;
    const lv_text_flag_t flag_mask = LV_TEXT_FLAG_RECOLOR | LV_TEXT_FLAG_BREAK_ALL;
    return cache->font == font &&
           cached->letter_space == attributes->letter_space &&
           cached->line_space == attributes->line_space &&
           cached->text_length == attributes->text_length &&
           (cached->flags & flag_mask) == (attributes->flags & flag_mask) &&
           get_max_width(cached) == get_max_width(attributes);
}

void lv_typesetting_line_cache_get_size(const lv_typesetting_line_cache_t * cache, lv_point_t * size)
{
    LV_ASSERT(cache != NULL);
    LV_ASSERT(cache->line_cnt > 0);
    LV_ASSERT(size != NULL);

    size->x = 0;
    uint32_t i;
    for(i = 0; i < cache->line_cnt; i++) size->x = LV_MAX(size->x, cache->lines[i].width);

    const int64_t line_step = (int64_t)lv_font_get_line_height_internal(cache->font) + cache->attributes.line_space;
    size->y = (int32_t)LV_MIN(line_step * cache->line_cnt - cache->attributes.line_space, INT32_MAX);
}

uint32_t lv_typesetting_line_cache_find(const lv_typesetting_line_cache_t * cache, uint32_t text_index)
{
    LV_ASSERT(cache != NULL);
    LV_ASSERT(cache->line_cnt > 0);

    /*Find the last line which starts at or before the character*/
    uint32_t min = 0;
    uint32_t max = cache->line_cnt - 1;
    while(min < max) {
        uint32_t mid = (min + max + 1) / 2;
        if(cache->lines[mid].text_start <= text_index) min = mid;
        else max = mid - 1;
    }

    return min;
}

/**********************
 *   STATIC FUNCTIONS
 **********************/

/**
 * With some flags the text is never wrapped, whatever the width is
 */
static int32_t get_max_width(const lv_typesetting_attributes_t * attributes)
{
    if(attributes->flags & (LV_TEXT_FLAG_EXPAND | LV_TEXT_FLAG_FIT)) return LV_COORD_MAX;
    return LV_MIN(attributes->max_width, LV_COORD_MAX);
}
