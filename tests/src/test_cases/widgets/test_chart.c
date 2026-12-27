#if LV_BUILD_TEST
#include "../lvgl.h"
#include "../../lvgl_private.h"

#include "unity/unity.h"

#ifndef NON_AMD64_BUILD
    #define EXT_NAME ".lp64.png"
#else
    #define EXT_NAME ".lp32.png"
#endif

static lv_obj_t * active_screen = NULL;
static lv_obj_t * chart = NULL;
static lv_draw_buf_t * snapshot = NULL;

static lv_color_t red_color;

void setUp(void)
{
    active_screen = lv_screen_active();
    chart = lv_chart_create(active_screen);

    red_color = lv_palette_main(LV_PALETTE_RED);
}

void tearDown(void)
{
    /* Is there a way to destroy a chart without having to call remove_series for each of it series? */
    lv_obj_clean(active_screen);
    lv_draw_buf_destroy(snapshot);
    snapshot = NULL;
}

/* NOTE: Default chart type is LV_CHART_TYPE_LINE */
void test_chart_add_series(void)
{
    lv_chart_series_t * red_series;

    red_series = lv_chart_add_series(chart, red_color, LV_CHART_AXIS_SECONDARY_Y);

    TEST_ASSERT_NOT_NULL_MESSAGE(red_series, "Red series not added to chart");
    TEST_ASSERT_NULL_MESSAGE(red_series->x_points, "X points in non scatter chart should not point to anything");

    lv_chart_remove_series(chart, red_series);
}

void test_chart_set_point_count_increments(void)
{
    lv_chart_series_t * red_series;
    red_series = lv_chart_add_series(chart, red_color, LV_CHART_AXIS_SECONDARY_Y);

    uint16_t points_in_series = lv_chart_get_point_count(chart);
    uint16_t new_point_count = points_in_series * 2;
    lv_chart_set_point_count(chart, new_point_count);

    TEST_ASSERT_EQUAL_MESSAGE(new_point_count, lv_chart_get_point_count(chart),
                              "Actual points in chart are less than expected");
    lv_chart_remove_series(chart, red_series);
}

void test_chart_set_point_count_decrements(void)
{
    lv_chart_series_t * red_series;
    red_series = lv_chart_add_series(chart, red_color, LV_CHART_AXIS_SECONDARY_Y);
    uint16_t points_in_series = lv_chart_get_point_count(chart);
    uint16_t new_point_count = points_in_series / 2;

    lv_chart_set_point_count(chart, new_point_count);

    TEST_ASSERT_EQUAL_MESSAGE(new_point_count, lv_chart_get_point_count(chart),
                              "Actual points in chart are more than expected");
    lv_chart_remove_series(chart, red_series);
}

void test_chart_set_point_count_as_same(void)
{
    lv_chart_series_t * red_series;
    red_series = lv_chart_add_series(chart, red_color, LV_CHART_AXIS_SECONDARY_Y);
    uint16_t points_in_series = lv_chart_get_point_count(chart);
    uint16_t new_point_count = points_in_series;

    lv_chart_set_point_count(chart, new_point_count);

    TEST_ASSERT_EQUAL_MESSAGE(new_point_count, lv_chart_get_point_count(chart),
                              "Actual points is not equal to original point count");
    lv_chart_remove_series(chart, red_series);
}

void test_chart_set_new_point_count_as_zero(void)
{
    lv_chart_series_t * red_series;
    red_series = lv_chart_add_series(chart, red_color, LV_CHART_AXIS_SECONDARY_Y);

    lv_chart_set_point_count(chart, 0u);

    TEST_ASSERT_EQUAL_MESSAGE(1u, lv_chart_get_point_count(chart), "Actual points in chart are more than 1");
    lv_chart_remove_series(chart, red_series);
}

void test_chart_point_is_added_at_the_end_of_a_series(void)
{
    lv_chart_series_t * red_series;
    red_series = lv_chart_add_series(chart, red_color, LV_CHART_AXIS_SECONDARY_Y);

    TEST_ASSERT_NOT_NULL_MESSAGE(red_series, "Red series not added to chart");
    TEST_ASSERT_NULL_MESSAGE(red_series->x_points, "X points in non scatter chart should not point to anything");

    lv_chart_remove_series(chart, red_series);
}

void test_chart_one_point_when_setting_point_count_to_zero(void)
{
    lv_chart_set_point_count(chart, 0u);
    TEST_ASSERT_EQUAL(1u, lv_chart_get_point_count(chart));
}

static void chart_event_cb(lv_event_t * e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t * obj = lv_event_get_target(e);

    if(code == LV_EVENT_DRAW_DSC_END) {
        lv_draw_dsc_t * base_dsc = lv_event_get_draw_dsc(e);

        lv_chart_type_t chart_type = lv_chart_get_type(obj);
        if(chart_type == LV_CHART_TYPE_LINE && base_dsc->part != LV_PART_INDICATOR)  return;
        if(chart_type == LV_CHART_TYPE_BAR && base_dsc->part != LV_PART_ITEMS)  return;

        const lv_chart_series_t * ser = NULL;
        for(uint32_t i = 0; i < base_dsc->id1 + 1; i++) {
            ser = lv_chart_get_series_next(obj, ser);
        }

        char buf[8];
        lv_snprintf(buf, sizeof(buf), "%"LV_PRIu32, ser->y_points[base_dsc->id2]);

        lv_point_t text_size;
        lv_text_attributes_t attributes = {0};

        attributes.letter_space = 0;
        attributes.line_space = 0;
        attributes.max_width = LV_COORD_MAX;
        attributes.text_flags = LV_TEXT_FLAG_NONE;

        lv_text_get_size_attributes(&text_size, buf, LV_FONT_DEFAULT, &attributes);

        if(lv_draw_dsc_get_type(base_dsc) != LV_DRAW_DSC_TYPE_FILL) return;
        lv_area_t point_area = lv_draw_dsc_get_fill_dsc(base_dsc)->coords;

        lv_area_t txt_area;
        txt_area.x1 = point_area.x1 + lv_area_get_width(&point_area) / 2 - text_size.x / 2;
        txt_area.x2 = txt_area.x1 + text_size.x;
        txt_area.y2 = point_area.y1 - LV_DPX(15);
        txt_area.y1 = txt_area.y2 - text_size.y;

        lv_area_t bg_area;
        bg_area.x1 = txt_area.x1 - LV_DPX(8);
        bg_area.x2 = txt_area.x2 + LV_DPX(8);
        bg_area.y1 = txt_area.y1 - LV_DPX(8);
        bg_area.y2 = txt_area.y2 + LV_DPX(8);

        lv_draw_rect_dsc_t rect_dsc;
        lv_draw_rect_dsc_init(&rect_dsc);
        rect_dsc.bg_color = ser->color;
        rect_dsc.radius = LV_DPX(5);
        lv_draw_rect(base_dsc->layer, &rect_dsc, &bg_area);

        lv_draw_label_dsc_t label_dsc;
        lv_draw_label_dsc_init(&label_dsc);
        label_dsc.color = lv_color_white();
        label_dsc.font = LV_FONT_DEFAULT;
        label_dsc.text = buf;
        lv_draw_label(base_dsc->layer, &label_dsc, &txt_area);
    }
}

void test_draw_dsc_hooking(void)
{
    lv_obj_t * chart_wrapper = lv_obj_create(lv_screen_active());
    lv_obj_set_size(chart_wrapper, 600, 300);
    lv_obj_center(chart_wrapper);

    lv_obj_set_parent(chart, chart_wrapper);
    lv_obj_set_size(chart, lv_pct(200), lv_pct(100));
    lv_obj_set_send_draw_dsc_events(chart, true);
    lv_chart_set_div_line_count(chart, 0, 21);
    lv_chart_set_point_count(chart, 21);
    lv_obj_add_event_cb(chart, chart_event_cb, LV_EVENT_DRAW_DSC_END, NULL);

    lv_chart_series_t * chart_set1 = lv_chart_add_series(chart, lv_palette_main(LV_PALETTE_YELLOW), 0);
    lv_chart_series_t * chart_set2 = lv_chart_add_series(chart, lv_palette_main(LV_PALETTE_GREEN), 0);
    lv_chart_series_t * chart_set3 = lv_chart_add_series(chart, lv_palette_main(LV_PALETTE_RED), 0);
    lv_chart_set_axis_range(chart, LV_CHART_AXIS_PRIMARY_Y, 0, 700);

    int32_t points[21] = {0, 31, 59, 81, 95, 100, 95, 81, 59, 31, 0, -31, -59, -81, -95, -100, -95, -81, -59, -31, 0};

    for(uint32_t i = 0; i < 21; i++) {
        lv_chart_set_next_value(chart, chart_set1, points[i] + 100);
        lv_chart_set_next_value(chart, chart_set2, points[i] + 300);
        lv_chart_set_next_value(chart, chart_set3, points[i] + 500);
    }

    lv_obj_scroll_to_x(chart_wrapper, 300, LV_ANIM_OFF);

    lv_chart_set_type(chart, LV_CHART_TYPE_LINE);
    TEST_ASSERT_EQUAL_SCREENSHOT("widgets/chart_line_draw_hook.png");

    lv_chart_set_type(chart, LV_CHART_TYPE_BAR);
    TEST_ASSERT_EQUAL_SCREENSHOT("widgets/chart_bar_draw_hook.png");
}

void test_chart_scatter(void)
{
    lv_obj_center(chart);
    lv_obj_set_size(chart, LV_PCT(100), LV_PCT(100));

    lv_chart_set_type(chart, LV_CHART_TYPE_SCATTER);

    lv_chart_set_axis_range(chart, LV_CHART_AXIS_PRIMARY_X, 50, 100);
    lv_chart_set_axis_range(chart, LV_CHART_AXIS_PRIMARY_Y, 10, 20);

    lv_chart_set_point_count(chart, 3);
    lv_chart_series_t * ser = lv_chart_add_series(chart, red_color, LV_CHART_AXIS_PRIMARY_Y);
    lv_chart_set_next_value2(chart, ser, 50, 10);
    lv_chart_set_next_value2(chart, ser, 75, 12);
    lv_chart_set_next_value2(chart, ser, 100, 20);

    TEST_ASSERT_EQUAL_SCREENSHOT("widgets/chart_scatter.png");
}
void test_chart_curve(void)
{
    /*Create a chart*/
    lv_obj_set_size(chart, 400, 300);
    lv_obj_center(chart);
    lv_obj_set_style_bg_opa(chart, LV_OPA_50, LV_PART_INDICATOR);
    lv_obj_set_style_line_dash_gap(chart, 5, LV_PART_ITEMS);
    lv_obj_set_style_line_dash_width(chart, 10, LV_PART_ITEMS);
    lv_chart_set_type(chart, LV_CHART_TYPE_CURVE);
    lv_chart_set_point_count(chart, 15);

    lv_chart_series_t * ser1 = lv_chart_add_series(chart, lv_palette_main(LV_PALETTE_GREEN), LV_CHART_AXIS_PRIMARY_Y);
    lv_chart_series_t * ser2 = lv_chart_add_series(chart, lv_palette_main(LV_PALETTE_RED), LV_CHART_AXIS_SECONDARY_Y);

    lv_chart_set_next_value(chart, ser1, 10);
    lv_chart_set_next_value(chart, ser1, 20);
    lv_chart_set_next_value(chart, ser1, 30);
    lv_chart_set_next_value(chart, ser1, 80);
    lv_chart_set_next_value(chart, ser1, 90);
    lv_chart_set_next_value(chart, ser1, 90);
    lv_chart_set_next_value(chart, ser1, 90);
    lv_chart_set_next_value(chart, ser1, 10);
    lv_chart_set_next_value(chart, ser1, 20);
    lv_chart_set_next_value(chart, ser1, 10);
    lv_chart_set_next_value(chart, ser1, 40);
    lv_chart_set_next_value(chart, ser1, 60);
    lv_chart_set_next_value(chart, ser1, 60);
    lv_chart_set_next_value(chart, ser1, 40);
    lv_chart_set_next_value(chart, ser1, 45);

    lv_chart_set_next_value(chart, ser2, LV_CHART_POINT_NONE);
    lv_chart_set_next_value(chart, ser2, 40);
    lv_chart_set_next_value(chart, ser2, 50);
    lv_chart_set_next_value(chart, ser2, 60);
    lv_chart_set_next_value(chart, ser2, LV_CHART_POINT_NONE);
    lv_chart_set_next_value(chart, ser2, LV_CHART_POINT_NONE);
    lv_chart_set_next_value(chart, ser2, 80);
    lv_chart_set_next_value(chart, ser2, 80);
    lv_chart_set_next_value(chart, ser2, LV_CHART_POINT_NONE);
    lv_chart_set_next_value(chart, ser2, LV_CHART_POINT_NONE);
    lv_chart_set_next_value(chart, ser2, LV_CHART_POINT_NONE);
    lv_chart_set_next_value(chart, ser2, 45);
    lv_chart_set_next_value(chart, ser2, LV_CHART_POINT_NONE);
    lv_chart_set_next_value(chart, ser2, 55);
    lv_chart_set_next_value(chart, ser2, LV_CHART_POINT_NONE);

    TEST_ASSERT_EQUAL_SCREENSHOT("widgets/chart_curve" EXT_NAME);
}

static int32_t series_line_min_y;
static int32_t series_line_max_y;

static void series_line_points_cb(lv_event_t * e)
{
    lv_draw_dsc_t * base_dsc = lv_event_get_draw_dsc(e);
    if(lv_draw_dsc_get_type(base_dsc) != LV_DRAW_DSC_TYPE_LINE) return;

    lv_draw_line_dsc_t * line_dsc = lv_draw_dsc_get_line_dsc(base_dsc);
    if(line_dsc->base.part != LV_PART_ITEMS || line_dsc->points == NULL) return;

    for(int32_t i = 0; i < line_dsc->point_cnt; i++) {
        if(line_dsc->points[i].y == LV_DRAW_LINE_POINT_NONE) continue;
        series_line_min_y = LV_MIN(series_line_min_y, (int32_t)line_dsc->points[i].y);
        series_line_max_y = LV_MAX(series_line_max_y, (int32_t)line_dsc->points[i].y);
    }
}

void test_chart_line_out_of_range_values_are_not_clamped(void)
{
    lv_obj_set_size(chart, 300, 200);
    lv_obj_center(chart);
    lv_chart_set_type(chart, LV_CHART_TYPE_LINE);
    lv_chart_set_point_count(chart, 3);
    lv_chart_set_axis_range(chart, LV_CHART_AXIS_PRIMARY_Y, 0, 100);

    lv_chart_series_t * ser = lv_chart_add_series(chart, red_color, LV_CHART_AXIS_PRIMARY_Y);
    static const int32_t values[] = { -100, 50, 200 };
    lv_chart_set_series_values(chart, ser, values, 3);

    lv_obj_set_send_draw_dsc_events(chart, true);
    lv_obj_add_event_cb(chart, series_line_points_cb, LV_EVENT_DRAW_DSC_BEGIN, NULL);

    series_line_min_y = INT32_MAX;
    series_line_max_y = INT32_MIN;
    lv_refr_now(NULL);

    lv_area_t content;
    lv_obj_get_content_coords(chart, &content);

    /*The first and last values are out of the range so the line should leave the content area
     *instead of running along its bottom and top edge*/
    TEST_ASSERT_LESS_THAN_INT32(content.y1, series_line_min_y);
    TEST_ASSERT_GREATER_THAN_INT32(content.y2 + 1, series_line_max_y);
}

void test_chart_properties(void)
{
#if LV_USE_OBJ_PROPERTY
    lv_property_t prop;

    /* Test TYPE property */
    prop.id = LV_PROPERTY_CHART_TYPE;
    prop.num = LV_CHART_TYPE_BAR;
    TEST_ASSERT_TRUE(lv_obj_set_property(chart, &prop) == LV_RESULT_OK);
    TEST_ASSERT_EQUAL_INT(LV_CHART_TYPE_BAR, lv_obj_get_property(chart, LV_PROPERTY_CHART_TYPE).num);

    /* Test POINT_COUNT property */
    prop.id = LV_PROPERTY_CHART_POINT_COUNT;
    prop.num = 20;
    TEST_ASSERT_TRUE(lv_obj_set_property(chart, &prop) == LV_RESULT_OK);
    TEST_ASSERT_EQUAL_INT(20, lv_obj_get_property(chart, LV_PROPERTY_CHART_POINT_COUNT).num);

    /* Test UPDATE_MODE property */
    prop.id = LV_PROPERTY_CHART_UPDATE_MODE;
    prop.num = LV_CHART_UPDATE_MODE_CIRCULAR;
    TEST_ASSERT_TRUE(lv_obj_set_property(chart, &prop) == LV_RESULT_OK);
    TEST_ASSERT_EQUAL_INT(LV_CHART_UPDATE_MODE_CIRCULAR, lv_obj_get_property(chart, LV_PROPERTY_CHART_UPDATE_MODE).num);

    /* Test HOR_DIV_LINE_COUNT property */
    prop.id = LV_PROPERTY_CHART_HOR_DIV_LINE_COUNT;
    prop.num = 5;
    TEST_ASSERT_TRUE(lv_obj_set_property(chart, &prop) == LV_RESULT_OK);
    TEST_ASSERT_EQUAL_INT(5, lv_obj_get_property(chart, LV_PROPERTY_CHART_HOR_DIV_LINE_COUNT).num);

    /* Test VER_DIV_LINE_COUNT property */
    prop.id = LV_PROPERTY_CHART_VER_DIV_LINE_COUNT;
    prop.num = 7;
    TEST_ASSERT_TRUE(lv_obj_set_property(chart, &prop) == LV_RESULT_OK);
    TEST_ASSERT_EQUAL_INT(7, lv_obj_get_property(chart, LV_PROPERTY_CHART_VER_DIV_LINE_COUNT).num);

    /* Test CURVE_MODE property */
    prop.id = LV_PROPERTY_CHART_CURVE_MODE;
    prop.num = LV_CHART_CURVE_MODE_MONOTONE;
    TEST_ASSERT_TRUE(lv_obj_set_property(chart, &prop) == LV_RESULT_OK);
    TEST_ASSERT_EQUAL_INT(LV_CHART_CURVE_MODE_MONOTONE, lv_obj_get_property(chart, LV_PROPERTY_CHART_CURVE_MODE).num);
#endif
}

static uint32_t point_draw_cnt;

static void count_points_cb(lv_event_t * e)
{
    lv_draw_dsc_t * dsc = lv_event_get_param(e);
    if(dsc->part == LV_PART_INDICATOR && dsc->type == LV_DRAW_DSC_TYPE_FILL) point_draw_cnt++;
}

static lv_chart_series_t * curve_with_counted_points_create(uint32_t point_cnt)
{
    point_draw_cnt = 0;
    lv_obj_set_size(chart, 400, 300);
    lv_obj_center(chart);
    lv_obj_set_style_size(chart, 10, 10, LV_PART_INDICATOR);
    lv_chart_set_type(chart, LV_CHART_TYPE_CURVE);
    lv_chart_set_point_count(chart, point_cnt);
    lv_obj_set_send_draw_dsc_events(chart, true);
    lv_obj_add_event_cb(chart, count_points_cb, LV_EVENT_DRAW_DSC_BEGIN, NULL);
    return lv_chart_add_series(chart, red_color, LV_CHART_AXIS_PRIMARY_Y);
}

void test_chart_curve_draws_every_point_once(void)
{
    lv_chart_series_t * ser = curve_with_counted_points_create(5);
    lv_chart_set_all_values(chart, ser, 50);

    lv_obj_invalidate(chart);
    lv_refr_now(NULL);
    TEST_ASSERT_EQUAL_UINT32(5, point_draw_cnt);
}

void test_chart_curve_is_drawn_at_the_left_edge(void)
{
    lv_chart_series_t * ser = curve_with_counted_points_create(5);
    lv_chart_set_all_values(chart, ser, 50);
    lv_obj_set_align(chart, LV_ALIGN_LEFT_MID);

    lv_refr_now(NULL);
    point_draw_cnt = 0;
    lv_obj_invalidate(chart);
    lv_refr_now(NULL);
    TEST_ASSERT_EQUAL_UINT32(5, point_draw_cnt);
}

void test_chart_curve_does_not_draw_a_clipped_point(void)
{
    /*Only the first, leftmost point has a value*/
    lv_chart_series_t * ser = curve_with_counted_points_create(50);
    lv_chart_set_all_values(chart, ser, LV_CHART_POINT_NONE);
    lv_chart_set_series_value_by_id(chart, ser, 0, 50);

    /*Leave only the right side of the chart on the screen*/
    lv_obj_align(chart, LV_ALIGN_LEFT_MID, -300, 0);
    lv_refr_now(NULL);
    point_draw_cnt = 0;
    lv_obj_invalidate(chart);
    lv_refr_now(NULL);
    TEST_ASSERT_EQUAL_UINT32(0, point_draw_cnt);
}

/*Draw a flat section at 20% between two steep ones and get the lowest row with a pixel of the curve*/
static int32_t curve_get_lowest_row(lv_chart_curve_mode_t mode)
{
    lv_chart_set_curve_mode(chart, mode);
    lv_draw_buf_destroy(snapshot);
    snapshot = lv_snapshot_take(chart, LV_COLOR_FORMAT_ARGB8888);
    TEST_ASSERT_NOT_NULL(snapshot);
    lv_draw_buf_mapping_t mapping;
    TEST_ASSERT_EQUAL(LV_RESULT_OK, lv_draw_buf_map(snapshot, NULL, LV_DRAW_BUF_ACCESS_READ, &mapping));
    int32_t lowest = -1;
    for(int32_t y = 0; y < 200; y++) {
        const lv_color32_t * row = lv_draw_buf_mapping_goto_xy(&mapping, 0, y);
        for(int32_t x = 0; x < 200; x++) {
            if(row[x].red < 128) lowest = y;
        }
    }
    lv_draw_buf_unmap(&mapping);
    return lowest;
}

void test_chart_curve_mode_monotone_does_not_overshoot(void)
{
    lv_obj_remove_style_all(chart);
    lv_obj_set_size(chart, 200, 200);
    lv_obj_set_style_bg_opa(chart, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(chart, lv_color_white(), 0);
    lv_obj_set_style_line_width(chart, 2, LV_PART_ITEMS);
    lv_chart_set_type(chart, LV_CHART_TYPE_CURVE);
    lv_chart_set_div_line_count(chart, 0, 0);

    static const int32_t values[] = {100, 20, 20, 100};
    lv_chart_set_point_count(chart, 4);
    lv_chart_series_t * ser = lv_chart_add_series(chart, lv_color_black(), LV_CHART_AXIS_PRIMARY_Y);
    lv_chart_set_series_values(chart, ser, values, 4);

    /*The value 20 is at y = 160*/
    TEST_ASSERT_EQUAL(LV_CHART_CURVE_MODE_SMOOTH, lv_chart_get_curve_mode(chart));
    TEST_ASSERT_GREATER_THAN_INT32(170, curve_get_lowest_row(LV_CHART_CURVE_MODE_SMOOTH));
    TEST_ASSERT_INT32_WITHIN(2, 160, curve_get_lowest_row(LV_CHART_CURVE_MODE_MONOTONE));
}

static void curve_mode_example_create(lv_chart_curve_mode_t mode, const char * text, int32_t x_ofs)
{
    lv_obj_t * cont = lv_obj_create(active_screen);
    lv_obj_set_size(cont, 380, 360);
    lv_obj_align(cont, LV_ALIGN_CENTER, x_ofs, 0);
    lv_obj_set_flex_flow(cont, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(cont, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);

    lv_obj_t * curve_chart = lv_chart_create(cont);
    lv_obj_set_width(curve_chart, lv_pct(100));
    lv_obj_set_flex_grow(curve_chart, 1);
    lv_chart_set_type(curve_chart, LV_CHART_TYPE_CURVE);
    lv_chart_set_curve_mode(curve_chart, mode);

    static const int32_t values[] = {20, 20, 90, 90, 90, 20, 20, 50, 60};
    lv_chart_set_point_count(curve_chart, LV_ARRAYLEN(values));
    lv_chart_series_t * ser = lv_chart_add_series(curve_chart, red_color, LV_CHART_AXIS_PRIMARY_Y);
    lv_chart_set_series_values(curve_chart, ser, values, LV_ARRAYLEN(values));

    lv_obj_t * label = lv_label_create(cont);
    lv_label_set_text(label, text);
}

void test_chart_curve_mode(void)
{
    lv_obj_set_hidden(chart, true);
    curve_mode_example_create(LV_CHART_CURVE_MODE_SMOOTH, "SMOOTH: can go beyond the points", -200);
    curve_mode_example_create(LV_CHART_CURVE_MODE_MONOTONE, "MONOTONE: stays between the points", 200);

    TEST_ASSERT_EQUAL_SCREENSHOT("widgets/chart_curve_mode" EXT_NAME);
}

static int32_t col_cnt;
static int32_t col_max_w;

/*Draw 2 series of 20 points in 200 px and measure the columns in a row of pixels*/
static void measure_columns(lv_chart_type_t type, int32_t block_gap, int32_t ser_gap)
{
    lv_obj_remove_style_all(chart);
    lv_obj_set_size(chart, 200, 100);
    lv_obj_set_style_bg_opa(chart, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(chart, lv_color_white(), 0);
    lv_obj_set_style_pad_column(chart, block_gap, LV_PART_MAIN);
    lv_obj_set_style_pad_column(chart, ser_gap, LV_PART_ITEMS);
    lv_chart_set_type(chart, type);
    lv_chart_set_div_line_count(chart, 0, 0);
    lv_chart_set_point_count(chart, 20);
    for(uint32_t i = 0; i < 2; i++) {
        lv_chart_series_t * ser = lv_chart_add_series(chart, lv_color_black(), LV_CHART_AXIS_PRIMARY_Y);
        lv_chart_set_all_values(chart, ser, 40);
    }

    col_cnt = 0;
    col_max_w = 0;
    snapshot = lv_snapshot_take(chart, LV_COLOR_FORMAT_ARGB8888);
    TEST_ASSERT_NOT_NULL(snapshot);
    lv_draw_buf_mapping_t mapping;
    TEST_ASSERT_EQUAL(LV_RESULT_OK, lv_draw_buf_map(snapshot, NULL, LV_DRAW_BUF_ACCESS_READ, &mapping));
    const lv_color32_t * row = lv_draw_buf_mapping_goto_xy(&mapping, 0, 80);
    int32_t w = 0;
    for(int32_t x = 0; x < 200; x++) {
        if(row[x].red < 128) {
            if(w == 0) col_cnt++;
            w++;
            col_max_w = LV_MAX(col_max_w, w);
        }
        else {
            w = 0;
        }
    }
    lv_draw_buf_unmap(&mapping);
}

void test_chart_bar_gaps_larger_than_the_chart(void)
{
    measure_columns(LV_CHART_TYPE_BAR, 15, 0);
    TEST_ASSERT_EQUAL_INT32(20, col_cnt);
    /*The columns of the 2 series are next to each other*/
    TEST_ASSERT_EQUAL_INT32(2, col_max_w);

    /*The reported positions match the drawn columns: the first is at the left edge, the last at the right*/
    lv_chart_series_t * ser = lv_chart_get_series_next(chart, NULL);
    lv_point_t p;
    lv_chart_get_point_pos_by_id(chart, ser, 0, &p);
    TEST_ASSERT_EQUAL_INT32(0, p.x);
    lv_chart_get_point_pos_by_id(chart, ser, 19, &p);
    TEST_ASSERT_EQUAL_INT32(199, p.x);
    TEST_ASSERT_EQUAL_INT32(0, lv_chart_get_first_point_center_offset(chart));
}

void test_chart_bar_series_gaps_larger_than_the_block(void)
{
    measure_columns(LV_CHART_TYPE_BAR, 0, 15);
    TEST_ASSERT_GREATER_OR_EQUAL_INT32(20, col_cnt);
    TEST_ASSERT_EQUAL_INT32(1, col_max_w);

    lv_point_t p;
    lv_chart_get_point_pos_by_id(chart, lv_chart_get_series_next(chart, NULL), 0, &p);
    TEST_ASSERT_EQUAL_INT32(0, p.x);
}

void test_chart_stacked_gaps_larger_than_the_chart(void)
{
    measure_columns(LV_CHART_TYPE_STACKED, 15, 0);
    TEST_ASSERT_EQUAL_INT32(20, col_cnt);
    TEST_ASSERT_EQUAL_INT32(1, col_max_w);
}

void test_chart_bar_point_none_does_not_overflow(void)
{
    lv_obj_set_size(chart, 200, 150);
    lv_chart_set_type(chart, LV_CHART_TYPE_BAR);
    lv_chart_series_t * ser = lv_chart_add_series(chart, red_color, LV_CHART_AXIS_PRIMARY_Y);

    /*All points start as LV_CHART_POINT_NONE.*/
    lv_refr_now(NULL);

    /*Mixed populated and LV_CHART_POINT_NONE points.*/
    lv_chart_set_series_value_by_id(chart, ser, 0, 50);
    lv_refr_now(NULL);
}

void test_chart_set_type_should_keep_the_external_x_array(void)
{
    static int32_t x_points[4] = {10, 20, 30, 40};

    lv_chart_set_type(chart, LV_CHART_TYPE_SCATTER);
    lv_chart_set_point_count(chart, 4);
    lv_chart_series_t * ser = lv_chart_add_series(chart, red_color, LV_CHART_AXIS_PRIMARY_Y);
    lv_chart_set_series_ext_x_array(chart, ser, x_points);

    /*The array is owned by the user so it must not be freed*/
    lv_chart_set_type(chart, LV_CHART_TYPE_LINE);

    /*It must not be replaced either*/
    lv_chart_set_type(chart, LV_CHART_TYPE_SCATTER);
    TEST_ASSERT_EQUAL_PTR(x_points, lv_chart_get_series_x_array(chart, ser));
    TEST_ASSERT_EQUAL_INT32(40, x_points[3]);
}

void test_chart_external_x_array_can_be_set_before_the_scatter_type(void)
{
    static int32_t x_points[4] = {10, 20, 30, 40};

    lv_chart_set_point_count(chart, 4);
    lv_chart_series_t * ser = lv_chart_add_series(chart, red_color, LV_CHART_AXIS_PRIMARY_Y);
    lv_chart_set_series_ext_x_array(chart, ser, x_points);

    lv_chart_set_type(chart, LV_CHART_TYPE_SCATTER);
    TEST_ASSERT_EQUAL_PTR(x_points, lv_chart_get_series_x_array(chart, ser));
}

#endif
