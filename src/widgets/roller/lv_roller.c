/**
 * @file lv_roller.c
 *
 */

/*********************
 *      INCLUDES
 *********************/
#include "lv_roller_private.h"
#if LV_USE_ROLLER != 0

#include "../label/lv_label_private.h"
#include "../../misc/lv_area_private.h"
#include "../../misc/lv_anim_private.h"
#include "../../core/lv_obj_private.h"
#include "../../core/lv_obj_class_private.h"
#include "../../lvgl_public.h"
#include "../../misc/lv_text_ap.h"
#include "../../misc/lv_text_private.h"
#include "../../draw/lv_draw_private.h"
#include "../../indev/lv_indev_scroll.h"
#include "../../indev/lv_indev_private.h"
#include "../../core/lv_observer_private.h"
#include "../../font/lv_font_private.h"
#include "../../core/lv_obj_style_internal.h"

/*********************
 *      DEFINES
 *********************/
#define MY_CLASS (&lv_roller_class)
#define MY_CLASS_LABEL &lv_roller_label_class
#define EXTRA_INF_SIZE      1000 /*[px]: add the options multiple times until getting this height*/

/**********************
 *      TYPEDEFS
 **********************/

/**********************
 *  STATIC PROTOTYPES
 **********************/
static void lv_roller_constructor(const lv_obj_class_t * class_p, lv_obj_t * obj);
static void lv_roller_destructor(const lv_obj_class_t * class_p, lv_obj_t * obj);
static void lv_roller_event(const lv_obj_class_t * class_p, lv_event_t * e);
static void remove_options_translation_tag(lv_obj_t * obj);
static void lv_roller_label_event(const lv_obj_class_t * class_p, lv_event_t * e);
static void draw_main(lv_event_t * e);
static void draw_main_text(lv_obj_t * roller_obj, lv_layer_t * layer);
static void get_sel_area(lv_obj_t * obj, lv_area_t * sel_area);
static void refr_position(lv_obj_t * obj, lv_anim_enable_t anim_en);
static lv_result_t release_handler(lv_obj_t * obj);
static void inf_normalize(lv_obj_t * obj);
static lv_obj_t * get_label(const lv_obj_t * obj);
static int32_t get_text_width(const lv_obj_t * obj, lv_part_t part);
static void scroll_anim_completed_cb(lv_anim_t * a);
static void set_y_anim(void * obj, int32_t v);
static void transform_vect_recursive(lv_obj_t * roller, lv_point_t * vect);
static lv_result_t update_options(lv_obj_t * obj, const char * options, lv_roller_mode_t mode);
static int32_t find_option_index(const char * options, const char * sel_opt);

#if LV_USE_OBSERVER
    static void roller_value_changed_event_cb(lv_event_t * e);
    static void roller_value_observer_cb(lv_observer_t * observer, lv_subject_t * subject);
#endif /*LV_USE_OBSERVER*/

/**********************
 *  STATIC VARIABLES
 **********************/
#if LV_USE_OBJ_PROPERTY
static const lv_property_ops_t lv_roller_properties[] = {
    {
        .id = LV_PROPERTY_ROLLER_OPTIONS,
        .setter = lv_roller_set_options,
        .getter = lv_roller_get_options,
    },
    {
        .id = LV_PROPERTY_ROLLER_SELECTED,
        .setter = lv_roller_set_selected,
        .getter = lv_roller_get_selected,
    },
    {
        .id = LV_PROPERTY_ROLLER_VISIBLE_ROW_COUNT,
        .setter = lv_roller_set_visible_row_count,
        .getter = NULL,
    },
};
#endif

const lv_obj_class_t lv_roller_class = {
    .constructor_cb = lv_roller_constructor,
    .destructor_cb = lv_roller_destructor,
    .event_cb = lv_roller_event,
    .width_def = LV_SIZE_CONTENT,
    .height_def = LV_DPI_DEF,
    .instance_size = sizeof(lv_roller_t),
    .editable = LV_OBJ_CLASS_EDITABLE_TRUE,
    .group_def = LV_OBJ_CLASS_GROUP_DEF_TRUE,
    .base_class = &lv_obj_class,
    .name = "lv_roller",
    LV_PROPERTY_CLASS_FIELDS(roller, ROLLER)
};

const lv_obj_class_t lv_roller_label_class  = {
    .event_cb = lv_roller_label_event,
    .instance_size = sizeof(lv_label_t),
    .base_class = &lv_label_class,
    .name = "lv_roller_label",
};

/**********************
 *      MACROS
 **********************/

/**********************
 *   GLOBAL FUNCTIONS
 **********************/

lv_obj_t * lv_roller_create(lv_obj_t * parent)
{
    LV_LOG_INFO("begin");
    lv_obj_t * obj = lv_obj_class_create_obj(MY_CLASS, parent);
    lv_obj_class_init_obj(obj);
    return obj;
}

/*=====================
 * Setter functions
 *====================*/

void lv_roller_set_options(lv_obj_t * obj, const char * options, lv_roller_mode_t mode)
{
    LV_CHECK_OBJ(obj, MY_CLASS, return);
    LV_CHECK_ARG(options != NULL, return);

    lv_result_t res = update_options(obj, options, mode);
    if(res == LV_RESULT_INVALID) {
        LV_LOG_WARN("Couldn't set the new options");
        return;
    }
    remove_options_translation_tag(obj);
}

#if LV_USE_TRANSLATION
void lv_roller_set_options_translation_tag(lv_obj_t * obj, const char * tag, lv_roller_mode_t mode)
{
    LV_CHECK_OBJ(obj, MY_CLASS, return);
    LV_CHECK_ARG(tag && tag[0] != '\0', return);

    lv_roller_t * roller = (lv_roller_t *)obj;

    char * new_tag = lv_strdup(tag);
    LV_ASSERT_MALLOC(new_tag);
    if(!new_tag) {
        LV_LOG_WARN("Failed to allocate memory for new tag");
        return;
    }

    lv_result_t res = update_options(obj, lv_tr(tag), mode);
    if(res == LV_RESULT_INVALID) {
        LV_LOG_WARN("Couldn't set the new translated options");
        lv_free(new_tag);
        return;
    }

    if(roller->options_translation_tag) {
        lv_free(roller->options_translation_tag);
    }
    roller->options_translation_tag = new_tag;

}
#endif /*LV_USE_TRANSLATION*/

void lv_roller_set_selected(lv_obj_t * obj, uint32_t sel_opt, lv_anim_enable_t anim)
{
    LV_CHECK_OBJ(obj, MY_CLASS, return);

    /*Set the value even if it's the same as the current value because
     *if moving to the next option with an animation which was just deleted in the PRESS Call the ancestor's event handler
     *nothing will continue the animation.*/

    lv_roller_t * roller = (lv_roller_t *)obj;

    /*In infinite mode interpret the new ID relative to the currently visible "page"*/
    if(roller->mode == LV_ROLLER_MODE_INFINITE) {
        uint32_t real_option_cnt = roller->option_cnt / roller->inf_page_cnt;
        uint32_t current_page = roller->sel_opt_id / real_option_cnt;
        /*Set by the user to e.g. 0, 1, 2, 3...
         *Upscale the value to the current page*/
        if(sel_opt < real_option_cnt) {
            uint32_t act_opt = roller->sel_opt_id - current_page * real_option_cnt;
            int32_t sel_opt_signed = sel_opt;
            /*Huge jump? Probably from last to first or first to last option.*/
            if((uint32_t)LV_ABS((int16_t)(act_opt - sel_opt)) > real_option_cnt / 2) {
                if(act_opt > sel_opt) sel_opt_signed += real_option_cnt;
                else sel_opt_signed -= real_option_cnt;
            }
            sel_opt = sel_opt_signed + real_option_cnt * current_page;
        }
    }

    roller->sel_opt_id     = sel_opt < roller->option_cnt ? sel_opt : roller->option_cnt - 1;
    roller->sel_opt_id_ori = roller->sel_opt_id;

    refr_position(obj, anim);
}

bool lv_roller_set_selected_str(lv_obj_t * obj, const char * sel_opt, lv_anim_enable_t anim)
{
    LV_CHECK_OBJ(obj, MY_CLASS, return false);
    LV_CHECK_ARG(sel_opt != NULL, return false);
    if(lv_roller_get_option_count(obj) == 0) return false;

    const char * options = lv_roller_get_options(obj);
    int32_t idx = find_option_index(options, sel_opt);
#if LV_USE_ARABIC_PERSIAN_CHARS
    if(idx < 0) {
        char * ap_buf = lv_malloc(lv_text_ap_strlen(sel_opt) + 1);
        LV_ASSERT_MALLOC(ap_buf);
        if(ap_buf == NULL) {
            LV_LOG_WARN("Couldn't allocate buffer for the Arabic conversion");
            return false;
        }
        lv_text_ap_proc(sel_opt, ap_buf);
        idx = find_option_index(options, ap_buf);
        lv_free(ap_buf);
    }
#endif

    if(idx < 0) return false;

    lv_roller_set_selected(obj, (uint32_t)idx, anim);
    return true;
}

void lv_roller_set_visible_row_count(lv_obj_t * obj, uint32_t row_cnt)
{
    LV_CHECK_OBJ(obj, MY_CLASS, return);

    const lv_font_t * font = lv_obj_get_style_text_font_internal(obj, LV_PART_MAIN);
    int32_t line_space = lv_obj_get_style_text_line_space_internal(obj, LV_PART_MAIN);
    int32_t border_width = lv_obj_get_style_border_width_internal(obj, LV_PART_MAIN);
    lv_obj_set_height(obj, (lv_font_get_line_height_internal(font) + line_space) * row_cnt + 2 * border_width);
}

/*=====================
 * Getter functions
 *====================*/

uint32_t lv_roller_get_selected(const lv_obj_t * obj)
{
    LV_CHECK_OBJ(obj, MY_CLASS, return 0);

    lv_roller_t * roller = (lv_roller_t *)obj;
    if(roller->mode == LV_ROLLER_MODE_INFINITE) {
        uint32_t real_id_cnt = roller->option_cnt / roller->inf_page_cnt;
        return roller->sel_opt_id % real_id_cnt;
    }
    else {
        return roller->sel_opt_id;
    }
}

void lv_roller_get_selected_str(const lv_obj_t * obj, char * buf, uint32_t buf_size)
{
    LV_CHECK_OBJ(obj, MY_CLASS, return);
    LV_CHECK_ARG(buf != NULL, return);

    if(lv_roller_get_option_str(obj, lv_roller_get_selected(obj), buf, buf_size) != LV_RESULT_OK) {
        buf[0] = '\0';
    }
}

/**
 * Get the options of a roller
 * @param obj    pointer to roller object
 * @return the options separated by '\n'-s (E.g. "Option1\nOption2\nOption3")
 */
const char * lv_roller_get_options(const lv_obj_t * obj)
{
    LV_CHECK_OBJ(obj, MY_CLASS, return NULL);

    return lv_label_get_text(get_label(obj));
}

uint32_t lv_roller_get_option_count(const lv_obj_t * obj)
{
    LV_CHECK_OBJ(obj, MY_CLASS, return 0);

    lv_roller_t * roller = (lv_roller_t *)obj;
    if(roller->mode == LV_ROLLER_MODE_INFINITE) {
        return roller->option_cnt / roller->inf_page_cnt;
    }
    else {
        return roller->option_cnt;
    }
}

#if LV_USE_OBSERVER

lv_observer_t * lv_roller_bind_value(lv_obj_t * obj, lv_subject_t * subject)
{
    LV_CHECK_OBJ(obj, MY_CLASS, return NULL);
    LV_CHECK_ARG(subject, return NULL);
    LV_CHECK_ARG_FORMAT_MSG(
        subject->type == LV_SUBJECT_TYPE_INT,
        return NULL, "Incompatible subject type: %d",
        subject->type);

    lv_obj_add_event_cb(obj, roller_value_changed_event_cb, LV_EVENT_VALUE_CHANGED, subject);

    lv_observer_t * observer = lv_subject_add_observer_obj(subject, roller_value_observer_cb, obj, NULL);
    return observer;
}
#endif /*LV_USE_OBSERVER*/

lv_result_t lv_roller_get_option_str(const lv_obj_t * obj, uint32_t option, char * buf, uint32_t buf_size)
{
    LV_CHECK_OBJ(obj, MY_CLASS, return LV_RESULT_INVALID);
    LV_CHECK_ARG(buf != NULL, return LV_RESULT_INVALID);
    if(option >= lv_roller_get_option_count(obj)) return LV_RESULT_INVALID;

    lv_obj_t * label = get_label(obj);
    uint32_t i;
    uint32_t line        = 0;
    const char * opt_txt = lv_label_get_text(label);
    size_t txt_len     = lv_strlen(opt_txt);

    for(i = 0; i < txt_len && line != option; i++) {
        if(opt_txt[i] == '\n') line++;
    }

    if(line != option) {
        return LV_RESULT_INVALID;
    }

    uint32_t c;
    for(c = 0; i < txt_len && opt_txt[i] != '\n'; c++, i++) {
        if(buf_size && c >= buf_size - 1) {
            LV_LOG_WARN("the buffer was too small");
            break;
        }
        buf[c] = opt_txt[i];
    }

    buf[c] = '\0';
    return LV_RESULT_OK;
}

/**********************
 *   STATIC FUNCTIONS
 **********************/

static void lv_roller_constructor(const lv_obj_class_t * class_p, lv_obj_t * obj)
{
    LV_UNUSED(class_p);
    LV_ASSERT(obj != NULL);
    lv_roller_t * roller = (lv_roller_t *)obj;

    roller->mode = LV_ROLLER_MODE_NORMAL;
    roller->option_cnt = 0;
    roller->sel_opt_id = 0;
    roller->sel_opt_id_ori = 0;

    lv_obj_set_scrollable(obj, false);
    lv_obj_set_scroll_chain_ver(obj, false);

    LV_LOG_INFO("begin");
    lv_obj_t * label = lv_obj_class_create_obj(&lv_roller_label_class, obj);
    lv_obj_class_init_obj(label);

#if LV_WIDGETS_HAS_DEFAULT_VALUE
    lv_roller_set_options(obj, "Option 1\nOption 2\nOption 3\nOption 4\nOption 5", LV_ROLLER_MODE_NORMAL);
#endif
    LV_LOG_TRACE("finished");
}

static void lv_roller_destructor(const lv_obj_class_t * class_p, lv_obj_t * obj)
{
    LV_UNUSED(class_p);
#if LV_USE_TRANSLATION
    lv_roller_t * roller = (lv_roller_t *)obj;
    lv_free(roller->options_translation_tag);
    roller->options_translation_tag = NULL;
#else
    LV_UNUSED(obj);
#endif /*LV_USE_TRANSLATION*/
}

static void remove_options_translation_tag(lv_obj_t * obj)
{
#if LV_USE_TRANSLATION
    lv_roller_t * roller = (lv_roller_t *)obj;
    lv_free(roller->options_translation_tag);
    roller->options_translation_tag = NULL;
#else
    LV_UNUSED(obj);
#endif /*LV_USE_TRANSLATION*/
}

static void lv_roller_event(const lv_obj_class_t * class_p, lv_event_t * e)
{
    LV_UNUSED(class_p);
    LV_ASSERT(e != NULL);
    lv_result_t res;

    /*Call the ancestor's event handler*/
    res = lv_obj_event_base(MY_CLASS, e);
    if(res != LV_RESULT_OK) return;

    const lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t * obj = lv_event_get_current_target(e);
    LV_ASSERT(obj != NULL);
    lv_roller_t * roller = (lv_roller_t *)obj;

    if(code == LV_EVENT_GET_SELF_SIZE) {
        lv_point_t * p = lv_event_get_param(e);
        if(get_label(obj)) {
            p->x = LV_MAX(get_text_width(obj, LV_PART_SELECTED), get_text_width(obj, LV_PART_MAIN));
        }
    }
    else if(code == LV_EVENT_SIZE_CHANGED) {
        refr_position(obj, LV_ANIM_OFF);
    }
    else if(code == LV_EVENT_PRESSED) {
        if(roller->option_cnt <= 1) return;

        roller->moved = 0;
        lv_anim_delete(get_label(obj), set_y_anim);
    }
    else if(code == LV_EVENT_CLICKED) {
        if(roller->moved == 1) {
            lv_event_stop_processing(e);
        }
    }
    else if(code == LV_EVENT_PRESSING) {
        if(roller->option_cnt <= 1) return;

        lv_indev_t * indev = lv_event_get_indev(e);
        /*Without an input device nothing moved, so the vector stays zero*/
        lv_point_t p = { 0, 0 };
        if(indev != NULL) lv_indev_get_vect(indev, &p);
        transform_vect_recursive(obj, &p);
        if(p.y) {
            lv_obj_t * label = get_label(obj);
            lv_label_set_offset_y(label, lv_label_get_offset_y(label) + p.y);
            roller->moved = 1;
        }
    }
    else if(code == LV_EVENT_RELEASED || code == LV_EVENT_PRESS_LOST) {
        release_handler(obj);
    }
    else if(code == LV_EVENT_FOCUSED) {
        lv_group_t * g = lv_obj_get_group(obj);
        lv_indev_t * indev = lv_indev_active();
        lv_indev_type_t indev_type = indev != NULL ? lv_indev_get_type(indev) : LV_INDEV_TYPE_NONE;

        /*Encoders need special handling*/
        if(indev_type == LV_INDEV_TYPE_ENCODER) {
            const bool editing = g != NULL && lv_group_get_editing(g);

            if(editing) {
                /*Save the current state when entered to edit mode*/
                roller->sel_opt_id_ori = roller->sel_opt_id;
            }
            else if(roller->was_editing) {
                /*Edit mode was just left (e.g. by a long press) so the new option is accepted*/
                roller->sel_opt_id_ori = roller->sel_opt_id;
            }
            else if(roller->sel_opt_id != roller->sel_opt_id_ori) {
                /*In navigate mode revert the original value*/
                roller->sel_opt_id = roller->sel_opt_id_ori;
                refr_position(obj, LV_ANIM_ON);
            }

            roller->was_editing = editing ? 1 : 0;
        }
        else {
            /*Save the current value. Used to revert this
             *state if ENTER won't be pressed*/
            roller->sel_opt_id_ori = roller->sel_opt_id;
        }
    }
    else if(code == LV_EVENT_DEFOCUSED) {
        roller->was_editing = 0;

        /*Revert the original state*/
        if(roller->sel_opt_id != roller->sel_opt_id_ori) {
            roller->sel_opt_id = roller->sel_opt_id_ori;
            refr_position(obj, LV_ANIM_ON);
        }
    }
    else if(code == LV_EVENT_KEY) {
        if(roller->option_cnt <= 1) return;

        uint32_t c = lv_event_get_key(e);
        if(c == LV_KEY_RIGHT || c == LV_KEY_DOWN) {
            if(roller->sel_opt_id + 1 < roller->option_cnt) {
                uint32_t ori_id = roller->sel_opt_id_ori; /*lv_roller_set_selected will overwrite this*/
                lv_roller_set_selected(obj, roller->sel_opt_id + 1, LV_ANIM_ON);
                roller->sel_opt_id_ori = ori_id;
            }
        }
        else if(c == LV_KEY_LEFT || c == LV_KEY_UP) {
            if(roller->sel_opt_id > 0) {
                uint32_t ori_id = roller->sel_opt_id_ori; /*lv_roller_set_selected will overwrite this*/
                lv_roller_set_selected(obj, roller->sel_opt_id - 1, LV_ANIM_ON);
                roller->sel_opt_id_ori = ori_id;
            }
        }
    }
    else if(code == LV_EVENT_ROTARY) {
        if(roller->option_cnt <= 1) return;

        int32_t r = lv_event_get_rotary_diff(e);
        int32_t new_id = roller->sel_opt_id + r;
        new_id = LV_CLAMP(0, new_id, (int32_t)roller->option_cnt - 1);
        if((int32_t)roller->sel_opt_id != new_id) {
            uint32_t ori_id = roller->sel_opt_id_ori; /*lv_roller_set_selected will overwrite this*/
            lv_roller_set_selected(obj, new_id, LV_ANIM_ON);
            roller->sel_opt_id_ori = ori_id;
        }
    }
    else if(code == LV_EVENT_REFR_EXT_DRAW_SIZE) {
        lv_obj_t * label = get_label(obj);
        lv_obj_refresh_ext_draw_size(label);
    }
    else if(code == LV_EVENT_DRAW_MAIN || code == LV_EVENT_DRAW_POST) {
        draw_main(e);
    }
#if LV_USE_TRANSLATION
    else if(code == LV_EVENT_TRANSLATION_LANGUAGE_CHANGED) {
        if(roller->options_translation_tag) {

            uint32_t prev_sel = roller->sel_opt_id;

            lv_result_t options_res = update_options(obj, lv_tr(roller->options_translation_tag), roller->mode);
            if(options_res == LV_RESULT_INVALID) {
                LV_LOG_WARN("Couldn't set the new translated options");
            }
            else {
                lv_roller_set_selected(obj, prev_sel, LV_ANIM_OFF);
            }
        }
    }
#endif /*LV_USE_TRANSLATION*/
}

static void lv_roller_label_event(const lv_obj_class_t * class_p, lv_event_t * e)
{
    LV_UNUSED(class_p);

    LV_ASSERT(e != NULL);
    lv_result_t res;

    lv_event_code_t code = lv_event_get_code(e);
    /*LV_EVENT_DRAW_MAIN will be called in the draw function*/
    if(code != LV_EVENT_DRAW_MAIN) {
        /* Call the ancestor's event handler */
        res = lv_obj_event_base(MY_CLASS_LABEL, e);
        if(res != LV_RESULT_OK) return;
    }

    lv_obj_t * label = lv_event_get_current_target(e);
    if(code == LV_EVENT_REFR_EXT_DRAW_SIZE) {
        /*If the selected text has a larger font it needs some extra space to draw it*/
        int32_t * s = lv_event_get_param(e);
        lv_obj_t * obj = lv_obj_get_parent(label);
        int32_t sel_w = get_text_width(obj, LV_PART_SELECTED);
        int32_t label_w = lv_obj_get_width(label);
        *s = LV_MAX(*s, sel_w - label_w);
    }

}

static void draw_main(lv_event_t * e)
{
    LV_ASSERT(e != NULL);
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t * roller_obj = lv_event_get_current_target(e);
    LV_ASSERT(roller_obj != NULL);

    if(code == LV_EVENT_DRAW_MAIN) {
        /*Draw the selected rectangle*/
        lv_layer_t * layer = lv_event_get_layer(e);
        lv_area_t sel_area;
        get_sel_area(roller_obj, &sel_area);
        lv_draw_rect_dsc_t sel_dsc;
        lv_draw_rect_dsc_init(&sel_dsc);
        sel_dsc.base.layer = layer;
        lv_obj_init_draw_rect_dsc(roller_obj, LV_PART_SELECTED, &sel_dsc);
        lv_draw_rect(layer, &sel_dsc, &sel_area);

        draw_main_text(roller_obj, layer);
    }
    /*Post draw when the children are drawn*/
    else if(code == LV_EVENT_DRAW_POST) {
        lv_layer_t * layer = lv_event_get_layer(e);

        lv_draw_label_dsc_t sel_label_draw_dsc;
        lv_draw_label_dsc_init(&sel_label_draw_dsc);
        sel_label_draw_dsc.base.layer = layer;
        lv_obj_init_draw_label_dsc(roller_obj, LV_PART_SELECTED, &sel_label_draw_dsc);

        lv_text_attributes_t attributes = {0};
        attributes.letter_space = sel_label_draw_dsc.letter_space;
        attributes.line_space = sel_label_draw_dsc.line_space;
        attributes.max_width = lv_obj_get_width(roller_obj);
        attributes.text_flags = LV_TEXT_FLAG_EXPAND;

        /*Redraw the text on the selected area*/
        lv_area_t sel_area;
        get_sel_area(roller_obj, &sel_area);
        lv_area_t mask_sel;
        bool area_ok;
        area_ok = lv_area_intersect(&mask_sel, &layer->_clip_area, &sel_area);
        if(area_ok) {
            lv_obj_t * label = get_label(roller_obj);

            /*The main text's and the selected text's font size van be different.
             *Calculate the offset of the selected text proportionally to make sure
             *that the 2 texts move together */
            /*Get the size of the "selected text"*/
            lv_point_t sel_label_size;
            if(lv_label_get_recolor(label)) sel_label_draw_dsc.flag |= LV_TEXT_FLAG_RECOLOR;
            lv_text_get_size_attributes(&sel_label_size, lv_label_get_text(label), sel_label_draw_dsc.font, &attributes);

            int32_t roller_content_h = lv_obj_get_content_height(roller_obj);
            const lv_font_t * main_label_font = lv_obj_get_style_text_font_internal(roller_obj, LV_PART_MAIN);

            /*The zero position is when the label's first line's y center is the same as the roller's vertical center*/
            int32_t main_label_y_ofs_from_mid = roller_content_h / 2 - (lv_label_get_offset_y(label) +
                                                                        main_label_font->line_height / 2);

            /*Scale, don't map: the roller can be dragged past the first and the last option,
             *and there the selected text still has to follow the main text instead of stopping.*/
            int32_t main_scroll_range = lv_obj_get_height(label) - main_label_font->line_height;
            int32_t sel_scroll_range = sel_label_size.y - sel_label_draw_dsc.font->line_height;
            int32_t label_sel_y1 = 0;
            if(main_scroll_range > 0) {
                label_sel_y1 = (main_label_y_ofs_from_mid * sel_scroll_range) / main_scroll_range;
            }
            int32_t bwidth = lv_obj_get_style_border_width(roller_obj, LV_PART_MAIN);
            int32_t pleft = lv_obj_get_style_pad_left_internal(roller_obj, LV_PART_MAIN);
            int32_t pright = lv_obj_get_style_pad_right_internal(roller_obj, LV_PART_MAIN);

            /*Draw the selected text*/
            lv_area_t label_sel_area;
            label_sel_area.x1 = roller_obj->coords.x1 + pleft + bwidth;
            /*Centre on the roller, not on `sel_area`: that area is stored inclusively, so
             *its height is one more than the selected row and would round a pixel low.*/
            label_sel_area.y1 = roller_obj->coords.y1 + lv_obj_get_height(roller_obj) / 2
                                - sel_label_draw_dsc.font->line_height / 2;
            label_sel_area.x2 = roller_obj->coords.x2 - pright - bwidth;
            label_sel_area.y2 = label_sel_area.y1 + sel_label_size.y;

            sel_label_draw_dsc.ofs_y = -label_sel_y1;
            sel_label_draw_dsc.flag |= LV_TEXT_FLAG_EXPAND;
            const lv_area_t clip_area_ori = layer->_clip_area;
            layer->_clip_area = mask_sel;
            sel_label_draw_dsc.text = lv_label_get_text(label);
            lv_draw_label(layer, &sel_label_draw_dsc, &label_sel_area);
            layer->_clip_area = clip_area_ori;
        }
    }
}

/**
 * Draw the options above and below the selected area.
 * The roller draws them itself instead of letting its label do it, so the text is placed
 * and clipped by the roller's own area. The label is only a text holder, its size and
 * position have no effect here.
 */
static void draw_main_text(lv_obj_t * roller_obj, lv_layer_t * layer)
{
    lv_obj_t * label_obj = get_label(roller_obj);
    if(label_obj == NULL) return;

    lv_draw_label_dsc_t label_draw_dsc;
    lv_draw_label_dsc_init(&label_draw_dsc);
    label_draw_dsc.base.layer = layer;
    lv_obj_init_draw_label_dsc(roller_obj, LV_PART_MAIN, &label_draw_dsc);
    if(lv_label_get_recolor(label_obj)) label_draw_dsc.flag |= LV_TEXT_FLAG_RECOLOR;
    label_draw_dsc.ofs_y = lv_label_get_offset_y(label_obj);

    /*The whole content area, so the text alignment places the text horizontally and
     *`ofs_y` scrolls it vertically*/
    lv_area_t txt_area;
    lv_obj_get_content_coords(roller_obj, &txt_area);
    txt_area.y2 = txt_area.y1 + lv_obj_get_height(label_obj) - 1;

    /*If the roller has shadow or outline it has some ext. draw size
     *therefore the label can overflow the roller's boundaries.
     *To solve this limit the clip area to the "plain" roller.*/
    const lv_area_t clip_area_ori = layer->_clip_area;
    lv_area_t roller_clip_area;
    if(!lv_area_intersect(&roller_clip_area, &layer->_clip_area, &roller_obj->coords)) return;
    layer->_clip_area = roller_clip_area;

    lv_area_t sel_area;
    get_sel_area(roller_obj, &sel_area);

    lv_area_t clip2;
    clip2.x1 = roller_obj->coords.x1;
    clip2.y1 = roller_obj->coords.y1;
    clip2.x2 = roller_obj->coords.x2;
    clip2.y2 = sel_area.y1;
    if(lv_area_intersect(&clip2, &layer->_clip_area, &clip2)) {
        const lv_area_t clip_area_ori2 = layer->_clip_area;
        layer->_clip_area = clip2;
        label_draw_dsc.text = lv_label_get_text(label_obj);
        lv_draw_label(layer, &label_draw_dsc, &txt_area);
        layer->_clip_area = clip_area_ori2;
    }

    clip2.x1 = roller_obj->coords.x1;
    clip2.y1 = sel_area.y2;
    clip2.x2 = roller_obj->coords.x2;
    clip2.y2 = roller_obj->coords.y2;
    if(lv_area_intersect(&clip2, &layer->_clip_area, &clip2)) {
        const lv_area_t clip_area_ori2 = layer->_clip_area;
        layer->_clip_area = clip2;
        label_draw_dsc.text = lv_label_get_text(label_obj);
        lv_draw_label(layer, &label_draw_dsc, &txt_area);
        layer->_clip_area = clip_area_ori2;
    }

    layer->_clip_area = clip_area_ori;
}

static void get_sel_area(lv_obj_t * obj, lv_area_t * sel_area)
{
    LV_ASSERT(obj != NULL);
    LV_ASSERT(sel_area != NULL);
    const lv_font_t * font_main = lv_obj_get_style_text_font_internal(obj, LV_PART_MAIN);
    const lv_font_t * font_sel = lv_obj_get_style_text_font_internal(obj, LV_PART_SELECTED);
    int32_t font_main_h        = lv_font_get_line_height_internal(font_main);
    int32_t font_sel_h        = lv_font_get_line_height_internal(font_sel);
    int32_t line_space = lv_obj_get_style_text_line_space_internal(obj, LV_PART_MAIN);
    int32_t d = (font_sel_h + font_main_h) / 2 + line_space;
    sel_area->y1 = obj->coords.y1 + lv_obj_get_height(obj) / 2 - d / 2;
    sel_area->y2 = sel_area->y1 + d;
    lv_area_t roller_coords;
    lv_obj_get_coords(obj, &roller_coords);

    sel_area->x1 = roller_coords.x1;
    sel_area->x2 = roller_coords.x2;

}

/**
 * Refresh the position of the roller. It uses the id stored in: roller->ddlist.selected_option_id
 * @param obj    pointer to a roller object
 * @param anim_en LV_ANIM_ON: refresh with animation; LV_ANIM_OFF: without animation
 */
static void refr_position(lv_obj_t * obj, lv_anim_enable_t anim_en)
{
    LV_ASSERT(obj != NULL);
    lv_obj_t * label = get_label(obj);
    if(label == NULL) return;

    const lv_font_t * font = lv_obj_get_style_text_font_internal(obj, LV_PART_MAIN);
    const int32_t line_space = lv_obj_get_style_text_line_space_internal(obj, LV_PART_MAIN);
    const int32_t font_h = lv_font_get_line_height_internal(font);
    const int32_t h = lv_obj_get_content_height(obj);
    uint32_t anim_time = lv_obj_get_style_anim_duration_internal(obj, LV_PART_MAIN);

    /*Normally the animation's `end_cb` sets correct position of the roller if infinite.
     *But without animations we have to do it manually*/
    if(anim_en == LV_ANIM_OFF || anim_time == 0) {
        inf_normalize(obj);
    }

    /* Calculate animation configuration */
    lv_roller_t * roller = (lv_roller_t *)obj;
    int32_t id = roller->sel_opt_id;
    const int32_t sel_y1 = id * (font_h + line_space);
    const int32_t mid_y1 = h / 2 - font_h / 2;
    const int32_t new_y = mid_y1 - sel_y1;

    if(anim_en == LV_ANIM_OFF || anim_time == 0) {
        lv_anim_delete(label, set_y_anim);
        lv_label_set_offset_y(label, new_y);
    }
    else {
        lv_anim_t a;
        lv_anim_init(&a);
        lv_anim_set_var(&a, label);
        lv_anim_set_exec_cb(&a, set_y_anim);
        lv_anim_set_values(&a, lv_label_get_offset_y(label), new_y);
        lv_anim_set_duration(&a, anim_time);
        lv_anim_set_completed_cb(&a, scroll_anim_completed_cb);
        lv_anim_set_path_cb(&a, lv_anim_path_ease_out);
        lv_anim_start(&a);
    }
}

static lv_result_t release_handler(lv_obj_t * obj)
{
    LV_ASSERT(obj != NULL);
    lv_obj_t * label = get_label(obj);
    if(label == NULL) return LV_RESULT_OK;

    lv_indev_t * indev = lv_indev_active();
    lv_roller_t * roller = (lv_roller_t *)obj;

    /*Save the new option as the reference for the next focus*/
    lv_indev_type_t indev_type = indev != NULL ? lv_indev_get_type(indev) : LV_INDEV_TYPE_NONE;
    if(indev_type == LV_INDEV_TYPE_ENCODER || indev_type == LV_INDEV_TYPE_KEYPAD) {
        roller->sel_opt_id_ori = roller->sel_opt_id;
    }

    if(indev_type == LV_INDEV_TYPE_POINTER || indev_type == LV_INDEV_TYPE_BUTTON) {
        /*Search the clicked option (For KEYPAD and ENCODER the new value should be already set)*/
        int16_t new_opt  = -1;
        if(roller->moved == 0) {
            new_opt = 0;
            lv_point_t p;
            lv_indev_get_point(indev, &p);
            lv_obj_transform_point(obj, &p, LV_OBJ_POINT_TRANSFORM_FLAG_INVERSE_RECURSIVE);
            p.y -= label->coords.y1;
            p.x -= label->coords.x1;
            p.y -= lv_label_get_offset_y(label);
            uint32_t letter_i;
            letter_i = lv_label_get_letter_on(label, &p, true);

            const char * txt  = lv_label_get_text(label);
            uint32_t i        = 0;
            uint32_t i_prev   = 0;

            uint32_t letter_cnt = 0;
            for(letter_cnt = 0; letter_cnt < letter_i; letter_cnt++) {
                uint32_t letter = lv_text_encoded_next(txt, &i);
                /*Count the lines to reach the clicked letter. But ignore the last '\n' because it
                 * still belongs to the clicked line*/
                if(letter == '\n' && i_prev != letter_i) new_opt++;
                i_prev = i;
            }
        }
        else {
            /*If dragged then align the list to have an element in the middle*/
            const lv_font_t * font = lv_obj_get_style_text_font_internal(obj, LV_PART_MAIN);
            int32_t line_space = lv_obj_get_style_text_line_space_internal(obj, LV_PART_MAIN);
            int32_t font_h              = lv_font_get_line_height_internal(font);

            int32_t label_unit = font_h + line_space;
            int32_t mid        = obj->coords.y1 + (obj->coords.y2 - obj->coords.y1) / 2;

            lv_point_t p = indev->pointer.scroll_throw_vect_ori;
            transform_vect_recursive(obj, &p);

            int32_t scroll_throw = indev->scroll_throw;
            int32_t sum = 0;
            int32_t v = p.y;
            while(v) {
                sum += v;
                v = v * (100 - scroll_throw) / 100;
            }

            int32_t label_y1 = label->coords.y1 + lv_label_get_offset_y(label) + sum;
            int32_t id = (mid - label_y1) / label_unit;

            if(id < 0) id = 0;
            if(id >= (int32_t)roller->option_cnt) id = roller->option_cnt - 1;

            new_opt = id;
        }

        if(new_opt >= 0) {
            lv_roller_set_selected(obj, new_opt, LV_ANIM_ON);
        }
    }

    uint32_t id  = roller->sel_opt_id; /*Just to use uint32_t in event data*/
    lv_result_t res = lv_obj_send_event(obj, LV_EVENT_VALUE_CHANGED, &id);
    return res;
}

/**
 * Set the middle page for the roller if infinite is enabled
 * @param obj    pointer to a roller object
 */
static void inf_normalize(lv_obj_t * obj)
{
    LV_ASSERT(obj != NULL);
    lv_roller_t * roller = (lv_roller_t *)obj;

    if(roller->mode == LV_ROLLER_MODE_INFINITE) {
        uint32_t real_id_cnt = roller->option_cnt / roller->inf_page_cnt;
        roller->sel_opt_id = roller->sel_opt_id % real_id_cnt;
        roller->sel_opt_id += (roller->inf_page_cnt / 2) * real_id_cnt; /*Select the middle page*/

        roller->sel_opt_id_ori = roller->sel_opt_id % real_id_cnt;
        roller->sel_opt_id_ori += (roller->inf_page_cnt / 2) * real_id_cnt; /*Select the middle page*/

        /*Move to the new id*/
        const lv_font_t * font = lv_obj_get_style_text_font_internal(obj, LV_PART_MAIN);
        int32_t line_space = lv_obj_get_style_text_line_space_internal(obj, LV_PART_MAIN);
        int32_t font_h              = lv_font_get_line_height_internal(font);
        int32_t h                   = lv_obj_get_content_height(obj);

        lv_obj_t * label = get_label(obj);

        int32_t sel_y1 = roller->sel_opt_id * (font_h + line_space);
        int32_t mid_y1 = h / 2 - font_h / 2;
        int32_t new_y = mid_y1 - sel_y1;
        lv_label_set_offset_y(label, new_y);
    }
}

static lv_obj_t * get_label(const lv_obj_t * obj)
{
    LV_ASSERT(obj != NULL);
    return lv_obj_get_child(obj, 0);
}

/**
 * Measure the options with the font of a part, without wrapping them.
 * The roller's own width comes from this, so it must not depend on the label's laid out
 * size: that would be circular, the label is as wide as the roller's content area.
 */
static int32_t get_text_width(const lv_obj_t * obj, lv_part_t part)
{
    LV_ASSERT(obj != NULL);
    lv_obj_t * label = get_label(obj);
    if(label == NULL) return 0;

    lv_text_attributes_t attributes = {0};
    const lv_font_t * font = lv_obj_get_style_text_font_internal(obj, part);
    attributes.letter_space = lv_obj_get_style_text_letter_space_internal(obj, part);
    attributes.max_width = LV_COORD_MAX;
    attributes.text_flags = LV_TEXT_FLAG_NONE;

    const char * txt = lv_label_get_text(label);
    lv_point_t size;
    lv_text_get_size_attributes(&size, txt, font, &attributes);
    return size.x;
}

static void scroll_anim_completed_cb(lv_anim_t * a)
{
    LV_ASSERT(a != NULL);
    LV_ASSERT(a->var != NULL);
    lv_obj_t * obj = lv_obj_get_parent(a->var); /*The label is animated*/
    inf_normalize(obj);
}

static void set_y_anim(void * obj, int32_t v)
{
    LV_ASSERT(obj != NULL);
    lv_label_set_offset_y(obj, v);
}

static void transform_vect_recursive(lv_obj_t * roller, lv_point_t * vect)
{
    LV_ASSERT(roller != NULL);
    LV_ASSERT(vect != NULL);
    int16_t angle = 0;
    int32_t scale_x = 256;
    int32_t scale_y = 256;
    lv_obj_t * parent = roller;
    while(parent) {
        angle += lv_obj_get_style_transform_rotation_internal(parent, LV_PART_MAIN);
        int32_t zoom_act_x = lv_obj_get_style_transform_scale_x_safe_internal(parent, LV_PART_MAIN);
        int32_t zoom_act_y = lv_obj_get_style_transform_scale_y_safe_internal(parent, LV_PART_MAIN);
        scale_x = (scale_x * zoom_act_x) >> 8;
        scale_y = (scale_y * zoom_act_y) >> 8;
        parent = lv_obj_get_parent(parent);
    }
    lv_point_t pivot = { 0, 0 };

    if(scale_x == 0) {
        scale_x = 1;
    }

    if(scale_y == 0) {
        scale_y = 1;
    }

    scale_x = 256 * 256 / scale_x;
    scale_y = 256 * 256 / scale_y;
    lv_point_transform(vect, -angle, scale_x, scale_y, &pivot, false);
}

static lv_result_t update_options(lv_obj_t * obj, const char * options, lv_roller_mode_t mode)
{
    LV_ASSERT(obj);
    LV_ASSERT(options);

    lv_roller_t * roller = (lv_roller_t *)obj;
    lv_obj_t * label = get_label(obj);

    roller->sel_opt_id     = 0;
    roller->sel_opt_id_ori = 0;

    /*Count the '\n'-s to determine the number of options*/
    roller->option_cnt = 0;
    uint32_t cnt;
    for(cnt = 0; options[cnt] != '\0'; cnt++) {
        if(options[cnt] == '\n') roller->option_cnt++;
    }
    roller->option_cnt++; /*Last option has no `\n`*/

    if(mode == LV_ROLLER_MODE_NORMAL) {
        roller->mode = LV_ROLLER_MODE_NORMAL;
        lv_label_set_text(label, options);
    }
    else {

        const lv_font_t * font = lv_obj_get_style_text_font(obj, LV_PART_MAIN);

        int32_t normal_h = roller->option_cnt * (lv_font_get_line_height_internal(font) +
                                                 lv_obj_get_style_text_letter_space_internal(obj, LV_PART_MAIN));
        uint32_t inf_page_cnt = LV_CLAMP(3, EXTRA_INF_SIZE / normal_h, 15);
        if(!(inf_page_cnt & 1)) inf_page_cnt++;   /*Make it odd*/
        LV_LOG_INFO("Using %" LV_PRIu32 " pages to make the roller look infinite", inf_page_cnt);

        size_t opt_len = lv_strlen(options) + 1; /*+1 to add '\n' after option lists*/
        size_t opt_extra_len = opt_len * inf_page_cnt;
        if(opt_extra_len == 0) {
            /*Prevent write overflow*/
            opt_extra_len = 1;
        }

        /*Have a the options multiple times so that it looks infinite */
        char * opt_extra = lv_malloc(opt_extra_len);
        LV_ASSERT_MALLOC(opt_extra);
        if(opt_extra == NULL) {
            LV_LOG_WARN("Couldn't allocate the buffer for the options");
            return LV_RESULT_INVALID;
        }

        roller->inf_page_cnt = inf_page_cnt;
        roller->mode = LV_ROLLER_MODE_INFINITE;
        uint32_t i;
        for(i = 0; i < roller->inf_page_cnt; i++) {
            lv_strcpy(&opt_extra[opt_len * i], options);
            opt_extra[opt_len * (i + 1) - 1] = '\n';
        }
        opt_extra[opt_extra_len - 1] = '\0';
        lv_label_set_text(label, opt_extra);
        lv_free(opt_extra);

        roller->sel_opt_id = ((roller->inf_page_cnt / 2) + 0) * roller->option_cnt;

        roller->option_cnt = roller->option_cnt * roller->inf_page_cnt;
        inf_normalize(obj);
    }


    roller->sel_opt_id_ori = roller->sel_opt_id;

    /*If the selected text has larger font the label needs some extra draw padding to draw it.*/
    lv_obj_refresh_ext_draw_size(label);

    return LV_RESULT_OK;
}

static int32_t find_option_index(const char * options, const char * sel_opt)
{
    size_t options_len = lv_strlen(options);
    size_t selected_len = lv_strlen(sel_opt);
    uint32_t current_option = 0;
    size_t line_start = 0;

    for(size_t i = 0; i <= options_len; i++) {
        if(options[i] == '\n' || options[i] == '\0') {
            if(i - line_start == selected_len && lv_strncmp(&options[line_start], sel_opt, selected_len) == 0) {
                return (int32_t)current_option;
            }

            current_option++;
            line_start = i + 1;
        }
    }

    return -1;
}


#if LV_USE_OBSERVER

static void roller_value_changed_event_cb(lv_event_t * e)
{
    LV_ASSERT(e != NULL);
    lv_obj_t * roller = lv_event_get_current_target(e);
    lv_subject_t * subject = lv_event_get_user_data(e);
    LV_ASSERT(roller != NULL);
    LV_ASSERT(subject != NULL);
    LV_ASSERT(subject->type == LV_SUBJECT_TYPE_INT);

    lv_subject_set_int(subject, lv_roller_get_selected(roller));
}

static void roller_value_observer_cb(lv_observer_t * observer, lv_subject_t * subject)
{
    LV_ASSERT(observer != NULL);
    LV_ASSERT(observer->target != NULL);
    LV_ASSERT(subject != NULL);
    LV_ASSERT(subject->type == LV_SUBJECT_TYPE_INT);

    /*If the roller is not rendered yet show the new state immediately*/
    lv_obj_t * obj = lv_observer_get_target_obj(observer);
    lv_anim_enable_t anim_on = obj->rendered ? LV_ANIM_ON : LV_ANIM_OFF;
    if((int32_t)lv_roller_get_selected(observer->target) != subject->value.num) {
        lv_roller_set_selected(observer->target, subject->value.num, anim_on);
    }
}

#endif /*LV_USE_OBSERVER*/


#endif
