/**
 * @file lv_grid.c
 *
 */

/*********************
 *      INCLUDES
 *********************/

#include "../../lvgl_public.h"

#if LV_USE_GRID

#include "../../core/lv_obj_private.h"
#include "../../core/lv_global.h"
#include "../../core/lv_obj_style_internal.h"

/*********************
 *      DEFINES
 *********************/
#define layout_list_def LV_GLOBAL_DEFAULT()->layout_list

/**
 * Some helper defines
 */
#define IS_FR(x)       ((x) >= LV_COORD_MAX - 100)
#define IS_CONTENT(x)  ((x) == LV_COORD_MAX - 101)
#define GET_FR(x)      ((x) - (LV_COORD_MAX - 100))

/**********************
 *      TYPEDEFS
 **********************/
typedef struct {
    uint32_t col;
    uint32_t row;
    lv_point_t grid_abs;
} item_repos_hint_t;

typedef struct {
    int32_t * x;
    int32_t * y;
    int32_t * w;
    int32_t * h;
    uint32_t col_num;
    uint32_t row_num;
    int32_t grid_w;
    int32_t grid_h;
} lv_grid_calc_t;

/**********************
 *  GLOBAL PROTOTYPES
 **********************/

/**********************
 *  STATIC PROTOTYPES
 **********************/
static void grid_update_positions(lv_obj_t * cont, void * user_data);
static void grid_update_sizes(lv_obj_t * cont, void * user_data);
static lv_result_t calc(lv_obj_t * obj, lv_grid_calc_t * calc);
static void calc_free(lv_grid_calc_t * calc);
static lv_result_t calc_cols(lv_obj_t * cont, lv_grid_calc_t * c);
static lv_result_t calc_rows(lv_obj_t * cont, lv_grid_calc_t * c);
static void item_adjust(lv_obj_t * item, lv_grid_calc_t * c, item_repos_hint_t * hint, bool set_size);
static int32_t get_item_track_width(lv_obj_t * item);
static int32_t get_item_track_height(lv_obj_t * item);
static int32_t grid_align(int32_t cont_size, bool auto_size, lv_grid_align_t align, int32_t gap,
                          uint32_t track_num,
                          int32_t * size_array, int32_t * pos_array, bool reverse);
static uint32_t count_tracks(const int32_t * templ);

static inline const int32_t * get_col_dsc(lv_obj_t * obj)
{
    return lv_obj_get_style_grid_column_dsc_array_internal(obj, LV_PART_MAIN);
}
static inline const int32_t * get_row_dsc(lv_obj_t * obj)
{
    return lv_obj_get_style_grid_row_dsc_array_internal(obj, LV_PART_MAIN);
}
static inline int32_t get_col_pos(lv_obj_t * obj)
{
    return lv_obj_get_style_grid_cell_column_pos_internal(obj, LV_PART_MAIN);
}
static inline int32_t get_row_pos(lv_obj_t * obj)
{
    return lv_obj_get_style_grid_cell_row_pos_internal(obj, LV_PART_MAIN);
}
static inline int32_t get_col_span(lv_obj_t * obj)
{
    return lv_obj_get_style_grid_cell_column_span_internal(obj, LV_PART_MAIN);
}
static inline int32_t get_row_span(lv_obj_t * obj)
{
    return lv_obj_get_style_grid_cell_row_span_internal(obj, LV_PART_MAIN);
}
static inline lv_grid_align_t get_cell_col_align(lv_obj_t * obj)
{
    return lv_obj_get_style_grid_cell_x_align_internal(obj, LV_PART_MAIN);
}
static inline lv_grid_align_t get_cell_row_align(lv_obj_t * obj)
{
    return lv_obj_get_style_grid_cell_y_align_internal(obj, LV_PART_MAIN);
}
static inline lv_grid_align_t get_grid_col_align(lv_obj_t * obj)
{
    return lv_obj_get_style_grid_column_align_internal(obj, LV_PART_MAIN);
}
static inline lv_grid_align_t get_grid_row_align(lv_obj_t * obj)
{
    return lv_obj_get_style_grid_row_align_internal(obj, LV_PART_MAIN);
}
static inline int32_t get_margin_hor(lv_obj_t * obj)
{
    return lv_obj_get_style_margin_left_internal(obj, LV_PART_MAIN)
           + lv_obj_get_style_margin_right_internal(obj, LV_PART_MAIN);
}
static inline int32_t get_margin_ver(lv_obj_t * obj)
{
    return lv_obj_get_style_margin_top_internal(obj, LV_PART_MAIN)
           + lv_obj_get_style_margin_bottom_internal(obj, LV_PART_MAIN);
}

static inline int32_t lv_div_round_closest(int32_t dividend, int32_t divisor)
{
    LV_ASSERT(divisor != 0);
    return (dividend + divisor / 2) / divisor;
}

/**********************
 *  GLOBAL VARIABLES
 **********************/

/**********************
 *  STATIC VARIABLES
 **********************/

/**********************
 *      MACROS
 **********************/
#if LV_USE_LOG && LV_LOG_TRACE_LAYOUT
    #define LV_TRACE_LAYOUT(...) LV_LOG_TRACE(__VA_ARGS__)
#else
    #define LV_TRACE_LAYOUT(...)
#endif

/**********************
 *   GLOBAL FUNCTIONS
 **********************/

void lv_grid_init(void)
{
    layout_list_def[LV_LAYOUT_GRID].callbacks.update_positions_cb = grid_update_positions;
    layout_list_def[LV_LAYOUT_GRID].callbacks.update_sizes_cb = grid_update_sizes;
    layout_list_def[LV_LAYOUT_GRID].user_data = NULL;
}

void lv_obj_set_grid_dsc_array(lv_obj_t * obj, const int32_t col_dsc[], const int32_t row_dsc[])
{
    LV_CHECK_OBJ(obj, &lv_obj_class, return);

    lv_obj_set_style_grid_column_dsc_array(obj, col_dsc, 0);
    lv_obj_set_style_grid_row_dsc_array(obj, row_dsc, 0);
    lv_obj_set_style_layout(obj, LV_LAYOUT_GRID, 0);
}

void lv_obj_set_grid_align(lv_obj_t * obj, lv_grid_align_t column_align, lv_grid_align_t row_align)
{
    LV_CHECK_OBJ(obj, &lv_obj_class, return);
    LV_CHECK_ARG_MSG(column_align != LV_GRID_ALIGN_STRETCH, return,
                     "LV_GRID_ALIGN_STRETCH is not supported for column tracks");
    LV_CHECK_ARG_MSG(row_align != LV_GRID_ALIGN_STRETCH, return,
                     "LV_GRID_ALIGN_STRETCH is not supported for row tracks");

    lv_obj_set_style_grid_column_align(obj, column_align, 0);
    lv_obj_set_style_grid_row_align(obj, row_align, 0);

}

void lv_obj_set_grid_cell(lv_obj_t * obj, lv_grid_align_t column_align, int32_t col_pos, int32_t col_span,
                          lv_grid_align_t row_align, int32_t row_pos, int32_t row_span)

{
    LV_CHECK_OBJ(obj, &lv_obj_class, return);

    lv_obj_set_style_grid_cell_column_pos(obj, col_pos, 0);
    lv_obj_set_style_grid_cell_row_pos(obj, row_pos, 0);
    lv_obj_set_style_grid_cell_x_align(obj, column_align, 0);
    lv_obj_set_style_grid_cell_column_span(obj, col_span, 0);
    lv_obj_set_style_grid_cell_row_span(obj, row_span, 0);
    lv_obj_set_style_grid_cell_y_align(obj, row_align, 0);

    lv_obj_mark_layout_as_dirty(lv_obj_get_parent(obj));
}

int32_t lv_grid_fr(uint8_t x)
{
    return LV_GRID_FR(x);
}

/**********************
 *   STATIC FUNCTIONS
 **********************/

static void grid_update_sizes(lv_obj_t * cont, void * user_data)
{
    LV_ASSERT(cont != NULL);
    LV_LOG_INFO("update %p container", (void *)cont);
    LV_UNUSED(user_data);

    lv_grid_calc_t c;
    lv_result_t res = calc(cont, &c);
    if(res != LV_RESULT_OK) {
        calc_free(&c);
        return;
    }

    item_repos_hint_t hint;
    lv_memzero(&hint, sizeof(hint));

    /*Calculate the grids absolute x and y coordinates.
     *It will be used as helper during item repositioning to avoid calculating this value for every children*/
    int32_t pad_left = lv_obj_get_style_space_left_internal(cont, LV_PART_MAIN);
    int32_t pad_top = lv_obj_get_style_space_top_internal(cont, LV_PART_MAIN);
    hint.grid_abs.x = pad_left + cont->coords.x1 - lv_obj_get_scroll_x(cont);
    hint.grid_abs.y = pad_top + cont->coords.y1 - lv_obj_get_scroll_y(cont);

    uint32_t i;
    for(i = 0; i < cont->spec_attr->child_cnt; i++) {
        lv_obj_t * item = cont->spec_attr->children[i];
        item_adjust(item, &c, &hint, true);
    }
    calc_free(&c);

    LV_TRACE_LAYOUT("finished");
}

static void grid_update_positions(lv_obj_t * cont, void * user_data)
{
    LV_LOG_INFO("update %p container", (void *)cont);
    LV_UNUSED(user_data);

    lv_grid_calc_t c;
    lv_result_t res = calc(cont, &c);
    if(res != LV_RESULT_OK) {
        calc_free(&c);
        return;
    }

    item_repos_hint_t hint;
    lv_memzero(&hint, sizeof(hint));

    /*Calculate the grids absolute x and y coordinates.
     *It will be used as helper during item repositioning to avoid calculating this value for every children*/
    int32_t pad_left = lv_obj_get_style_space_left_internal(cont, LV_PART_MAIN);
    int32_t pad_top = lv_obj_get_style_space_top_internal(cont, LV_PART_MAIN);
    hint.grid_abs.x = pad_left + cont->coords.x1 - lv_obj_get_scroll_x(cont);
    hint.grid_abs.y = pad_top + cont->coords.y1 - lv_obj_get_scroll_y(cont);

    uint32_t i;
    for(i = 0; i < cont->spec_attr->child_cnt; i++) {
        lv_obj_t * item = cont->spec_attr->children[i];
        item_adjust(item, &c, &hint, false);
    }
    calc_free(&c);

    LV_TRACE_LAYOUT("finished");
}

/**
 * Calculate the grid cells coordinates
 * @param cont an object that has a grid
 * @param calc_out store the calculated cells sizes here
 * @note `lv_grid_calc_free(calc_out)` needs to be called when `calc_out` is not needed anymore
 */
static lv_result_t calc(lv_obj_t * cont, lv_grid_calc_t * calc_out)
{
    LV_ASSERT(cont != NULL);
    LV_ASSERT(calc_out != NULL);
    lv_memzero(calc_out, sizeof(lv_grid_calc_t));
    if(lv_obj_get_child(cont, 0) == NULL) {
        return LV_RESULT_INVALID;
    }

    if(calc_rows(cont, calc_out) == LV_RESULT_INVALID) {
        /* Warning is already logged inside `calc_rows` */
        return LV_RESULT_INVALID;
    }
    if(calc_cols(cont, calc_out) == LV_RESULT_INVALID) {
        /* Warning is already logged inside `calc_cols` */
        return LV_RESULT_INVALID;
    }

    int32_t col_gap = lv_obj_get_style_pad_column_internal(cont, LV_PART_MAIN);
    int32_t row_gap = lv_obj_get_style_pad_row_internal(cont, LV_PART_MAIN);

    bool rev = lv_obj_get_style_base_dir_internal(cont, LV_PART_MAIN) == LV_BASE_DIR_RTL;

    bool auto_w = cont->w_content_pending;
    int32_t cont_w = lv_obj_get_content_width(cont);
    calc_out->grid_w = grid_align(cont_w, auto_w, get_grid_col_align(cont), col_gap, calc_out->col_num, calc_out->w,
                                  calc_out->x, rev);

    bool auto_h = cont->h_content_pending;
    int32_t cont_h = lv_obj_get_content_height(cont);
    calc_out->grid_h = grid_align(cont_h, auto_h, get_grid_row_align(cont), row_gap, calc_out->row_num, calc_out->h,
                                  calc_out->y, false);

    LV_ASSERT_MEM_INTEGRITY();
    return LV_RESULT_OK;
}

/**
 * Free the a grid calculation's data
 * @param calc pointer to the calculated grid cell coordinates
 */
static void calc_free(lv_grid_calc_t * calc)
{
    LV_ASSERT(calc != NULL);
    lv_free(calc->x);
    lv_free(calc->y);
    lv_free(calc->w);
    lv_free(calc->h);
}

static lv_result_t calc_cols(lv_obj_t * cont, lv_grid_calc_t * c)
{
    LV_ASSERT(cont != NULL);
    LV_ASSERT(c != NULL);
    const int32_t * col_templ;
    col_templ = get_col_dsc(cont);

    /*If there is no descriptor check if it's a subgrid*/
    bool subgrid = false;
    if(col_templ == NULL) {
        lv_obj_t * parent = lv_obj_get_parent(cont);
        if(parent == NULL) {
            LV_LOG_WARN("No column descriptor, and there is no parent for a screen to process subgrid");
            return LV_RESULT_INVALID;
        }

        col_templ = get_col_dsc(parent);
        if(col_templ == NULL) {
            LV_LOG_WARN("No column descriptor found even on the parent");
            return LV_RESULT_INVALID;
        }

        int32_t pos = get_col_pos(cont);
        int32_t span = get_col_span(cont);

        int32_t * col_templ_sub = lv_malloc(sizeof(int32_t) * (span + 1));
        LV_ASSERT_MALLOC(col_templ_sub);
        if(col_templ_sub == NULL) return LV_RESULT_INVALID;

        lv_memcpy(col_templ_sub, &col_templ[pos], sizeof(int32_t) * span);
        col_templ_sub[span] = LV_GRID_TEMPLATE_LAST;
        col_templ = col_templ_sub;
        subgrid = true;
    }

    int32_t cont_w = lv_obj_get_content_width(cont);

    c->col_num = count_tracks(col_templ);
    if(c->col_num == 0) {
        LV_LOG_WARN("The column descriptor has no tracks");
        if(subgrid) lv_free((void *)col_templ);
        return LV_RESULT_INVALID;
    }

    c->x = lv_malloc(sizeof(int32_t) * c->col_num);
    c->w = lv_malloc(sizeof(int32_t) * c->col_num);
    LV_ASSERT_MALLOC(c->x);
    LV_ASSERT_MALLOC(c->w);
    if(c->x == NULL || c->w == NULL) {
        if(subgrid) lv_free((void *)col_templ);
        return LV_RESULT_INVALID;
    }

    /*Set sizes for CONTENT cells. Nothing to do at all if there is no such column.*/
    uint32_t child_cnt = cont->spec_attr->child_cnt;
    uint32_t i;
    bool any_content = false;
    for(i = 0; i < c->col_num; i++) {
        if(IS_CONTENT(col_templ[i])) {
            c->w[i] = 0;
            any_content = true;
        }
    }

    if(any_content) {
        /*One pass over the children for the items that sit in a single column*/
        uint32_t ci;
        for(ci = 0; ci < child_cnt; ci++) {
            lv_obj_t * item = cont->spec_attr->children[ci];
            if(lv_obj_is_ignore_layout(item) || lv_obj_is_hidden(item) || lv_obj_is_floating(item)) continue;
            if(get_col_span(item) != 1) continue;

            int32_t col_pos = get_col_pos(item);
            if(col_pos < 0 || col_pos >= (int32_t)c->col_num) continue;
            if(!IS_CONTENT(col_templ[col_pos])) continue;

            int32_t size = get_item_track_width(item);
            c->w[col_pos] = LV_MAX(c->w[col_pos], size);
        }

        /*And a second one for the items that span several columns. They have to fit in all of
         *them together, so if the columns are too narrow share the difference out over the
         *CONTENT ones. A fixed column has the size it was given and can't take it.*/
        int32_t span_gap = lv_obj_get_style_pad_column_internal(cont, LV_PART_MAIN);
        uint32_t span_i;
        for(span_i = 0; span_i < child_cnt; span_i++) {
            lv_obj_t * item = cont->spec_attr->children[span_i];
            if(lv_obj_is_ignore_layout(item) || lv_obj_is_hidden(item) || lv_obj_is_floating(item)) continue;

            int32_t span = get_col_span(item);
            if(span < 2) continue;

            int32_t pos = get_col_pos(item);
            if(pos < 0 || pos >= (int32_t)c->col_num) continue;
            if(pos + span > (int32_t)c->col_num) span = (int32_t)c->col_num - pos;
            if(span < 2) continue;

            int32_t item_size = get_item_track_width(item);

            int32_t covered = span_gap * (span - 1);
            uint32_t content_cnt = 0;
            bool spans_fr = false;
            int32_t t;
            for(t = pos; t < pos + span; t++) {
                if(IS_CONTENT(col_templ[t])) {
                    covered += c->w[t];
                    content_cnt++;
                }
                else if(IS_FR(col_templ[t])) {
                    spans_fr = true;
                    break;
                }
                else {
                    covered += col_templ[t];
                }
            }

            /*An FR column takes what is left over, so it can make room for the item on its own.
             *Growing the CONTENT columns for it would make them as wide as the item and leave
             *the FR ones with nothing, which is not what the item asked for.*/
            if(spans_fr) continue;

            int32_t missing = item_size - covered;
            if(content_cnt == 0 || missing <= 0) continue;

            for(t = pos; t < pos + span && content_cnt; t++) {
                if(!IS_CONTENT(col_templ[t])) continue;
                int32_t add = missing / content_cnt;
                c->w[t] += add;
                missing -= add;
                content_cnt--;
            }
        }
    }

    uint32_t col_fr_cnt = 0;
    int32_t grid_w = 0;

    for(i = 0; i < c->col_num; i++) {
        int32_t x = col_templ[i];
        if(IS_FR(x)) {
            col_fr_cnt += GET_FR(x);
        }
        else if(IS_CONTENT(x)) {
            grid_w += c->w[i];
        }
        else {
            c->w[i] = x;
            grid_w += x;
        }
    }

    int32_t col_gap = lv_obj_get_style_pad_column_internal(cont, LV_PART_MAIN);
    cont_w -= col_gap * (c->col_num - 1);
    int32_t free_w = cont_w - grid_w;
    if(free_w < 0) free_w = 0;

    int32_t cont_is_content = false;
    if(!cont->w_layout_controlled && lv_obj_get_style_width_internal(cont, 0) == LV_SIZE_CONTENT) cont_is_content = true;

    for(i = 0; i < c->col_num && col_fr_cnt; i++) {
        int32_t x = col_templ[i];
        if(IS_FR(x)) {
            if(cont_is_content) {
                LV_LOG_WARN("FR() columns cannot be used on LV_SIZE_CONTENT width parent as it's a circular dependency");
                c->w[i] = 0;
            }
            else {
                int32_t f = GET_FR(x);
                c->w[i] = lv_div_round_closest(free_w * f, col_fr_cnt);
                /*By updating remaining fr and width, we ensure f == col_fr_cnt
                 *in the last loop iteration. That means the last iteration will
                 *not have rounding errors and use all remaining space.*/
                col_fr_cnt -= f;
                free_w -= c->w[i];
            }
        }
    }

    if(subgrid) {
        lv_free((void *)col_templ);
    }
    return LV_RESULT_OK;
}

static lv_result_t calc_rows(lv_obj_t * cont, lv_grid_calc_t * c)
{
    LV_ASSERT(cont != NULL);
    LV_ASSERT(c != NULL);
    const int32_t * row_templ;
    row_templ = get_row_dsc(cont);

    /*If there is no descriptor check if it's a subgrid*/
    bool subgrid = false;
    if(row_templ == NULL) {
        lv_obj_t * parent = lv_obj_get_parent(cont);
        if(parent == NULL) {
            LV_LOG_WARN("No row descriptor, and there is no parent for a screen to process subgrid");
            return LV_RESULT_INVALID;
        }

        row_templ = get_row_dsc(parent);
        if(row_templ == NULL) {
            LV_LOG_WARN("No row descriptor found even on the parent");
            return LV_RESULT_INVALID;
        }

        int32_t pos = get_row_pos(cont);
        int32_t span = get_row_span(cont);

        int32_t * row_templ_sub = lv_malloc(sizeof(int32_t) * (span + 1));
        LV_ASSERT_MALLOC(row_templ_sub);
        if(row_templ_sub == NULL) return LV_RESULT_INVALID;

        lv_memcpy(row_templ_sub, &row_templ[pos], sizeof(int32_t) * span);
        row_templ_sub[span] = LV_GRID_TEMPLATE_LAST;
        row_templ = row_templ_sub;
        subgrid = true;
    }

    c->row_num = count_tracks(row_templ);
    if(c->row_num == 0) {
        LV_LOG_WARN("The row descriptor has no tracks");
        if(subgrid) lv_free((void *)row_templ);
        return LV_RESULT_INVALID;
    }

    c->y = lv_malloc(sizeof(int32_t) * c->row_num);
    c->h = lv_malloc(sizeof(int32_t) * c->row_num);
    LV_ASSERT_MALLOC(c->y);
    LV_ASSERT_MALLOC(c->h);
    if(c->y == NULL || c->h == NULL) {
        if(subgrid) lv_free((void *)row_templ);
        return LV_RESULT_INVALID;
    }

    /*The same as in calc_cols(), for the rows*/
    uint32_t child_cnt = cont->spec_attr->child_cnt;
    uint32_t i;
    bool any_content = false;
    for(i = 0; i < c->row_num; i++) {
        if(IS_CONTENT(row_templ[i])) {
            c->h[i] = 0;
            any_content = true;
        }
    }

    if(any_content) {
        uint32_t ci;
        for(ci = 0; ci < child_cnt; ci++) {
            lv_obj_t * item = cont->spec_attr->children[ci];
            if(lv_obj_is_ignore_layout(item) || lv_obj_is_hidden(item) || lv_obj_is_floating(item)) continue;
            if(get_row_span(item) != 1) continue;

            int32_t row_pos = get_row_pos(item);
            if(row_pos < 0 || row_pos >= (int32_t)c->row_num) continue;
            if(!IS_CONTENT(row_templ[row_pos])) continue;

            int32_t size = get_item_track_height(item);
            c->h[row_pos] = LV_MAX(c->h[row_pos], size);
        }

        int32_t span_gap = lv_obj_get_style_pad_row_internal(cont, LV_PART_MAIN);
        uint32_t span_i;
        for(span_i = 0; span_i < child_cnt; span_i++) {
            lv_obj_t * item = cont->spec_attr->children[span_i];
            if(lv_obj_is_ignore_layout(item) || lv_obj_is_hidden(item) || lv_obj_is_floating(item)) continue;

            int32_t span = get_row_span(item);
            if(span < 2) continue;

            int32_t pos = get_row_pos(item);
            if(pos < 0 || pos >= (int32_t)c->row_num) continue;
            if(pos + span > (int32_t)c->row_num) span = (int32_t)c->row_num - pos;
            if(span < 2) continue;

            int32_t item_size = get_item_track_height(item);

            int32_t covered = span_gap * (span - 1);
            uint32_t content_cnt = 0;
            bool spans_fr = false;
            int32_t t;
            for(t = pos; t < pos + span; t++) {
                if(IS_CONTENT(row_templ[t])) {
                    covered += c->h[t];
                    content_cnt++;
                }
                else if(IS_FR(row_templ[t])) {
                    spans_fr = true;
                    break;
                }
                else {
                    covered += row_templ[t];
                }
            }

            if(spans_fr) continue;

            int32_t missing = item_size - covered;
            if(content_cnt == 0 || missing <= 0) continue;

            for(t = pos; t < pos + span && content_cnt; t++) {
                if(!IS_CONTENT(row_templ[t])) continue;
                int32_t add = missing / content_cnt;
                c->h[t] += add;
                missing -= add;
                content_cnt--;
            }
        }
    }

    uint32_t row_fr_cnt = 0;
    int32_t grid_h = 0;

    for(i = 0; i < c->row_num; i++) {
        int32_t x = row_templ[i];
        if(IS_FR(x)) {
            row_fr_cnt += GET_FR(x);
        }
        else if(IS_CONTENT(x)) {
            grid_h += c->h[i];
        }
        else {
            c->h[i] = x;
            grid_h += x;
        }
    }

    int32_t row_gap = lv_obj_get_style_pad_row_internal(cont, LV_PART_MAIN);
    int32_t cont_h = lv_obj_get_content_height(cont) - row_gap * (c->row_num - 1);
    int32_t free_h = cont_h - grid_h;
    if(free_h < 0) free_h = 0;

    int32_t cont_is_content = false;
    if(!cont->h_layout_controlled && lv_obj_get_style_height_internal(cont, 0) == LV_SIZE_CONTENT) cont_is_content = true;


    for(i = 0; i < c->row_num && row_fr_cnt; i++) {
        int32_t x = row_templ[i];
        if(IS_FR(x)) {
            if(cont_is_content) {
                LV_LOG_WARN("FR() rows cannot be used on LV_SIZE_CONTENT height parent as it's a circular dependency");
                c->h[i] = 0;
            }
            else {
                int32_t f = GET_FR(x);
                c->h[i] = lv_div_round_closest(free_h * f, row_fr_cnt);
                /*By updating remaining fr and height, we ensure f == row_fr_cnt
                 *in the last loop iteration. That means the last iteration will
                 *not have rounding errors and use all remaining space.*/
                row_fr_cnt -= f;
                free_h -= c->h[i];
            }
        }
    }

    if(subgrid) {
        lv_free((void *)row_templ);
    }
    return LV_RESULT_OK;
}


/**
 * Get the width an item asks for from a CONTENT column.
 * A stretched item's width is set by the column, so using it would be circular:
 * the column would take its size from the item and the item from the column.
 * Use the item's self width clamped to its min/max width instead.
 */
static int32_t get_item_track_width(lv_obj_t * item)
{
    if(get_cell_col_align(item) != LV_GRID_ALIGN_STRETCH) return lv_area_get_width(&item->coords);

    return LV_CLAMP(lv_obj_calc_dynamic_width(item, LV_STYLE_MIN_WIDTH), lv_obj_get_self_width(item),
                    lv_obj_calc_dynamic_width(item, LV_STYLE_MAX_WIDTH));
}

/**
 * Get the height an item asks for from a CONTENT row.
 * @see get_item_track_width
 */
static int32_t get_item_track_height(lv_obj_t * item)
{
    if(get_cell_row_align(item) != LV_GRID_ALIGN_STRETCH) return lv_area_get_height(&item->coords);

    return LV_CLAMP(lv_obj_calc_dynamic_height(item, LV_STYLE_MIN_HEIGHT), lv_obj_get_self_height(item),
                    lv_obj_calc_dynamic_height(item, LV_STYLE_MAX_HEIGHT));
}

static void item_adjust(lv_obj_t * item, lv_grid_calc_t * c, item_repos_hint_t * hint, bool set_size)
{
    LV_ASSERT(c != NULL);
    LV_ASSERT(item != NULL);
    LV_ASSERT(hint != NULL);

    if(lv_obj_is_ignore_layout(item) || lv_obj_is_hidden(item) || lv_obj_is_floating(item)) return;

    int32_t col_span = get_col_span(item);
    if(col_span <= 0) {
        LV_LOG_WARN("Column span was %" LV_PRId32 ", setting it to 1", col_span);
        col_span = 1;
    }

    int32_t row_span = get_row_span(item);
    if(row_span <= 0) {
        LV_LOG_WARN("Row span was %" LV_PRId32 ", setting it to 1", row_span);
        row_span = 1;
    }

    bool rev = lv_obj_get_style_base_dir_internal(lv_obj_get_parent(item), LV_PART_MAIN) == LV_BASE_DIR_RTL;

    int32_t col_pos = get_col_pos(item);
    if(col_pos < 0) {
        LV_LOG_WARN("Column position was %" LV_PRId32 ", setting it to 0", col_pos);
        col_pos = 0;
    }

    if(col_pos >= (int32_t)c->col_num) {
        LV_LOG_WARN("Column position was %" LV_PRId32 ", setting to %" LV_PRId32, col_pos, c->col_num - 1);
        col_pos = c->col_num - 1;
    }

    int32_t row_pos = get_row_pos(item);
    if(row_pos < 0) {
        LV_LOG_WARN("Row position was %" LV_PRId32 ", setting it to 0", row_pos);
        row_pos = 0;
    }

    if(row_pos >= (int32_t)c->row_num) {
        LV_LOG_WARN("Row position was %" LV_PRId32 ", setting to %" LV_PRId32, row_pos, c->row_num - 1);
        row_pos = c->row_num - 1;
    }

    if(col_pos + col_span > (int32_t)c->col_num) {
        col_span = c->col_num - col_pos;
        LV_LOG_WARN("Column span is too large, limiting it to %" LV_PRId32, col_span);
    }

    if(row_pos + row_span > (int32_t)c->row_num) {
        row_span = c->row_num - row_pos;
        LV_LOG_WARN("Row span is too large, limiting it to %" LV_PRId32, row_span);
    }

    lv_grid_align_t col_align = get_cell_col_align(item);
    lv_grid_align_t row_align = get_cell_row_align(item);

    int32_t col_x1 = 0;
    int32_t col_x2 = 0;
    int32_t col_w = 0;

    if(rev && col_span > 1) {
        col_x1 = c->x[col_pos + col_span - 1];
        col_x2 = c->x[col_pos] + c->w[col_pos];
        col_w = col_x2 - col_x1;
    }
    else {
        col_x1 = c->x[col_pos];
        col_x2 = c->x[col_pos + col_span - 1] + c->w[col_pos + col_span - 1];
        col_w = col_x2 - col_x1;
    }

    int32_t row_y1 = c->y[row_pos];
    int32_t row_y2 = c->y[row_pos + row_span - 1] + c->h[row_pos + row_span - 1];
    int32_t row_h = row_y2 - row_y1;

    if(set_size) {
        if(col_align == LV_GRID_ALIGN_STRETCH) {
            int32_t item_w = col_w - get_margin_hor(item);
            item_w = LV_CLAMP(lv_obj_calc_dynamic_width(item, LV_STYLE_MIN_WIDTH), item_w,
                              lv_obj_calc_dynamic_width(item, LV_STYLE_MAX_WIDTH));
            if(lv_area_get_width(&item->coords) != item_w) {
                lv_obj_invalidate(item);
                lv_area_set_width(&item->coords, item_w);

                item->size_changed = 1;
                lv_obj_t * parent = lv_obj_get_parent(item);
                if(parent) parent->child_coords_changed = 1;
            }
        }

        if(row_align == LV_GRID_ALIGN_STRETCH) {
            int32_t item_h = row_h - get_margin_ver(item);
            item_h = LV_CLAMP(lv_obj_calc_dynamic_height(item, LV_STYLE_MIN_HEIGHT), item_h,
                              lv_obj_calc_dynamic_height(item, LV_STYLE_MAX_HEIGHT));
            if(lv_area_get_height(&item->coords) != item_h) {
                lv_obj_invalidate(item);
                lv_area_set_height(&item->coords, item_h);

                item->size_changed = 1;
                lv_obj_t * parent = lv_obj_get_parent(item);
                if(parent) parent->child_coords_changed = 1;
            }
        }
    }
    else {

        int32_t x;
        int32_t y;
        int32_t item_w = lv_area_get_width(&item->coords);
        int32_t item_h = lv_area_get_height(&item->coords);

        /*If the item has RTL base dir switch start and end*/
        if(lv_obj_get_style_base_dir_internal(item, LV_PART_MAIN) == LV_BASE_DIR_RTL) {
            if(col_align == LV_GRID_ALIGN_START) col_align = LV_GRID_ALIGN_END;
            else if(col_align == LV_GRID_ALIGN_END) col_align = LV_GRID_ALIGN_START;
        }
        col_pos = rev && col_span > 1 ? col_pos + col_span - 1 : col_pos;

        switch(col_align) {
            default:
            case LV_GRID_ALIGN_START:
                x = c->x[col_pos] + lv_obj_get_style_margin_left_internal(item, LV_PART_MAIN);
                break;
            case LV_GRID_ALIGN_STRETCH:
                x = c->x[col_pos] + lv_obj_get_style_margin_left_internal(item, LV_PART_MAIN);
                break;
            case LV_GRID_ALIGN_CENTER:
                x = c->x[col_pos] + (col_w - item_w) / 2 + (lv_obj_get_style_margin_left_internal(item, LV_PART_MAIN) -
                                                            lv_obj_get_style_margin_right_internal(item, LV_PART_MAIN)) / 2;
                break;
            case LV_GRID_ALIGN_END:
                x = c->x[col_pos] + col_w - lv_obj_get_width(item) - lv_obj_get_style_margin_right_internal(item, LV_PART_MAIN);
                break;
        }

        switch(row_align) {
            default:
            case LV_GRID_ALIGN_START:
                y = c->y[row_pos] + lv_obj_get_style_margin_top_internal(item, LV_PART_MAIN);
                break;
            case LV_GRID_ALIGN_STRETCH:
                y = c->y[row_pos] + lv_obj_get_style_margin_top_internal(item, LV_PART_MAIN);
                break;
            case LV_GRID_ALIGN_CENTER:
                y = c->y[row_pos] + (row_h - item_h) / 2 + (lv_obj_get_style_margin_top_internal(item, LV_PART_MAIN) -
                                                            lv_obj_get_style_margin_bottom_internal(item, LV_PART_MAIN)) / 2;
                break;
            case LV_GRID_ALIGN_END:
                y = c->y[row_pos] + row_h - lv_obj_get_height(item) - lv_obj_get_style_margin_bottom_internal(item, LV_PART_MAIN);
                break;
        }

        /*Handle percentage value of translate*/
        int32_t tr_x = lv_obj_get_style_translate_x_internal(item, LV_PART_MAIN);
        int32_t tr_y = lv_obj_get_style_translate_y_internal(item, LV_PART_MAIN);
        int32_t w = lv_obj_get_width(item);
        int32_t h = lv_obj_get_height(item);
        if(LV_COORD_IS_PCT(tr_x)) tr_x = (w * LV_COORD_GET_PCT(tr_x)) / 100;
        if(LV_COORD_IS_PCT(tr_y)) tr_y = (h * LV_COORD_GET_PCT(tr_y)) / 100;

        x += tr_x;
        y += tr_y;

        int32_t diff_x = hint->grid_abs.x + x - item->coords.x1;
        int32_t diff_y = hint->grid_abs.y + y - item->coords.y1;
        if(diff_x || diff_y) {
            lv_obj_invalidate(item);
            item->coords.x1 += diff_x;
            item->coords.x2 += diff_x;
            item->coords.y1 += diff_y;
            item->coords.y2 += diff_y;
            lv_obj_move_children_by(item, diff_x, diff_y, false);

            lv_obj_t * parent = lv_obj_get_parent(item);
            if(parent) parent->child_coords_changed = 1;
        }
    }
}

/**
 * Place the grid track according to align methods. It keeps the track sizes but sets their position.
 * It can process both columns or rows according to the passed parameters.
 * @param cont_size size of the containers content area (width/height)
 * @param auto_size true: the container has auto size in the current direction
 * @param align align method
 * @param gap grid gap
 * @param track_num number of tracks
 * @param size_array array with the track sizes
 * @param pos_array write the positions of the tracks here
 * @return the total size of the grid
 */
static int32_t grid_align(int32_t cont_size,  bool auto_size, lv_grid_align_t align, int32_t gap,
                          uint32_t track_num,
                          int32_t * size_array, int32_t * pos_array, bool reverse)
{
    LV_ASSERT(size_array != NULL);
    LV_ASSERT(pos_array != NULL);
    LV_ASSERT(track_num > 0);
    int32_t grid_size = 0;
    uint32_t i;

    if(auto_size) {
        pos_array[0] = 0;
    }
    else {
        /*With spaced alignment gap will be calculated from the remaining space*/
        if(align == LV_GRID_ALIGN_SPACE_AROUND || align == LV_GRID_ALIGN_SPACE_BETWEEN || align == LV_GRID_ALIGN_SPACE_EVENLY) {
            gap = 0;
            if(track_num == 1) align = LV_GRID_ALIGN_CENTER;
        }

        /*Get the full grid size with gap*/
        for(i = 0; i < track_num; i++) {
            grid_size += size_array[i] + gap;
        }
        grid_size -= gap;

        /*Calculate the position of the first item and set gap is necessary*/
        switch(align) {
            case LV_GRID_ALIGN_STRETCH: /*Not supported for tracks, fall back to START*/
            case LV_GRID_ALIGN_START:
                pos_array[0] = 0;
                break;
            case LV_GRID_ALIGN_CENTER:
                pos_array[0] = (cont_size - grid_size) / 2;
                break;
            case LV_GRID_ALIGN_END:
                pos_array[0] = cont_size - grid_size;
                break;
            case LV_GRID_ALIGN_SPACE_BETWEEN:
                pos_array[0] = 0;
                gap = (int32_t)(cont_size - grid_size) / (int32_t)(track_num - 1);
                break;
            case LV_GRID_ALIGN_SPACE_AROUND:
                gap = (int32_t)(cont_size - grid_size) / (int32_t)(track_num);
                pos_array[0] = gap / 2;
                break;
            case LV_GRID_ALIGN_SPACE_EVENLY:
                gap = (int32_t)(cont_size - grid_size) / (int32_t)(track_num + 1);
                pos_array[0] = gap;
                break;
        }
    }

    /*Set the position of all tracks from the start position, gaps and track sizes*/
    for(i = 0; i < track_num - 1; i++) {
        pos_array[i + 1] = pos_array[i] + size_array[i] + gap;
    }

    int32_t total_gird_size = pos_array[track_num - 1] + size_array[track_num - 1] - pos_array[0];

    if(reverse) {
        for(i = 0; i < track_num; i++) {
            pos_array[i] = cont_size - pos_array[i] - size_array[i];
        }

    }

    /*Return the full size of the grid*/
    return total_gird_size;
}

static uint32_t count_tracks(const int32_t * templ)
{
    LV_ASSERT(templ != NULL);
    uint32_t i;
    for(i = 0; templ[i] != LV_GRID_TEMPLATE_LAST; i++);

    return i;
}

#endif /*LV_USE_GRID*/
