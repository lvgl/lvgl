/**
 * @file lv_arclabel.c
 *
 */

/*********************
 *      INCLUDES
 *********************/

#include "lv_arclabel_private.h"

#if LV_USE_ARCLABEL

#include "../../core/lv_obj_class_private.h"
#include "../../core/lv_obj_event_private.h"
#include "../../core/lv_obj_private.h"
#include "../../misc/lv_area_private.h"
#include "../../misc/lv_array.h"
#include "../../lvgl_public.h"
#include "../../misc/lv_text_private.h"
#include "../../core/lv_obj_style_internal.h"

#if LV_USE_FLOAT
    #include <math.h>
    #include <float.h>
    #ifndef  M_PI
        #define M_PI 3.14159265358979323846264338327950288
    #endif
#else
    /* Use fixed point math for integer only platforms $ M_PI << 8 $ */
    #define M_PI 804
#endif

/*********************
 *      DEFINES
 *********************/

#define MY_CLASS (&lv_arclabel_class)

#define LV_ARCLABEL_DEBUG 0

/** Convert 1/64 pixels to pixels without rounding if floats are enabled*/
#define PX_FROM_64(value_64) ((lv_value_precise_t)(value_64) / 64)

/**********************
 *      TYPEDEFS
 **********************/

/** A glyph of the text. The glyphs which can't be separated form a unit, and are rotated together.
 * The fields ending with `_64` are in 1/64 pixels.*/
typedef struct {
    const lv_font_t * font;     /**< The font which has the glyph, or NULL if no font has it*/
    uint32_t glyph_id;          /**< ID of the glyph in `font`*/
    uint32_t character;         /**< The first character of the glyph. Used only if there is no font for it*/
    lv_color_t color;           /**< Color of the glyph*/
    int32_t width_64;           /**< Advance width of the glyph*/
    int32_t x_64;               /**< From the center of the unit to the center of the glyph*/
    int32_t y_64;               /**< Offset from the base line. Positive values mean downwards*/
    int32_t unit_width_64;      /**< Width of the unit*/
    int32_t unit_pos_64;        /**< Center of the unit. It grows in the direction of the text, so to left if it's RTL*/
} arc_glyph_t;

/** The whole text and its visible part. All positions are the center of a unit.*/
typedef struct {
    lv_array_t glyphs;          /**< Array of `arc_glyph_t`*/
    const arc_glyph_t * cut;    /**< The first glyph which is not visible, or NULL if all of them are visible*/
    int32_t radius;             /**< Radius of the base line in pixels*/
    int32_t first_pos_64;       /**< `unit_pos_64` of the first glyph*/
    lv_value_precise_t length;  /**< From the first to the last visible glyph or dot in pixels*/
    lv_value_precise_t dot_pos;     /**< Distance of the first dot of the ellipsis from the first glyph*/
    lv_value_precise_t dot_width;   /**< Width of a dot of the ellipsis*/
    bool is_rtl;                /**< true: the text starts on the right*/
} arc_layout_t;

/**********************
 *  STATIC PROTOTYPES
 **********************/

static void lv_arclabel_constructor(const lv_obj_class_t * class_p, lv_obj_t * obj);
static void lv_arclabel_destructor(const lv_obj_class_t * class_p, lv_obj_t * obj);
static void arclabel_draw_main(lv_event_t * e);
static void lv_arclabel_event(const lv_obj_class_t * class_p, lv_event_t * e);
static int32_t calc_radius(lv_obj_t * obj);
static void collect_glyphs(lv_obj_t * obj, arc_layout_t * layout);
static void calc_layout(lv_obj_t * obj, arc_layout_t * layout);
static lv_value_precise_t get_unit_pos(const arc_layout_t * layout, const arc_glyph_t * glyph);
static void draw_on_arc(lv_obj_t * obj, lv_layer_t * layer, const arc_layout_t * layout, lv_draw_letter_dsc_t * dsc,
                        lv_value_precise_t pos, lv_value_precise_t ofs_x, lv_value_precise_t ofs_y);
static lv_value_precise_t deg_to_rad(lv_value_precise_t deg, int32_t radius);
static lv_value_precise_t rad_to_deg(lv_value_precise_t rad, int32_t radius);

/**********************
 *  STATIC VARIABLES
 **********************/
const lv_obj_class_t lv_arclabel_class  = {
    .constructor_cb = lv_arclabel_constructor,
    .destructor_cb = lv_arclabel_destructor,
    .event_cb = lv_arclabel_event,
    .instance_size = sizeof(lv_arclabel_t),
    .editable = LV_OBJ_CLASS_EDITABLE_FALSE,
    .base_class = &lv_obj_class,
    .name = "arclabel",
};

/**********************
 *      MACROS
 **********************/

/**********************
 *   GLOBAL FUNCTIONS
 **********************/

lv_obj_t * lv_arclabel_create(lv_obj_t * parent)
{
    LV_LOG_INFO("begin");
    lv_obj_t * obj = lv_obj_class_create_obj(MY_CLASS, parent);
    lv_obj_class_init_obj(obj);
    return obj;
}

/*======================
 * Add/remove functions
 *=====================*/

/*
 * New object specific "add" or "remove" functions come here
 */

/*=====================
 * Setter functions
 *====================*/

void lv_arclabel_set_text(lv_obj_t * obj, const char * text)
{
    LV_CHECK_OBJ(obj, MY_CLASS, return);
    lv_arclabel_t * arclabel = (lv_arclabel_t *)obj;

    /*If text is NULL then just refresh with the current text*/
    if(text == NULL) text = arclabel->text;
    if(text == NULL) {
        lv_obj_invalidate(obj);
        return;
    }

    const size_t text_len = lv_strlen(text) + 1;

    /*If set its own text then reallocate it (maybe its size changed)*/
    if(arclabel->text == text && arclabel->static_txt == 0) {
        arclabel->text = lv_realloc(arclabel->text, text_len);
        LV_ASSERT_MALLOC(arclabel->text);
        if(arclabel->text == NULL) return;
    }
    else {
        /*Free the old text*/
        if(arclabel->text != NULL && arclabel->static_txt == 0) {
            lv_free(arclabel->text);
            arclabel->text = NULL;
        }

        arclabel->text = lv_malloc(text_len);
        LV_ASSERT_MALLOC(arclabel->text);
        if(arclabel->text == NULL) return;

        lv_strcpy(arclabel->text, text);

        /*Now the text is dynamically allocated*/
        arclabel->static_txt = 0;
    }

    lv_obj_invalidate(obj);
}

void lv_arclabel_set_text_fmt(lv_obj_t * obj, const char * fmt, ...)
{
    LV_CHECK_OBJ(obj, MY_CLASS, return);

    lv_arclabel_t * arclabel = (lv_arclabel_t *)obj;

    /*If text is NULL then refresh*/
    if(fmt == NULL) {
        lv_obj_invalidate(obj);
        return;
    }

    if(arclabel->text != NULL && arclabel->static_txt == 0) {
        lv_free(arclabel->text);
        arclabel->text = NULL;
    }

    va_list args;
    va_start(args, fmt);
    arclabel->text = lv_text_set_text_vfmt(fmt, args);
    va_end(args);
    arclabel->static_txt = 0; /*Now the text is dynamically allocated*/

    lv_obj_invalidate(obj);
}

void lv_arclabel_set_text_static(lv_obj_t * obj, const char * text)
{
    LV_CHECK_OBJ(obj, MY_CLASS, return);
    lv_arclabel_t * arclabel = (lv_arclabel_t *)obj;

    if(arclabel->static_txt == 0 && arclabel->text != NULL) {
        lv_free(arclabel->text);
        arclabel->text = NULL;
    }

    if(text != NULL) {
        arclabel->static_txt = 1;
        arclabel->text       = (char *)text;
    }

    lv_obj_invalidate(obj);
}

void lv_arclabel_set_angle_start(lv_obj_t * obj, lv_value_precise_t start)
{
    LV_CHECK_OBJ(obj, MY_CLASS, return);
    lv_arclabel_t * arc = (lv_arclabel_t *)obj;

    arc->angle_start = start;
    lv_obj_invalidate(obj);
}

void lv_arclabel_set_angle_size(lv_obj_t * obj, lv_value_precise_t size)
{
    LV_CHECK_OBJ(obj, MY_CLASS, return);
    lv_arclabel_t * arc = (lv_arclabel_t *)obj;

    arc->angle_size = size;
    lv_obj_invalidate(obj);
}

void lv_arclabel_set_offset(lv_obj_t * obj, int32_t offset)
{
    LV_CHECK_OBJ(obj, MY_CLASS, return);
    lv_arclabel_t * arc = (lv_arclabel_t *)obj;

    arc->offset = offset;
    lv_obj_invalidate(obj);
}

void lv_arclabel_set_dir(lv_obj_t * obj, lv_arclabel_dir_t dir)
{
    LV_CHECK_OBJ(obj, MY_CLASS, return);
    lv_arclabel_t * arc = (lv_arclabel_t *)obj;

    arc->dir = dir;
    lv_obj_invalidate(obj);
}

void lv_arclabel_set_recolor(lv_obj_t * obj, bool en)
{
    LV_CHECK_OBJ(obj, MY_CLASS, return);
    lv_arclabel_t * arc = (lv_arclabel_t *)obj;
    arc->recolor = en;
    lv_obj_invalidate(obj);
}

void lv_arclabel_set_radius(lv_obj_t * obj, uint32_t radius)
{
    LV_CHECK_OBJ(obj, MY_CLASS, return);
    lv_arclabel_t * arc = (lv_arclabel_t *)obj;

    arc->radius = radius;
    lv_obj_invalidate(obj);
}

void lv_arclabel_set_center_offset_x(lv_obj_t * obj, uint32_t x)
{
    LV_CHECK_OBJ(obj, MY_CLASS, return);
    lv_arclabel_t * arc = (lv_arclabel_t *)obj;

    arc->center_offset.x = x;
    lv_obj_invalidate(obj);
}

void lv_arclabel_set_center_offset_y(lv_obj_t * obj, uint32_t y)
{
    LV_CHECK_OBJ(obj, MY_CLASS, return);
    lv_arclabel_t * arc = (lv_arclabel_t *)obj;

    arc->center_offset.y = y;
    lv_obj_invalidate(obj);
}

void lv_arclabel_set_text_vertical_align(lv_obj_t * obj, lv_arclabel_text_align_t align)
{
    LV_CHECK_OBJ(obj, MY_CLASS, return);
    lv_arclabel_t * arc = (lv_arclabel_t *)obj;

    arc->text_align_v = align;
    lv_obj_invalidate(obj);
}

void lv_arclabel_set_text_horizontal_align(lv_obj_t * obj, lv_arclabel_text_align_t align)
{
    LV_CHECK_OBJ(obj, MY_CLASS, return);
    lv_arclabel_t * arc = (lv_arclabel_t *)obj;

    arc->text_align_h = align;
    lv_obj_invalidate(obj);
}

void lv_arclabel_set_overflow(lv_obj_t * obj, lv_arclabel_overflow_t overflow)
{
    LV_CHECK_OBJ(obj, MY_CLASS, return);
    lv_arclabel_t * arc = (lv_arclabel_t *)obj;

    arc->overflow = overflow;
    lv_obj_invalidate(obj);
}

void lv_arclabel_set_end_overlap(lv_obj_t * obj, bool overlap)
{
    LV_CHECK_OBJ(obj, MY_CLASS, return);
    lv_arclabel_t * arc = (lv_arclabel_t *)obj;

    arc->end_overlap = overlap;
    lv_obj_invalidate(obj);
}

/*=====================
 * Getter functions
 *====================*/

lv_value_precise_t lv_arclabel_get_angle_start(lv_obj_t * obj)
{
    LV_CHECK_OBJ(obj, MY_CLASS, return 0);
    return ((lv_arclabel_t *) obj)->angle_start;
}

lv_value_precise_t lv_arclabel_get_angle_size(lv_obj_t * obj)
{
    LV_CHECK_OBJ(obj, MY_CLASS, return 0);
    lv_arclabel_t * arclabel = (lv_arclabel_t *)obj;
    return arclabel->angle_size;
}

lv_arclabel_dir_t lv_arclabel_get_dir(const lv_obj_t * obj)
{
    LV_CHECK_OBJ(obj, MY_CLASS, return 0);
    return ((lv_arclabel_t *) obj)->dir;
}

bool lv_arclabel_get_recolor(lv_obj_t * obj)
{
    LV_CHECK_OBJ(obj, MY_CLASS, return false);
    return ((lv_arclabel_t *) obj)->recolor;
}

uint32_t lv_arclabel_get_radius(lv_obj_t * obj)
{
    LV_CHECK_OBJ(obj, MY_CLASS, return 0);
    return ((lv_arclabel_t *) obj)->radius;
}

uint32_t lv_arclabel_get_center_offset_x(lv_obj_t * obj)
{
    LV_CHECK_OBJ(obj, MY_CLASS, return 0);
    return ((lv_arclabel_t *) obj)->center_offset.x;
}

uint32_t lv_arclabel_get_center_offset_y(lv_obj_t * obj)
{
    LV_CHECK_OBJ(obj, MY_CLASS, return 0);
    return ((lv_arclabel_t *) obj)->center_offset.y;
}

lv_arclabel_text_align_t lv_arclabel_get_text_vertical_align(lv_obj_t * obj)
{
    LV_CHECK_OBJ(obj, MY_CLASS, return 0);
    return ((lv_arclabel_t *) obj)->text_align_v;
}

lv_arclabel_text_align_t lv_arclabel_get_text_horizontal_align(lv_obj_t * obj)
{
    LV_CHECK_OBJ(obj, MY_CLASS, return 0);
    return ((lv_arclabel_t *) obj)->text_align_h;
}

lv_arclabel_overflow_t lv_arclabel_get_overflow(lv_obj_t * obj)
{
    LV_CHECK_OBJ(obj, MY_CLASS, return 0);
    return ((lv_arclabel_t *) obj)->overflow;
}

bool lv_arclabel_get_end_overlap(lv_obj_t * obj)
{
    LV_CHECK_OBJ(obj, MY_CLASS, return false);
    return ((lv_arclabel_t *) obj)->end_overlap;
}

lv_value_precise_t lv_arclabel_get_text_angle(lv_obj_t * obj)
{
    LV_CHECK_OBJ(obj, MY_CLASS, return 0);

    arc_layout_t layout;
    calc_layout(obj, &layout);
    lv_array_deinit(&layout.glyphs);
    return rad_to_deg(layout.length, layout.radius);
}

/*=====================
 * Other functions
 *====================*/

/**********************
 *   STATIC FUNCTIONS
 **********************/

static void lv_arclabel_constructor(const lv_obj_class_t * class_p, lv_obj_t * obj)
{
    LV_UNUSED(class_p);
    LV_TRACE_OBJ_CREATE("begin");
    LV_ASSERT(obj != NULL);

    lv_arclabel_t * arc = (lv_arclabel_t *)obj;

    arc->angle_start = 0;
    arc->angle_size  = 360;
    arc->dir = LV_ARCLABEL_DIR_CLOCKWISE;
    arc->recolor = false;
    arc->overflow = LV_ARCLABEL_OVERFLOW_CLIP;
    arc->end_overlap = true;

    lv_arclabel_set_text_static(obj, LV_ARCLABEL_DEFAULT_TEXT);

    lv_obj_set_clickable(obj, false);
    lv_obj_set_scroll_chain(obj, false);
    lv_obj_set_scrollable(obj, false);

    LV_TRACE_OBJ_CREATE("finished");
}

static void lv_arclabel_destructor(const lv_obj_class_t * class_p, lv_obj_t * obj)
{
    LV_UNUSED(class_p);
    LV_ASSERT(obj != NULL);

    lv_arclabel_t * arclabel = (lv_arclabel_t *)obj;
    if(!arclabel->static_txt) lv_free(arclabel->text);
    arclabel->text = NULL;
}

static void lv_arclabel_event(const lv_obj_class_t * class_p, lv_event_t * e)
{
    LV_UNUSED(class_p);
    LV_ASSERT(e != NULL);

    /*Call the ancestor's event handler*/
    const lv_result_t res = lv_obj_event_base(MY_CLASS, e);
    if(res != LV_RESULT_OK) return;

    const lv_event_code_t code = lv_event_get_code(e);

    if(code == LV_EVENT_DRAW_MAIN) {
        arclabel_draw_main(e);
    }
}

static void arclabel_draw_main(lv_event_t * e)
{
    LV_ASSERT(e != NULL);
    lv_obj_t * obj = lv_event_get_current_target(e);
    LV_ASSERT(obj != NULL);
    lv_arclabel_t * arclabel = (lv_arclabel_t *)obj;

    lv_layer_t * layer = lv_event_get_layer(e);

    const lv_font_t * font = lv_obj_get_style_text_font_internal(obj, LV_PART_MAIN);
    const lv_opa_t opa = LV_OPA_MIX2(layer->opa, lv_obj_get_style_text_opa_internal(obj, LV_PART_MAIN));
    const int32_t letter_space = lv_obj_get_style_text_letter_space_internal(obj, LV_PART_MAIN);

    arc_layout_t layout;
    calc_layout(obj, &layout);
    const int32_t arc_r = layout.radius;
    const lv_value_precise_t total_visible_angle = rad_to_deg(layout.length, arc_r);

    const int32_t offset = arclabel->offset;
    const lv_value_precise_t angle_offset = rad_to_deg(offset, arc_r);

    lv_value_precise_t angle_start = 0;
    switch(arclabel->text_align_h) {
        case LV_ARCLABEL_TEXT_ALIGN_LEADING:
            angle_start = angle_offset;
            break;
        case LV_ARCLABEL_TEXT_ALIGN_CENTER:
            angle_start = (arclabel->angle_size + angle_offset - total_visible_angle) / 2;
            break;
        case LV_ARCLABEL_TEXT_ALIGN_TRAILING:
            angle_start = arclabel->angle_size - total_visible_angle;
            break;
        default:
            break;
    }

    const lv_value_precise_t arc_length = deg_to_rad(arclabel->angle_size, arc_r);
    const lv_value_precise_t start_pos = deg_to_rad(angle_start, arc_r);
    const bool clip = arclabel->overflow != LV_ARCLABEL_OVERFLOW_VISIBLE;

    const uint32_t glyph_cnt = lv_array_size(&layout.glyphs);
    uint32_t i;
    for(i = 0; i < glyph_cnt; i++) {
        const arc_glyph_t * glyph = lv_array_at(&layout.glyphs, i);
        if(layout.cut && glyph->unit_pos_64 >= layout.cut->unit_pos_64) continue;

        /*There can be characters without anything to draw. Without font draw a placeholder.*/
        if(glyph->font && glyph->glyph_id == LV_FONT_GLYPH_ID_NONE) continue;

        /*A right to left text starts at the end of its place on the arc*/
        const lv_value_precise_t unit_pos = get_unit_pos(&layout, glyph);
        const lv_value_precise_t pos = start_pos + (layout.is_rtl ? layout.length - unit_pos : unit_pos);
        if(clip && pos - PX_FROM_64(glyph->unit_width_64) - letter_space > arc_length) continue;

        lv_draw_letter_dsc_t dsc;
        lv_draw_letter_dsc_init(&dsc);
        dsc.color = glyph->color;
        dsc.opa = opa;
        if(glyph->font) {
            dsc.font = glyph->font;
            dsc.glyph_id = glyph->glyph_id;
            dsc.pivot.x = lv_typesetting_64_to_px(glyph->width_64) / 2;
        }
        else {
            dsc.font = font;
            dsc.unicode = glyph->character;
        }
        draw_on_arc(obj, layer, &layout, &dsc, pos, PX_FROM_64(glyph->x_64), PX_FROM_64(glyph->y_64));
    }

    if(layout.cut && arclabel->overflow == LV_ARCLABEL_OVERFLOW_ELLIPSIS) {
        lv_draw_letter_dsc_t dsc;
        lv_draw_letter_dsc_init(&dsc);
        dsc.color = layout.cut->color;
        dsc.opa = opa;
        dsc.font = font;
        dsc.unicode = '.';
        for(i = 0; i < 3; i++) {
            const lv_value_precise_t dot_pos = layout.dot_pos + (layout.dot_width + letter_space) * (int32_t)i;
            const lv_value_precise_t pos = start_pos + (layout.is_rtl ? layout.length - dot_pos : dot_pos);
            if(pos - layout.dot_width - letter_space > arc_length) continue;
            draw_on_arc(obj, layer, &layout, &dsc, pos, 0, 0);
        }
    }

    lv_array_deinit(&layout.glyphs);
}

/**
 * Get the radius of the circle where the base line of the text is
 */
static int32_t calc_radius(lv_obj_t * obj)
{
    lv_arclabel_t * arclabel = (lv_arclabel_t *)obj;

    lv_area_t coords;
    lv_obj_get_content_coords(obj, &coords);

    const lv_font_t * font = lv_obj_get_style_text_font_internal(obj, LV_PART_MAIN);
    const int32_t line_height = font->line_height;
    const int32_t base_line = font->base_line;
    int32_t arc_r_delta = 0;
    int32_t arc_r = arclabel->radius;

    if(arc_r == LV_SIZE_CONTENT) arc_r = LV_PCT(100);
    if(LV_COORD_IS_PCT(arc_r)) {
        const int32_t width = lv_area_get_width(&coords);
        const int32_t height = lv_area_get_height(&coords);
        arc_r = lv_pct_to_px(arc_r, LV_MIN(width, height)) / 2;
    }

    switch(arclabel->text_align_v) {
        case LV_ARCLABEL_TEXT_ALIGN_LEADING:
            arc_r_delta = line_height - base_line;
            break;
        case LV_ARCLABEL_TEXT_ALIGN_CENTER:
            arc_r_delta = line_height / 2 - base_line;
            break;
        case LV_ARCLABEL_TEXT_ALIGN_TRAILING:
            arc_r_delta = -base_line;
            break;
        default:
            break;
    }

    arc_r += arclabel->dir == LV_ARCLABEL_DIR_CLOCKWISE ? -arc_r_delta : arc_r_delta;
    return arc_r;
}

/**
 * Shape the text and collect its glyphs. New lines are ignored, everything is in one line.
 * @param obj       pointer to an arc label
 * @param layout    store the result here
 */
static void collect_glyphs(lv_obj_t * obj, arc_layout_t * layout)
{
    lv_arclabel_t * arclabel = (lv_arclabel_t *)obj;
    lv_array_init(&layout->glyphs, LV_ARRAY_DEFAULT_CAPACITY, sizeof(arc_glyph_t));
    if(layout->glyphs.data == NULL || arclabel->text == NULL) return;

    const lv_color_t color = lv_obj_get_style_text_color_internal(obj, LV_PART_MAIN);
    lv_typesetting_attributes_t attributes;
    lv_typesetting_attributes_init(&attributes);
    attributes.letter_space = lv_obj_get_style_text_letter_space_internal(obj, LV_PART_MAIN);
    attributes.base_dir = lv_obj_get_style_base_dir_internal(obj, LV_PART_MAIN);
    if(arclabel->recolor) attributes.flags = LV_TEXT_FLAG_RECOLOR;

    lv_typesetting_shape_state_t ts;
    lv_typesetting_line_t line;
    lv_text_recolor_t recolor = {0};
    int32_t line_pos_64 = 0;
    bool out_of_memory = false;

    lv_typesetting_shape_begin(&ts, arclabel->text, lv_obj_get_style_text_font_internal(obj, LV_PART_MAIN), &attributes);
    layout->is_rtl = ts.attributes.base_dir == LV_BASE_DIR_RTL;

    while(!out_of_memory && lv_typesetting_shape_line(&ts, &line)) {
        if(line.glyph_cnt == 0) continue;
        if(!lv_array_resize(&layout->glyphs, lv_array_size(&layout->glyphs) + line.glyph_cnt)) break;

        /*Spaces can hang out on both sides*/
        int32_t line_left = line.glyphs[0].x_64;
        int32_t line_right = line_left + line.glyphs[0].adv_w_64;
        uint32_t i;
        for(i = 1; i < line.glyph_cnt; i++) {
            line_left = LV_MIN(line_left, line.glyphs[i].x_64);
            line_right = LV_MAX(line_right, line.glyphs[i].x_64 + line.glyphs[i].adv_w_64);
        }

        uint32_t unit_end;
        for(i = 0; i < line.glyph_cnt && !out_of_memory; i = unit_end) {
            /*The glyphs with the same text index belong together, e.g. a Thai consonant and its vowel.
             *They are rotated together too, so that they keep their position compared to each other.*/
            const uint32_t text_index = line.glyphs[i].text_index;
            int32_t left = INT32_MAX;
            int32_t right = INT32_MIN;
            for(unit_end = i; unit_end < line.glyph_cnt && line.glyphs[unit_end].text_index == text_index; unit_end++) {
                const lv_typesetting_glyph_t * glyph = &line.glyphs[unit_end];
                if(glyph->adv_w_64 <= 0) continue;
                left = LV_MIN(left, glyph->x_64);
                right = LV_MAX(right, glyph->x_64 + glyph->adv_w_64);
            }
            if(left > right) left = right = line.glyphs[i].x_64;
            const int32_t center = (left + right) / 2;

            if(arclabel->recolor) lv_text_recolor_go_to(&recolor, arclabel->text, text_index, color);

            for(; i < unit_end && !out_of_memory; i++) {
                const lv_typesetting_glyph_t * glyph = &line.glyphs[i];
                arc_glyph_t arc_glyph;
                arc_glyph.font = glyph->font;
                arc_glyph.glyph_id = glyph->glyph_id;
                arc_glyph.character = lv_text_encoded_next(&arclabel->text[text_index], NULL);
                arc_glyph.color = recolor.cmd_state == LV_TEXT_CMD_STATE_IN ? recolor.color : color;
                arc_glyph.width_64 = glyph->adv_w_64;
                arc_glyph.x_64 = glyph->x_64 + glyph->adv_w_64 / 2 - center;
                arc_glyph.y_64 = glyph->y_64;
                arc_glyph.unit_width_64 = right - left;
                arc_glyph.unit_pos_64 = line_pos_64 + (layout->is_rtl ? line_right - center : center - line_left);
                out_of_memory = lv_array_push_back(&layout->glyphs, &arc_glyph) != LV_RESULT_OK;
            }
        }
        line_pos_64 += line_right - line_left + attributes.letter_space * 64;
    }
    lv_typesetting_shape_end(&ts);
}

/**
 * Shape the text and find the part of it which fits on the arc
 * @param obj       pointer to an arc label
 * @param layout    store the result here. Its `glyphs` has to be freed with `lv_array_deinit()`
 */
static void calc_layout(lv_obj_t * obj, arc_layout_t * layout)
{
    lv_arclabel_t * arclabel = (lv_arclabel_t *)obj;
    lv_memzero(layout, sizeof(*layout));
    layout->radius = calc_radius(obj);
    collect_glyphs(obj, layout);

    const uint32_t glyph_cnt = lv_array_size(&layout->glyphs);
    if(glyph_cnt == 0) return;

    /*In a mixed text the glyphs are not in visual order, so find the first and the last one*/
    const arc_glyph_t * glyphs = lv_array_front(&layout->glyphs);
    const arc_glyph_t * first = &glyphs[0];
    const arc_glyph_t * last = &glyphs[0];
    uint32_t i;
    for(i = 1; i < glyph_cnt; i++) {
        if(glyphs[i].unit_pos_64 < first->unit_pos_64) first = &glyphs[i];
        if(glyphs[i].unit_pos_64 > last->unit_pos_64) last = &glyphs[i];
    }
    layout->first_pos_64 = first->unit_pos_64;

    const int32_t letter_space = lv_obj_get_style_text_letter_space_internal(obj, LV_PART_MAIN);
    lv_value_precise_t available = deg_to_rad(arclabel->angle_size, layout->radius);
    lv_value_precise_t ellipsis_length = 0;
    if(arclabel->overflow == LV_ARCLABEL_OVERFLOW_ELLIPSIS) {
        layout->dot_width = lv_font_get_glyph_width(lv_obj_get_style_text_font_internal(obj, LV_PART_MAIN), '.', '.');
        ellipsis_length = 3 * layout->dot_width + 2 * letter_space;
        available = LV_MAX(available - ellipsis_length, 0);
    }

    /*Find the first glyph which doesn't fit*/
    const arc_glyph_t * cut = NULL;
    for(i = 0; i < glyph_cnt; i++) {
        const lv_value_precise_t end_width = arclabel->end_overlap ? 0 :
                                             PX_FROM_64(first->unit_width_64 + glyphs[i].unit_width_64) / 2 +
                                             letter_space;
        if(get_unit_pos(layout, &glyphs[i]) + end_width <= available) continue;
        if(cut == NULL || glyphs[i].unit_pos_64 < cut->unit_pos_64) cut = &glyphs[i];
    }

    if(cut == NULL) {
        layout->length = get_unit_pos(layout, last);
        return;
    }

    if(arclabel->overflow == LV_ARCLABEL_OVERFLOW_VISIBLE) {
        layout->length = get_unit_pos(layout, cut);
        return;
    }

    /*Find the last visible glyph*/
    layout->cut = cut;
    last = NULL;
    for(i = 0; i < glyph_cnt; i++) {
        if(glyphs[i].unit_pos_64 >= cut->unit_pos_64) continue;
        if(last == NULL || glyphs[i].unit_pos_64 > last->unit_pos_64) last = &glyphs[i];
    }
    if(last) {
        layout->length = get_unit_pos(layout, last);
        layout->dot_pos = layout->length + (PX_FROM_64(last->unit_width_64) + layout->dot_width) / 2 + letter_space;
    }
    layout->length += ellipsis_length;
}

/**
 * Get the distance of a glyph's unit from the first unit of the text in pixels
 */
static lv_value_precise_t get_unit_pos(const arc_layout_t * layout, const arc_glyph_t * glyph)
{
    return PX_FROM_64(glyph->unit_pos_64 - layout->first_pos_64);
}

/**
 * Draw a glyph or a character on the arc
 * @param obj       pointer to an arc label
 * @param layer     the target layer
 * @param layout    the layout of the text
 * @param dsc       describes what to draw. The rotation is set by this function.
 * @param pos       where to draw, measured on the arc from its start in pixels
 * @param ofs_x     move the glyph this much to the right after the rotation
 * @param ofs_y     move the glyph this much downwards after the rotation, that is, towards its bottom
 */
static void draw_on_arc(lv_obj_t * obj, lv_layer_t * layer, const arc_layout_t * layout, lv_draw_letter_dsc_t * dsc,
                        lv_value_precise_t pos, lv_value_precise_t ofs_x, lv_value_precise_t ofs_y)
{
    lv_arclabel_t * arclabel = (lv_arclabel_t *)obj;
    const bool clockwise = arclabel->dir == LV_ARCLABEL_DIR_CLOCKWISE;
    const int32_t radius = layout->radius;
    if(!clockwise) pos = deg_to_rad(arclabel->angle_size, radius) - pos;
    const lv_value_precise_t angle = arclabel->angle_start + rad_to_deg(pos, radius);

    /*Clockwise the bottom of the glyphs is towards the center, counter-clockwise it's outwards*/
    const lv_value_precise_t r = clockwise ? radius - ofs_y : radius + ofs_y;
    const lv_value_precise_t side = clockwise ? ofs_x : -ofs_x;
#if LV_USE_FLOAT
    const lv_value_precise_t cos_value = cosf(deg_to_rad(angle, 1));
    const lv_value_precise_t sin_value = sinf(deg_to_rad(angle, 1));
    const lv_value_precise_t x = cos_value * r - sin_value * side;
    const lv_value_precise_t y = sin_value * r + cos_value * side;
#else
    const lv_value_precise_t x = (lv_trigo_cos(angle) * r - lv_trigo_sin(angle) * side) / 32767;
    const lv_value_precise_t y = (lv_trigo_sin(angle) * r + lv_trigo_cos(angle) * side) / 32767;
#endif

    lv_area_t coords;
    lv_obj_get_content_coords(obj, &coords);
    const int32_t center_x = lv_area_get_width(&coords) / 2 + coords.x1 + arclabel->center_offset.x;
    const int32_t center_y = lv_area_get_height(&coords) / 2 + coords.y1 + arclabel->center_offset.y;
    const lv_point_t point = {
        (int32_t)(x + (lv_value_precise_t)center_x),
        (int32_t)(y + (lv_value_precise_t)center_y),
    };

    dsc->rotation = (int32_t)((clockwise ? angle + 90 : angle - 90) * 10);
    lv_draw_letter(layer, dsc, &point);

#if LV_ARCLABEL_DEBUG
    lv_draw_line_dsc_t line_dsc;
    lv_draw_line_dsc_init(&line_dsc);
    line_dsc.color = lv_color_make(0x11, 0x45, 0x14);
    line_dsc.opa = LV_OPA_30;
    line_dsc.width = 2;
    line_dsc.p1 = (lv_point_precise_t) {
        .x = point.x,
        .y = point.y
    };
    line_dsc.p2 = (lv_point_precise_t) {
        .x = lv_area_get_width(&coords) / 2 + coords.x1,
        .y = lv_area_get_height(&coords) / 2 + coords.y1
    };

    lv_draw_line(layer, &line_dsc);
#endif
}

static lv_value_precise_t deg_to_rad(lv_value_precise_t deg, int32_t radius)
{
#if LV_USE_FLOAT
    return (lv_value_precise_t)((double)(deg * radius) * M_PI / 180);
#else
    return (lv_value_precise_t)((deg * radius * M_PI / 180) >> 8);
#endif
}

static lv_value_precise_t rad_to_deg(lv_value_precise_t rad, int32_t radius)
{
#if LV_USE_FLOAT
    return (lv_value_precise_t)((double)(rad * 180) / M_PI / radius);
#else
    return (lv_value_precise_t)(((rad * 180) << 8) / M_PI / radius);
#endif
}

#endif
