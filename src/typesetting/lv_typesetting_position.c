/**
 * @file lv_typesetting_position.c
 * Size of a text, box of a character and character at a point.
 */

/*********************
 *      INCLUDES
 *********************/

#include "lv_typesetting_private.h"
#include "../font/lv_font_private.h"
#include "../misc/lv_bidi_private.h"

/*********************
 *      DEFINES
 *********************/

/**********************
 *      TYPEDEFS
 **********************/

/** Characters with common glyphs, e.g. a ligature. The fields ending with `_64` are in 1/64 pixels.*/
typedef struct {
    uint32_t text_start;    /**< Byte index of the first character in the text*/
    uint32_t text_end;      /**< Byte index of the end of the last character in the text*/
    int32_t x_64;           /**< Left side of the cluster from the start of the line*/
    int32_t width_64;       /**< With the letter space*/
    int32_t letter_space_64;/**< Letter space included in `width_64`*/
    const lv_typesetting_glyph_t * glyph;   /**< The only glyph of the cluster, or NULL if it has more glyphs*/
} cluster_t;

/** Goes through the clusters of a run in the order of the text*/
typedef struct {
    const lv_typesetting_shape_state_t * ts;    /**< The typesetting state which has the glyphs*/
    const lv_typesetting_run_t * run;           /**< The run to go through*/
    uint32_t glyph_index;                       /**< Index of the next glyph in the run, in the order of the text*/
    int32_t x_64;                               /**< Where the next cluster starts in 1/64 pixels: its left side, or
                                                 *   right side if the run is right to left*/
} cluster_iter_t;

/**********************
 *  STATIC PROTOTYPES
 **********************/

static void cluster_iter_init(cluster_iter_t * iter, const lv_typesetting_shape_state_t * ts,
                              const lv_typesetting_run_t * run);
static bool cluster_iter_next(cluster_iter_t * iter, cluster_t * cluster);
static void split_cluster(const char * text, const cluster_t * cluster, uint32_t text_index, bool is_rtl,
                          int32_t * x_64, int32_t * width_64);
static int32_t get_split_ofs_64(const cluster_t * cluster, int32_t unit_index, int32_t unit_cnt, bool is_rtl,
                                int32_t width_64);
static int32_t get_pixel_center_64(int32_t x);
static bool get_line_at(lv_typesetting_shape_state_t * ts, lv_typesetting_line_t * line, int32_t line_step, int32_t y);

/**********************
 *  STATIC VARIABLES
 **********************/

/**********************
 *      MACROS
 **********************/

/**********************
 *   GLOBAL FUNCTIONS
 **********************/

void lv_typesetting_get_size(lv_point_t * size, const char * text, const lv_font_t * font,
                             const lv_typesetting_attributes_t * attributes)
{
    LV_CHECK_ARG(size != NULL, return);
    lv_point_set(size, 0, 0);
    LV_CHECK_ARG(text != NULL, return);
    LV_CHECK_ARG(font != NULL, return);
    LV_CHECK_ARG(attributes != NULL, return);

    const int32_t line_height = lv_font_get_line_height_internal(font);

    lv_typesetting_shape_state_t ts;
    lv_typesetting_line_t line;
    int64_t height = 0;
    lv_typesetting_shape_begin(&ts, text, font, attributes);
    while(lv_typesetting_shape_line(&ts, &line)) {
        if(line.text_start > 0) height += attributes->line_space;
        height += line_height;
        size->x = LV_MAX(size->x, line.width);

        if(height > INT32_MAX) {
            LV_LOG_WARN("integer overflow while calculating text height");
            break;
        }
        size->y = (int32_t)height;
    }
    lv_typesetting_shape_end(&ts);
}

void lv_typesetting_get_character_box(lv_area_t * box, bool * is_rtl, const char * text, const lv_font_t * font,
                                      const lv_typesetting_attributes_t * attributes, uint32_t text_index)
{
    LV_CHECK_ARG(box != NULL, return);
    lv_area_set(box, 0, 0, -1, -1);
    if(is_rtl) *is_rtl = false;
    LV_CHECK_ARG(text != NULL, return);
    LV_CHECK_ARG(font != NULL, return);
    LV_CHECK_ARG(attributes != NULL, return);

    const int32_t line_height = lv_font_get_line_height_internal(font);

    lv_typesetting_shape_state_t ts;
    lv_typesetting_line_t line;
    int32_t y = 0;
    lv_typesetting_shape_begin(&ts, text, font, attributes);
    while(lv_typesetting_shape_line(&ts, &line)) {
        if(text_index < line.text_start + line.text_len || ts.finished) {
            lv_text_align_t align = attributes->align;
            lv_base_dir_t base_dir = ts.attributes.base_dir;
            lv_bidi_calculate_align_internal(&align, &base_dir, text, attributes->flags & LV_TEXT_FLAG_RECOLOR);

            lv_typesetting_character_pos_t pos;
            lv_typesetting_line_get_character_pos(&ts, &line, text_index, &pos);
            pos.x += lv_typesetting_align_line(align, attributes->max_width, line.width);
            lv_area_set(box, pos.x, y, pos.x + pos.width - 1, y + line_height - 1);
            if(is_rtl) *is_rtl = pos.is_rtl;
            break;
        }
        y += line_height + attributes->line_space;
    }
    lv_typesetting_shape_end(&ts);
}

uint32_t lv_typesetting_get_index_at(const char * text, const lv_font_t * font,
                                     const lv_typesetting_attributes_t * attributes, const lv_point_t * point,
                                     bool * is_rtl)
{
    if(is_rtl) *is_rtl = false;
    LV_CHECK_ARG(text != NULL, return 0);
    LV_CHECK_ARG(font != NULL, return 0);
    LV_CHECK_ARG(attributes != NULL, return 0);
    LV_CHECK_ARG(point != NULL, return 0);

    lv_typesetting_shape_state_t ts;
    lv_typesetting_line_t line;
    uint32_t text_index = 0;
    lv_typesetting_shape_begin(&ts, text, font, attributes);
    if(get_line_at(&ts, &line, lv_font_get_line_height_internal(font) + attributes->line_space, point->y)) {
        lv_text_align_t align = attributes->align;
        lv_base_dir_t base_dir = ts.attributes.base_dir;
        lv_bidi_calculate_align_internal(&align, &base_dir, text, attributes->flags & LV_TEXT_FLAG_RECOLOR);

        int32_t x = point->x - lv_typesetting_align_line(align, attributes->max_width, line.width);
        text_index = lv_typesetting_line_get_index_at(&ts, &line, x, is_rtl);
    }
    lv_typesetting_shape_end(&ts);

    return text_index;
}

void lv_typesetting_line_get_character_pos(const lv_typesetting_shape_state_t * ts, const lv_typesetting_line_t * line,
                                           uint32_t text_index, lv_typesetting_character_pos_t * pos)
{
    LV_ASSERT(ts != NULL);
    LV_ASSERT(line != NULL);
    LV_ASSERT(pos != NULL);

    const bool base_is_rtl = ts->attributes.base_dir == LV_BASE_DIR_RTL;
    int32_t x1_64 = 0;
    int32_t x2_64 = 0;
    pos->is_rtl = base_is_rtl;

    const uint32_t line_end = lv_typesetting_line_get_end(ts, line);
    if(text_index < line_end) text_index = lv_typesetting_get_unit_start(ts->text, text_index);

    uint32_t i;
    for(i = 0; i < ts->run_cnt; i++) {
        const lv_typesetting_run_t * run = &ts->runs[i];

        /*After the last character*/
        if(text_index >= line_end) {
            if(base_is_rtl) x1_64 = LV_MIN(x1_64, run->x_64);
            else x1_64 = LV_MAX(x1_64, run->x_64 + run->width_64);
            x2_64 = x1_64;
            continue;
        }

        if(text_index >= run->text_start + run->text_len) continue;

        /*In a hidden character (recolor command)*/
        if(text_index < run->text_start) {
            pos->is_rtl = run->is_rtl;
            x1_64 = run->is_rtl ? run->x_64 + run->width_64 : run->x_64;
            x2_64 = x1_64;
            break;
        }

        const uint32_t unit_end = lv_typesetting_get_next_cursor_pos(ts->text, text_index);
        int32_t left_64 = INT32_MAX;
        int32_t right_64 = INT32_MIN;
        cluster_t cluster;
        cluster_iter_t iter;
        cluster_iter_init(&iter, ts, run);
        while(cluster_iter_next(&iter, &cluster)) {
            if(cluster.text_end <= text_index) continue;
            if(cluster.text_start >= unit_end) break;

            int32_t x_64 = cluster.x_64;
            int32_t width_64 = cluster.width_64 - cluster.letter_space_64;
            split_cluster(ts->text, &cluster, text_index, run->is_rtl, &x_64, &width_64);
            left_64 = LV_MIN(left_64, x_64);
            right_64 = LV_MAX(right_64, x_64 + width_64);
        }

        pos->is_rtl = run->is_rtl;
        if(left_64 <= right_64) {
            x1_64 = left_64;
            x2_64 = right_64;
        }
        break;
    }

    /*Round the sides and not the width, so that there is no gap between the characters*/
    pos->x = lv_typesetting_64_to_px(x1_64);
    pos->width = lv_typesetting_64_to_px(x2_64) - pos->x;
}

uint32_t lv_typesetting_line_get_index_at(const lv_typesetting_shape_state_t * ts, const lv_typesetting_line_t * line,
                                          int32_t x, bool * is_rtl)
{
    LV_ASSERT(ts != NULL);
    LV_ASSERT(line != NULL);

    const bool base_is_rtl = ts->attributes.base_dir == LV_BASE_DIR_RTL;
    const uint32_t line_end = lv_typesetting_line_get_end(ts, line);
    const int32_t x_64 = get_pixel_center_64(x);
    int32_t line_x1_64 = 0;
    int32_t line_x2_64 = 0;
    if(is_rtl) *is_rtl = base_is_rtl;

    uint32_t i;
    for(i = 0; i < ts->run_cnt; i++) {
        const lv_typesetting_run_t * run = &ts->runs[i];
        line_x1_64 = LV_MIN(line_x1_64, run->x_64);
        line_x2_64 = LV_MAX(line_x2_64, run->x_64 + run->width_64);
        if(x_64 < run->x_64 || x_64 >= run->x_64 + run->width_64) continue;

        if(is_rtl) *is_rtl = run->is_rtl;

        cluster_t cluster;
        cluster_iter_t iter;
        cluster_iter_init(&iter, ts, run);
        while(cluster_iter_next(&iter, &cluster)) {
            if(x_64 < cluster.x_64 || x_64 >= cluster.x_64 + cluster.width_64) continue;

            /*Find the character in the cluster*/
            uint32_t text_index = lv_typesetting_get_unit_start(ts->text, cluster.text_start);
            uint32_t next = lv_typesetting_get_next_cursor_pos(ts->text, text_index);
            while(next < cluster.text_end) {
                int32_t next_x_64 = cluster.x_64;
                int32_t next_width_64 = cluster.width_64;
                split_cluster(ts->text, &cluster, next, run->is_rtl, &next_x_64, &next_width_64);
                if(run->is_rtl ? x_64 >= next_x_64 + next_width_64 : x_64 < next_x_64) break;
                text_index = next;
                next = lv_typesetting_get_next_cursor_pos(ts->text, next);
            }
            return text_index;
        }
    }

    bool is_before = base_is_rtl ? x_64 >= line_x2_64 : x_64 < line_x1_64;
    if(is_before) return line->text_start;

    /*The end of a wrapped line would be the start of the next line*/
    if(line_end < ts->text_end && line_end == line->text_start + line->text_len) {
        return lv_typesetting_get_prev_cursor_pos(ts->text, line_end);
    }
    return line_end;
}

int32_t lv_typesetting_line_text_order_to_x(const lv_typesetting_shape_state_t * ts, int32_t x)
{
    LV_ASSERT(ts != NULL);

    const bool base_is_rtl = ts->attributes.base_dir == LV_BASE_DIR_RTL;
    if(x < 0) return base_is_rtl ? INT32_MAX : INT32_MIN;

    int32_t ofs_64 = get_pixel_center_64(x);
    uint32_t i;
    for(i = 0; i < ts->run_cnt; i++) {
        const lv_typesetting_run_t * run = &ts->runs[i];
        if(ofs_64 < run->width_64) {
            return (run->is_rtl ? run->x_64 + run->width_64 - 1 - ofs_64 : run->x_64 + ofs_64) >> 6;
        }
        ofs_64 -= run->width_64;
    }

    return base_is_rtl ? INT32_MIN : INT32_MAX;
}

uint32_t lv_typesetting_line_get_end(const lv_typesetting_shape_state_t * ts, const lv_typesetting_line_t * line)
{
    LV_ASSERT(ts != NULL);
    LV_ASSERT(line != NULL);

    uint32_t end = line->text_start + line->text_len;
    while(end > line->text_start && (ts->text[end - 1] == '\n' || ts->text[end - 1] == '\r')) end--;

    return end;
}

/**********************
 *   STATIC FUNCTIONS
 **********************/

static void cluster_iter_init(cluster_iter_t * iter, const lv_typesetting_shape_state_t * ts,
                              const lv_typesetting_run_t * run)
{
    iter->ts = ts;
    iter->run = run;
    iter->glyph_index = 0;
    iter->x_64 = run->is_rtl ? run->x_64 + run->width_64 : run->x_64;
}

static bool cluster_iter_next(cluster_iter_t * iter, cluster_t * cluster)
{
    const lv_typesetting_run_t * run = iter->run;
    if(iter->glyph_index >= run->glyph_cnt) return false;

    const lv_typesetting_glyph_t * glyphs = &iter->ts->glyphs[run->glyph_start];
    const int32_t letter_space_64 = lv_typesetting_px_to_64(iter->ts->attributes.letter_space);
    cluster->width_64 = 0;
    cluster->letter_space_64 = 0;
    cluster->text_end = run->text_start + run->text_len;

    uint32_t i;
    for(i = iter->glyph_index; i < run->glyph_cnt; i++) {
        const lv_typesetting_glyph_t * glyph = &glyphs[run->is_rtl ? run->glyph_cnt - i - 1 : i];
        if(i == iter->glyph_index) {
            cluster->text_start = glyph->text_index;
            cluster->glyph = glyph;
        }
        else if(glyph->text_index != cluster->text_start) {
            cluster->text_end = glyph->text_index;
            break;
        }
        else {
            cluster->glyph = NULL;
        }

        if(glyph->adv_w_64 > 0) {
            cluster->width_64 += glyph->adv_w_64 + letter_space_64;
            cluster->letter_space_64 = letter_space_64;
        }
    }
    iter->glyph_index = i;

    if(run->is_rtl) {
        iter->x_64 -= cluster->width_64;
        cluster->x_64 = iter->x_64;
    }
    else {
        cluster->x_64 = iter->x_64;
        iter->x_64 += cluster->width_64;
    }

    return true;
}

/**
 * If more characters have a common glyph divide its width evenly between them
 * @param text_index    byte index of the character
 * @param x_64          in: position of the cluster; out: position of the character
 * @param width_64      in: width of the cluster; out: width of the character
 */
static void split_cluster(const char * text, const cluster_t * cluster, uint32_t text_index, bool is_rtl,
                          int32_t * x_64, int32_t * width_64)
{
    int32_t unit_cnt = 0;
    int32_t unit_index = 0;
    uint32_t i = lv_typesetting_get_unit_start(text, cluster->text_start);
    while(i < cluster->text_end && text[i] != '\0') {
        if(i < text_index) unit_index++;
        unit_cnt++;
        i = lv_typesetting_get_next_cursor_pos(text, i);
    }
    if(unit_cnt <= 1 || unit_index >= unit_cnt) return;

    if(is_rtl) unit_index = unit_cnt - unit_index - 1;
    int32_t ofs1_64 = get_split_ofs_64(cluster, unit_index, unit_cnt, is_rtl, *width_64);
    int32_t ofs2_64 = get_split_ofs_64(cluster, unit_index + 1, unit_cnt, is_rtl, *width_64);
    *x_64 += ofs1_64;
    *width_64 = ofs2_64 - ofs1_64;
}

/**
 * Get the left side of a unit in a cluster. The units are counted from left to right.
 */
static int32_t get_split_ofs_64(const cluster_t * cluster, int32_t unit_index, int32_t unit_cnt, bool is_rtl,
                                int32_t width_64)
{
    if(unit_index == 0) return 0;
    if(unit_index == unit_cnt) return width_64;

    const lv_typesetting_glyph_t * glyph = cluster->glyph;
    int32_t ofs_64;
    if(glyph && glyph->font &&
       lv_typesetting_engine_get_ligature_caret(glyph->font, glyph->glyph_id, is_rtl, unit_index - 1, unit_cnt - 1,
                                                &ofs_64)) {
        return LV_CLAMP(0, ofs_64, width_64);
    }

    return width_64 * unit_index / unit_cnt;
}

/**
 * Get the center of a pixel in 1/64 pixels.
 * It's 31 and not 32, to get the same character whose rounded position has the pixel.
 */
static int32_t get_pixel_center_64(int32_t x)
{
    return lv_typesetting_px_to_64(x) + 31;
}

/**
 * Get the line at a vertical position. After the text it is the last line.
 */
static bool get_line_at(lv_typesetting_shape_state_t * ts, lv_typesetting_line_t * line, int32_t line_step, int32_t y)
{
    int32_t line_y2 = line_step;
    while(lv_typesetting_shape_line(ts, line)) {
        if(y < line_y2 || ts->finished) return true;
        line_y2 += line_step;
    }

    return false;
}
