/**
 * @file lv_dropdown.c
 *
 */

/*********************
 *      INCLUDES
 *********************/

#include "lv_dropdown_private.h"

#if LV_USE_DROPDOWN

#include "../../misc/lv_area_private.h"
#include "../../core/lv_obj_class_private.h"
#include "../../core/lv_obj_private.h"
#include "../../core/lv_obj_style_internal.h"
#include "../../lvgl_public.h"
#include "../../draw/lv_draw_private.h"
#include "../../misc/lv_text_ap.h"
#include "../../misc/lv_text_private.h"
#include "../../core/lv_observer_private.h"
#include "../../font/lv_font_private.h"

/*********************
 *      DEFINES
 *********************/
#define MY_CLASS (&lv_dropdown_class)
#define MY_CLASS_LIST &lv_dropdownlist_class

#define LV_DROPDOWN_PR_NONE 0xFFFF

/**********************
 *      TYPEDEFS
 **********************/

/**********************
 *  STATIC PROTOTYPES
 **********************/
static lv_obj_t * lv_dropdown_list_create(lv_obj_t * parent);
static void lv_dropdown_constructor(const lv_obj_class_t * class_p, lv_obj_t * obj);
static void lv_dropdown_destructor(const lv_obj_class_t * class_p, lv_obj_t * obj);
static void lv_dropdown_event(const lv_obj_class_t * class_p, lv_event_t * e);
static void draw_main(lv_event_t * e);
static void refresh_size(lv_obj_t * obj);

static void lv_dropdownlist_constructor(const lv_obj_class_t * class_p, lv_obj_t * obj);
static void lv_dropdownlist_destructor(const lv_obj_class_t * class_p, lv_obj_t * list_obj);
static void lv_dropdown_list_event(const lv_obj_class_t * class_p, lv_event_t * e);
static void draw_list(lv_event_t * e);

static void draw_box(lv_obj_t * dropdown_obj, lv_layer_t * layer, uint32_t id, lv_state_t state);
static void draw_box_label(lv_obj_t * dropdown_obj, lv_layer_t * layer, uint32_t id, lv_state_t state);
static lv_result_t btn_release_handler(lv_obj_t * obj);
static lv_result_t list_release_handler(lv_obj_t * list_obj);
static void list_press_handler(lv_obj_t * page);
static uint32_t get_id_on_point(lv_obj_t * dropdown_obj, int32_t y);
static void position_to_selected(lv_obj_t * dropdown_obj, lv_anim_enable_t anim_en);
static lv_obj_t * get_label(const lv_obj_t * obj);
static void refresh_list_label(lv_obj_t * obj);
static void refresh_list_layout(lv_obj_t * dropdown_obj);
static void dropdown_list_align_bidi(lv_dropdown_t * dropdown, lv_dir_t dir);
static void remove_options_translation_tag(lv_obj_t * obj);
static lv_result_t update_text(lv_obj_t * obj, const char * text);
static lv_result_t update_options(lv_obj_t * obj, const char * options);
static uint32_t count_options_in_str(const char * options);
static int32_t find_option_index(const char * opts, uint32_t option_count, const char * option);
static void remove_text_translation_tag(lv_obj_t * obj);

#if LV_USE_OBSERVER
    static void dropdown_value_changed_event_cb(lv_event_t * e);
    static void dropdown_value_observer_cb(lv_observer_t * observer, lv_subject_t * subject);
#endif /*LV_USE_OBSERVER*/

/**********************
 *  STATIC VARIABLES
 **********************/
#if LV_USE_OBJ_PROPERTY
static const lv_property_ops_t lv_dropdown_properties[] = {
    {
        .id = LV_PROPERTY_DROPDOWN_TEXT,
        .setter = lv_dropdown_set_text,
        .getter = lv_dropdown_get_text,
    },
    {
        .id = LV_PROPERTY_DROPDOWN_OPTIONS,
        .setter = lv_dropdown_set_options,
        .getter = lv_dropdown_get_options,
    },
    {
        .id = LV_PROPERTY_DROPDOWN_OPTION_COUNT,
        .setter = NULL,
        .getter = lv_dropdown_get_option_count,
    },
    {
        .id = LV_PROPERTY_DROPDOWN_SELECTED,
        .setter = lv_dropdown_set_selected,
        .getter = lv_dropdown_get_selected,
    },
    {
        .id = LV_PROPERTY_DROPDOWN_DIR,
        .setter = lv_dropdown_set_dir,
        .getter = lv_dropdown_get_dir,
    },
    {
        .id = LV_PROPERTY_DROPDOWN_SYMBOL,
        .setter = lv_dropdown_set_symbol,
        .getter = lv_dropdown_get_symbol,
    },
    {
        .id = LV_PROPERTY_DROPDOWN_SELECTED_HIGHLIGHT,
        .setter = lv_dropdown_set_selected_highlight,
        .getter = lv_dropdown_get_selected_highlight,
    },
    {
        .id = LV_PROPERTY_DROPDOWN_LIST,
        .setter = NULL,
        .getter = lv_dropdown_get_list,
    },
    {
        .id = LV_PROPERTY_DROPDOWN_IS_OPEN,
        .setter = NULL,
        .getter = lv_dropdown_is_open,
    },
};
#endif

const lv_obj_class_t lv_dropdown_class = {
    .constructor_cb = lv_dropdown_constructor,
    .destructor_cb = lv_dropdown_destructor,
    .event_cb = lv_dropdown_event,
    .width_def = LV_DPI_DEF,
    .height_def = LV_SIZE_CONTENT,
    .instance_size = sizeof(lv_dropdown_t),
    .editable = LV_OBJ_CLASS_EDITABLE_TRUE,
    .group_def = LV_OBJ_CLASS_GROUP_DEF_TRUE,
    .base_class = &lv_obj_class,
    .name = "lv_dropdown",
    LV_PROPERTY_CLASS_FIELDS(dropdown, DROPDOWN)
};

const lv_obj_class_t lv_dropdownlist_class = {
    .constructor_cb = lv_dropdownlist_constructor,
    .destructor_cb = lv_dropdownlist_destructor,
    .event_cb = lv_dropdown_list_event,
    .instance_size = sizeof(lv_dropdown_list_t),
    .base_class = &lv_obj_class,
    .name = "lv_dropdown-list",
};

/**********************
 *      MACROS
 **********************/

/**********************
 *   GLOBAL FUNCTIONS
 **********************/

lv_obj_t * lv_dropdown_create(lv_obj_t * parent)
{
    LV_LOG_INFO("begin");
    lv_obj_t * obj = lv_obj_class_create_obj(&lv_dropdown_class, parent);
    lv_obj_class_init_obj(obj);
    return obj;
}

/*=====================
 * Setter functions
 *====================*/

void lv_dropdown_set_text(lv_obj_t * obj, const char * text)
{
    LV_CHECK_OBJ(obj, MY_CLASS, return);

    lv_result_t res = update_text(obj, text);
    if(res == LV_RESULT_INVALID) {
        LV_LOG_WARN("Couldn't set text");
        return;
    }

    remove_text_translation_tag(obj);
    refresh_size(obj);
}

void lv_dropdown_set_text_static(lv_obj_t * obj, const char * text)
{
    LV_CHECK_OBJ(obj, MY_CLASS, return);

    remove_text_translation_tag(obj);

    lv_dropdown_t * dropdown = (lv_dropdown_t *)obj;

    if(!dropdown->static_text) lv_free(dropdown->text);
    dropdown->static_text = 1;
    dropdown->text = (char *)text;

    refresh_size(obj);
}

#if LV_USE_TRANSLATION
void lv_dropdown_set_text_translation_tag(lv_obj_t * obj, const char * tag)
{
    LV_CHECK_OBJ(obj, MY_CLASS, return);
    LV_CHECK_ARG(tag && tag[0] != '\0', return);

    lv_dropdown_t * dropdown = (lv_dropdown_t *)obj;

    char * new_tag = lv_strdup(tag);
    LV_ASSERT_MALLOC(new_tag);
    if(new_tag == NULL) {
        LV_LOG_WARN("Failed to allocate memory for new tag");
        return;
    }

    lv_result_t res = update_text(obj, lv_tr(tag));
    if(res == LV_RESULT_INVALID) {
        LV_LOG_WARN("Couldn't set the translated text");
        lv_free(new_tag);
        return;
    }

    lv_free(dropdown->text_translation_tag);
    dropdown->text_translation_tag = new_tag;
    refresh_size(obj);
}
#endif /*LV_USE_TRANSLATION*/

void lv_dropdown_set_options(lv_obj_t * obj, const char * options)
{
    LV_CHECK_OBJ(obj, MY_CLASS, return);
    LV_CHECK_ARG(options != NULL, return);

    lv_result_t res = update_options(obj, options);
    if(res == LV_RESULT_INVALID) {
        LV_LOG_WARN("Couldn't set the options");
        return;
    }

    remove_options_translation_tag(obj);
    refresh_size(obj);

    refresh_list_label(obj);
}

void lv_dropdown_set_options_static(lv_obj_t * obj, const char * options)
{
    LV_CHECK_OBJ(obj, MY_CLASS, return);
    LV_CHECK_ARG(options, return);

    remove_options_translation_tag(obj);

    lv_dropdown_t * dropdown = (lv_dropdown_t *)obj;

    dropdown->option_cnt = count_options_in_str(options);
    dropdown->sel_opt_id      = 0;
    dropdown->sel_opt_id_orig = 0;

    if(dropdown->static_options == 0 && dropdown->options != NULL) {
        lv_free(dropdown->options);
        dropdown->options = NULL;
    }

    dropdown->static_options = 1;
    dropdown->options = (char *)options;

    refresh_size(obj);
    refresh_list_label(obj);
}

void lv_dropdown_add_option(lv_obj_t * obj, const char * option, uint32_t pos)
{
    LV_CHECK_OBJ(obj, MY_CLASS, return);
    LV_CHECK_ARG(option != NULL, return);

    lv_dropdown_t * dropdown = (lv_dropdown_t *)obj;
    /*Fast path: adding an item to empty list is the same as just setting its options*/
    if(dropdown->option_cnt == 0) {
        lv_dropdown_set_options(obj, option);
        return;
    }

    size_t old_len = lv_strlen(dropdown->options);
    const char * ins_buf;
#if LV_USE_ARABIC_PERSIAN_CHARS == 0
    size_t ins_len = lv_strlen(option) + 1;
    ins_buf = option;
#else
    size_t ins_len = lv_text_ap_strlen(option) + 1;

    /*The option to insert needs to be Arabic preprocessed*/
    char * ap_tmp_buf = lv_malloc(ins_len);
    LV_ASSERT_MALLOC(ap_tmp_buf);
    if(ap_tmp_buf == NULL) {
        LV_LOG_WARN("Couldn't allocate buffer for the Arabic conversion");
        return;
    }
    lv_text_ap_proc(option, ap_tmp_buf);
    ins_buf = ap_tmp_buf;

#endif

    /*Allocate space for the new option*/
    size_t new_len = ins_len + old_len + 2; /*+2 for terminating NULL and possible \n*/
    char * new_options;
    if(dropdown->static_options) {
        LV_LOG_INFO("Converting static options to dynamic");
        new_options = lv_malloc(new_len);
        if(new_options) lv_strcpy(new_options, dropdown->options);
    }
    else {
        new_options = lv_realloc(dropdown->options, new_len);
    }

    LV_ASSERT_MALLOC(new_options);
    if(new_options == NULL) {
        LV_LOG_WARN("Couldn't reallocate the buffer for the options");
#if LV_USE_ARABIC_PERSIAN_CHARS
        lv_free(ap_tmp_buf);
#endif
        return;
    }

    /*Insert to the beginning*/
    if(pos == 0) {
        lv_text_ins(new_options, 0, ins_buf);
        lv_text_ins(new_options, lv_text_get_encoded_length(ins_buf), "\n");
    }
    /*Insert to the end*/
    else if(pos ==  LV_DROPDOWN_POS_LAST || pos >= dropdown->option_cnt) {
        new_options[old_len] = '\n';
        new_options[old_len + 1] = '\0';
        lv_strcat(new_options, ins_buf);
    }
    /*Insert to the middle*/
    else {
        /*Find the insert character position after a '\n'*/
        uint32_t ins_byte_pos;
        uint32_t option_cnt = 0;
        for(ins_byte_pos = 0; new_options[ins_byte_pos] != '\0'; ins_byte_pos++) {
            if(option_cnt == pos) break;
            if(new_options[ins_byte_pos] == '\n') option_cnt++;
        }

        uint32_t ins_char_pos = lv_text_encoded_get_char_id(new_options, ins_byte_pos);
        lv_text_ins(new_options, ins_char_pos, ins_buf);
        ins_char_pos += lv_text_get_encoded_length(ins_buf);
        lv_text_ins(new_options, ins_char_pos, "\n");
    }

    dropdown->options = new_options;
    dropdown->option_cnt++;
    dropdown->static_options = 0;

#if LV_USE_TRANSLATION
    if(dropdown->options_translation_tag) {
        LV_LOG_WARN("Adding an option to translated options removed the translation tag");
        remove_options_translation_tag(obj);
    }
#endif

#if LV_USE_ARABIC_PERSIAN_CHARS
    lv_free(ap_tmp_buf);
#endif

    refresh_size(obj);
    refresh_list_label(obj);
}

#if LV_USE_TRANSLATION
void lv_dropdown_set_options_translation_tag(lv_obj_t * obj, const char * tag)
{
    LV_CHECK_OBJ(obj, MY_CLASS, return);
    LV_CHECK_ARG(tag && tag[0] != '\0', return);

    lv_dropdown_t * dropdown = (lv_dropdown_t *)obj;
    char * new_tag = lv_strdup(tag);
    LV_ASSERT_MALLOC(new_tag);
    if(new_tag == NULL) {
        LV_LOG_WARN("Failed to allocate memory for new tag");
        return;
    }

    lv_result_t res = update_options(obj, lv_tr(new_tag));
    if(res == LV_RESULT_INVALID) {
        LV_LOG_WARN("Couldn't set the translated text");
        lv_free(new_tag);
        return;
    }

    lv_free(dropdown->options_translation_tag);
    dropdown->options_translation_tag = new_tag;

    refresh_size(obj);
    refresh_list_label(obj);
}
#endif /*LV_USE_TRANSLATION*/

void lv_dropdown_clear_options(lv_obj_t * obj)
{
    LV_CHECK_OBJ(obj, MY_CLASS, return);

    remove_options_translation_tag(obj);

    lv_dropdown_t * dropdown = (lv_dropdown_t *)obj;
    if(dropdown->options == NULL) return;

    if(dropdown->static_options == 0)
        lv_free(dropdown->options);

    dropdown->options = NULL;
    dropdown->static_options = 1;
    dropdown->option_cnt = 0;

    refresh_size(obj);
    refresh_list_label(obj);
}

void lv_dropdown_set_selected(lv_obj_t * obj, uint32_t sel_opt)
{
    LV_CHECK_OBJ(obj, MY_CLASS, return);

    lv_dropdown_t * dropdown = (lv_dropdown_t *)obj;
    /*An empty dropdown has no last option to clamp to.*/
    if(dropdown->option_cnt == 0) {
        dropdown->sel_opt_id = 0;
        dropdown->sel_opt_id_orig = 0;
        return;
    }

    if(dropdown->sel_opt_id == sel_opt) return;

    dropdown->sel_opt_id      = sel_opt < dropdown->option_cnt ? sel_opt : dropdown->option_cnt - 1;
    dropdown->sel_opt_id_orig = dropdown->sel_opt_id;

    if(dropdown->list) {
        position_to_selected(obj, LV_ANIM_OFF);
    }

    refresh_size(obj);
}

void lv_dropdown_set_dir(lv_obj_t * obj, lv_dir_t dir)
{
    LV_CHECK_OBJ(obj, MY_CLASS, return);

    lv_dropdown_t * dropdown = (lv_dropdown_t *)obj;
    if(dropdown->dir == dir) return;

    dropdown->dir = dir;

    lv_obj_invalidate(obj);
}

void lv_dropdown_set_symbol(lv_obj_t * obj, const void * symbol)
{
    LV_CHECK_OBJ(obj, MY_CLASS, return);

    lv_dropdown_t * dropdown = (lv_dropdown_t *)obj;
    dropdown->symbol = symbol;
    refresh_size(obj);
}

void lv_dropdown_set_selected_highlight(lv_obj_t * obj, bool en)
{
    LV_CHECK_OBJ(obj, MY_CLASS, return);

    lv_dropdown_t * dropdown = (lv_dropdown_t *)obj;
    dropdown->selected_highlight = en;
    if(dropdown->list) lv_obj_invalidate(dropdown->list);
}

/*=====================
 * Getter functions
 *====================*/

lv_obj_t * lv_dropdown_get_list(lv_obj_t * obj)
{
    LV_CHECK_OBJ(obj, MY_CLASS, return NULL);
    lv_dropdown_t * dropdown = (lv_dropdown_t *)obj;

    return dropdown->list;
}

const char * lv_dropdown_get_text(lv_obj_t * obj)
{
    LV_CHECK_OBJ(obj, MY_CLASS, return NULL);
    lv_dropdown_t * dropdown = (lv_dropdown_t *)obj;

    return dropdown->text;
}

const char * lv_dropdown_get_options(const lv_obj_t * obj)
{
    LV_CHECK_OBJ(obj, MY_CLASS, return NULL);

    lv_dropdown_t * dropdown = (lv_dropdown_t *)obj;
    return dropdown->options == NULL ? "" : dropdown->options;
}

uint32_t lv_dropdown_get_selected(const lv_obj_t * obj)
{
    LV_CHECK_OBJ(obj, MY_CLASS, return 0);

    lv_dropdown_t * dropdown = (lv_dropdown_t *)obj;

    return dropdown->sel_opt_id;
}

uint32_t lv_dropdown_get_option_count(const lv_obj_t * obj)
{
    LV_CHECK_OBJ(obj, MY_CLASS, return 0);

    lv_dropdown_t * dropdown = (lv_dropdown_t *)obj;

    return dropdown->option_cnt;
}

void lv_dropdown_get_selected_str(const lv_obj_t * obj, char * buf, uint32_t buf_size)
{
    LV_CHECK_OBJ(obj, MY_CLASS, return);
    LV_CHECK_ARG(buf != NULL, return);

    lv_dropdown_t * dropdown = (lv_dropdown_t *)obj;

    uint32_t i;
    uint32_t line        = 0;
    size_t txt_len;

    if(dropdown->options)  {
        txt_len     = lv_strlen(dropdown->options);
    }
    else {
        buf[0] = '\0';
        return;
    }

    for(i = 0; i < txt_len && line != dropdown->sel_opt_id_orig; i++) {
        if(dropdown->options[i] == '\n') line++;
    }

    uint32_t c;
    for(c = 0; i < txt_len && dropdown->options[i] != '\n'; c++, i++) {
        if(buf_size && c >= buf_size - 1) {
            LV_LOG_WARN("the buffer was too small");
            break;
        }
        buf[c] = dropdown->options[i];
    }

    buf[c] = '\0';
}

int32_t lv_dropdown_get_option_index(lv_obj_t * obj, const char * option)
{
    LV_CHECK_OBJ(obj, MY_CLASS, return 0);
    LV_CHECK_ARG(option != NULL, return 0);

    const char * opts = lv_dropdown_get_options(obj);
    const uint32_t option_count = lv_dropdown_get_option_count(obj);
    int32_t res = find_option_index(opts, option_count, option);
#if LV_USE_ARABIC_PERSIAN_CHARS
    lv_dropdown_t * dropdown = (lv_dropdown_t *)obj;
    if(res < 0 && !dropdown->static_options) {
        char * ap_buf = lv_malloc(lv_text_ap_strlen(option) + 1);
        LV_ASSERT_MALLOC(ap_buf);
        if(ap_buf == NULL) {
            LV_LOG_WARN("Couldn't allocate buffer for the Arabic conversion");
            return -1;
        }
        lv_text_ap_proc(option, ap_buf);
        res = find_option_index(opts, option_count, ap_buf);
        lv_free(ap_buf);
    }
#endif

    return res;
}

const char * lv_dropdown_get_symbol(lv_obj_t * obj)
{
    LV_CHECK_OBJ(obj, MY_CLASS, return 0);
    lv_dropdown_t * dropdown = (lv_dropdown_t *)obj;
    return dropdown->symbol;
}

bool lv_dropdown_get_selected_highlight(lv_obj_t * obj)
{
    LV_CHECK_OBJ(obj, MY_CLASS, return false);
    lv_dropdown_t * dropdown = (lv_dropdown_t *)obj;
    return dropdown->selected_highlight;
}

lv_dir_t lv_dropdown_get_dir(const lv_obj_t * obj)
{
    LV_CHECK_OBJ(obj, MY_CLASS, return 0);
    lv_dropdown_t * dropdown = (lv_dropdown_t *)obj;
    return dropdown->dir;
}

/*=====================
 * Other functions
 *====================*/

void lv_dropdown_open(lv_obj_t * dropdown_obj)
{
    LV_CHECK_OBJ(dropdown_obj, MY_CLASS, return);

    lv_dropdown_t * dropdown = (lv_dropdown_t *)dropdown_obj;

    lv_obj_add_state(dropdown_obj, LV_STATE_CHECKED);
    lv_obj_set_parent(dropdown->list, lv_obj_get_screen(dropdown_obj));
    lv_obj_move_to_index(dropdown->list, -1);
    lv_obj_set_hidden(dropdown->list, false);

    /*To allow styling the list*/
    lv_obj_send_event(dropdown_obj, LV_EVENT_READY, NULL);

    refresh_list_label(dropdown_obj);
}

void lv_dropdown_close(lv_obj_t * obj)
{
    LV_CHECK_OBJ(obj, MY_CLASS, return);

    lv_obj_remove_state(obj, LV_STATE_CHECKED);
    lv_dropdown_t * dropdown = (lv_dropdown_t *)obj;

    dropdown->pr_opt_id = LV_DROPDOWN_PR_NONE;
    lv_obj_set_hidden(dropdown->list, true);

    lv_obj_send_event(obj, LV_EVENT_CANCEL, NULL);
}

bool lv_dropdown_is_open(lv_obj_t * obj)
{
    LV_CHECK_OBJ(obj, MY_CLASS, return false);
    lv_dropdown_t * dropdown = (lv_dropdown_t *)obj;

    return lv_obj_is_hidden(dropdown->list) ? false : true;
}

#if LV_USE_OBSERVER

lv_observer_t * lv_dropdown_bind_value(lv_obj_t * obj, lv_subject_t * subject)
{
    LV_CHECK_OBJ(obj, MY_CLASS, return NULL);
    LV_CHECK_ARG(subject != NULL, return NULL);
    LV_CHECK_ARG_FORMAT_MSG(subject->type == LV_SUBJECT_TYPE_INT, return NULL,
                            "Incompatible subject type: %d", subject->type);

    lv_obj_add_event_cb(obj, dropdown_value_changed_event_cb, LV_EVENT_VALUE_CHANGED, subject);

    lv_observer_t * observer = lv_subject_add_observer_obj(subject, dropdown_value_observer_cb, obj, NULL);
    return observer;
}
#endif /*LV_USE_OBSERVER*/



/**********************
 *   STATIC FUNCTIONS
 **********************/

static lv_obj_t * lv_dropdown_list_create(lv_obj_t * parent)
{
    LV_LOG_INFO("begin");
    lv_obj_t * obj = lv_obj_class_create_obj(&lv_dropdownlist_class, parent);
    lv_obj_class_init_obj(obj);
    return obj;
}

static void lv_dropdown_constructor(const lv_obj_class_t * class_p, lv_obj_t * obj)
{
    LV_UNUSED(class_p);
    LV_TRACE_OBJ_CREATE("begin");
    LV_ASSERT(obj != NULL);

    lv_dropdown_t * dropdown = (lv_dropdown_t *)obj;

    /*Initialize the allocated 'ext'*/
    dropdown->list          = NULL;
    dropdown->options     = NULL;
    dropdown->symbol         = LV_SYMBOL_DOWN;
    dropdown->text         = NULL;
    dropdown->static_options = 1;
    dropdown->selected_highlight = 1;
    dropdown->static_text = 1;
    dropdown->sel_opt_id      = 0;
    dropdown->sel_opt_id_orig = 0;
    dropdown->pr_opt_id = LV_DROPDOWN_PR_NONE;
    dropdown->option_cnt      = 0;
    dropdown->dir = LV_DIR_BOTTOM;

    lv_obj_set_scroll_on_focus(obj, true);
#if LV_WIDGETS_HAS_DEFAULT_VALUE
    lv_dropdown_set_options_static(obj, "Option 1\nOption 2\nOption 3");
#endif

    dropdown->list = lv_dropdown_list_create(lv_obj_get_screen(obj));
    lv_dropdown_list_t * list = (lv_dropdown_list_t *)dropdown->list;
    list->dropdown = obj;

    LV_TRACE_OBJ_CREATE("finished");
}

static void lv_dropdown_destructor(const lv_obj_class_t * class_p, lv_obj_t * obj)
{
    LV_UNUSED(class_p);
    LV_ASSERT(obj != NULL);
    lv_dropdown_t * dropdown = (lv_dropdown_t *)obj;

    if(dropdown->list) {
        lv_obj_delete(dropdown->list);
        dropdown->list = NULL;
    }

    if(!dropdown->static_options) lv_free(dropdown->options);
    dropdown->options = NULL;

    if(!dropdown->static_text) lv_free(dropdown->text);
    dropdown->text = NULL;

#if LV_USE_TRANSLATION
    lv_free(dropdown->text_translation_tag);
    dropdown->text_translation_tag = NULL;
    lv_free(dropdown->options_translation_tag);
    dropdown->options_translation_tag = NULL;
#endif /*LV_USE_TRANSLATION*/
}

static void lv_dropdownlist_constructor(const lv_obj_class_t * class_p, lv_obj_t * obj)
{
    LV_UNUSED(class_p);
    LV_TRACE_OBJ_CREATE("begin");
    LV_ASSERT(obj != NULL);

    lv_obj_set_scroll_on_focus(obj, false);
    lv_obj_set_click_focusable(obj, false);
    lv_obj_set_ignore_layout(obj, true);
    lv_obj_set_hidden(obj, true);

    lv_label_create(obj);

    LV_TRACE_OBJ_CREATE("finished");
}

static void lv_dropdownlist_destructor(const lv_obj_class_t * class_p, lv_obj_t * list_obj)
{
    LV_UNUSED(class_p);
    LV_ASSERT(list_obj != NULL);
    lv_dropdown_list_t * list = (lv_dropdown_list_t *)list_obj;
    lv_obj_t * dropdown_obj = list->dropdown;
    lv_dropdown_t * dropdown = (lv_dropdown_t *)dropdown_obj;
    dropdown->list = NULL;
}

static void lv_dropdown_event(const lv_obj_class_t * class_p, lv_event_t * e)
{
    LV_UNUSED(class_p);
    LV_ASSERT(e != NULL);

    lv_result_t res;

    /*Call the ancestor's event handler*/
    res = lv_obj_event_base(MY_CLASS, e);
    if(res != LV_RESULT_OK) return;

    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t * obj = lv_event_get_current_target(e);
    lv_dropdown_t * dropdown = (lv_dropdown_t *)obj;

    if(code == LV_EVENT_FOCUSED) {
        lv_group_t * g = lv_obj_get_group(obj);
        const bool editing = g && lv_group_get_editing(g);
        lv_indev_t * indev = lv_indev_active();
        lv_indev_type_t indev_type = indev != NULL ? lv_indev_get_type(indev) : LV_INDEV_TYPE_NONE;

        /*Encoders need special handling*/
        if(indev_type == LV_INDEV_TYPE_ENCODER) {
            /*Open the list if editing*/
            if(editing) {
                lv_dropdown_open(obj);
            }
            /*Close the list if navigating*/
            else {
                dropdown->sel_opt_id = dropdown->sel_opt_id_orig;
                lv_dropdown_close(obj);
            }
        }
    }
    else if(code == LV_EVENT_DEFOCUSED || code == LV_EVENT_LEAVE) {
        lv_dropdown_close(obj);
    }
    else if(code == LV_EVENT_RELEASED) {
        res = btn_release_handler(obj);
        if(res != LV_RESULT_OK)
            return;
    }
    else if(code == LV_EVENT_VALUE_CHANGED) {
        refresh_size(obj);
    }
    else if(code == LV_EVENT_STYLE_CHANGED) {
        lv_obj_refresh_self_size(obj);
    }
    else if(code == LV_EVENT_GET_SELF_SIZE) {
        const lv_font_t * font = lv_obj_get_style_text_font_internal(obj, LV_PART_MAIN);

        lv_point_t size;
        size.x = 0;
        size.y = 0;

        /* Calculate the symbol width */
        int32_t symbol_w = 0;
        if(dropdown->symbol) {
            lv_draw_label_dsc_t symbol_dsc;
            lv_draw_label_dsc_init(&symbol_dsc);

            lv_image_src_t symbol_type = lv_image_src_get_type(dropdown->symbol);
            if(symbol_type == LV_IMAGE_SRC_SYMBOL) {
                lv_point_t text_size;

                lv_text_get_size_internal(&text_size,
                                          dropdown->symbol,
                                          symbol_dsc.font,
                                          symbol_dsc.letter_space,
                                          symbol_dsc.line_space,
                                          LV_COORD_MAX,
                                          symbol_dsc.flag);
                symbol_w = text_size.x;
            }
            else {
                lv_image_header_t header;
                lv_result_t decoder_res = lv_image_decoder_get_info(dropdown->symbol, &header);
                if(decoder_res == LV_RESULT_OK) {
                    symbol_w = header.w;
                }
                else {
                    symbol_w = 0;
                }
            }
            size.x += symbol_w;
            size.x += lv_obj_get_style_pad_column_internal(obj, LV_PART_MAIN);
        }

        /* Calculate the text width */
        const char * opt_txt;
        char buf[128];
        if(dropdown->text)
            opt_txt = dropdown->text;
        else {
            lv_dropdown_get_selected_str(obj, buf, 128);
            opt_txt = buf;
        }

        if(opt_txt == NULL) {
            size.y = LV_MAX(size.y, lv_font_get_line_height_internal(font));
        }
        else {
            lv_draw_label_dsc_t dsc;
            lv_draw_label_dsc_init(&dsc);

            lv_point_t text_size;
            int32_t max_width = lv_obj_calc_dynamic_width(obj, LV_STYLE_MAX_WIDTH) - size.x;
            lv_text_get_size_internal(&text_size, opt_txt, font, dsc.letter_space, dsc.line_space, max_width, dsc.flag);

            size.x += text_size.x;
            size.y = LV_MAX(size.y, text_size.y);
        }

        lv_point_t * p = lv_event_get_param(e);
        p->x = LV_MAX(p->x, size.x);
        p->y = LV_MAX(p->y, size.y);
    }
    else if(code == LV_EVENT_KEY) {
        uint32_t c = lv_event_get_key(e);
        if(c == LV_KEY_RIGHT || c == LV_KEY_DOWN) {
            if(!lv_dropdown_is_open(obj)) {
                lv_dropdown_open(obj);
            }
            else if(dropdown->sel_opt_id + 1 < dropdown->option_cnt) {
                dropdown->sel_opt_id++;
                position_to_selected(obj, LV_ANIM_ON);
            }
        }
        else if(c == LV_KEY_LEFT || c == LV_KEY_UP) {

            if(!lv_dropdown_is_open(obj)) {
                lv_dropdown_open(obj);
            }
            else if(dropdown->sel_opt_id > 0) {
                dropdown->sel_opt_id--;
                position_to_selected(obj, LV_ANIM_ON);
            }
        }
        else if(c == LV_KEY_ESC) {
            dropdown->sel_opt_id = dropdown->sel_opt_id_orig;
            lv_dropdown_close(obj);
        }
        else if(c == LV_KEY_ENTER) {
            /* Handle the ENTER key only if it was send by another object.
             * Do no process it if ENTER is sent by the dropdown because it's handled in LV_EVENT_RELEASED */
            lv_obj_t * indev_obj = lv_indev_get_active_obj();
            if(indev_obj != obj) {
                res = btn_release_handler(obj);
                if(res != LV_RESULT_OK)
                    return;
            }
        }
    }
    else if(code == LV_EVENT_ROTARY) {
        if(!lv_dropdown_is_open(obj)) {
            lv_dropdown_open(obj);
        }
        else {
            int32_t r = lv_event_get_rotary_diff(e);
            int32_t new_id = dropdown->sel_opt_id + r;
            new_id = LV_CLAMP(0, new_id, (int32_t)dropdown->option_cnt - 1);

            dropdown->sel_opt_id = new_id;
            position_to_selected(obj, LV_ANIM_ON);
        }
    }
    else if(code == LV_EVENT_DRAW_MAIN) {
        draw_main(e);
    }
#if LV_USE_TRANSLATION
    else if(code == LV_EVENT_TRANSLATION_LANGUAGE_CHANGED) {
        if(dropdown->text_translation_tag) {
            lv_result_t text_res = update_text(obj, lv_tr(dropdown->text_translation_tag));
            if(text_res == LV_RESULT_INVALID) {
                LV_LOG_WARN("Couldn't update the translated text");
            }
            else {
                refresh_size(obj);
            }
        }
        if(dropdown->options_translation_tag) {
            /*Keep the selected option on language change*/
            uint32_t prev_sel = dropdown->sel_opt_id;
            lv_result_t opts_res = update_options(obj, lv_tr(dropdown->options_translation_tag));
            if(opts_res == LV_RESULT_INVALID) {
                LV_LOG_WARN("Couldn't update the translated options");
            }
            else {
                refresh_size(obj);

                dropdown->sel_opt_id = LV_MIN(prev_sel, dropdown->option_cnt - 1);
                dropdown->sel_opt_id_orig = dropdown->sel_opt_id;

                refresh_list_label(obj);
            }
        }
    }
#endif /*LV_USE_TRANSLATION*/
}

static void lv_dropdown_list_event(const lv_obj_class_t * class_p, lv_event_t * e)
{
    LV_UNUSED(class_p);
    LV_ASSERT(e != NULL);

    lv_result_t res;

    /*Call the ancestor's event handler*/
    lv_event_code_t code = lv_event_get_code(e);
    if(code != LV_EVENT_DRAW_POST) {
        res = lv_obj_event_base(MY_CLASS_LIST, e);
        if(res != LV_RESULT_OK) return;
    }
    lv_obj_t * list = lv_event_get_current_target(e);
    lv_obj_t * dropdown_obj = ((lv_dropdown_list_t *)list)->dropdown;
    lv_dropdown_t * dropdown = (lv_dropdown_t *)dropdown_obj;

    if(code == LV_EVENT_RELEASED) {
        lv_indev_t * indev = lv_event_get_indev(e);
        if(indev == NULL || lv_indev_get_scroll_obj(indev) == NULL) {
            list_release_handler(list);
        }
    }
    else if(code == LV_EVENT_PRESSED) {
        list_press_handler(list);
    }
    else if(code == LV_EVENT_SCROLL_BEGIN) {
        dropdown->pr_opt_id = LV_DROPDOWN_PR_NONE;
        lv_obj_invalidate(list);
    }
    else if(code == LV_EVENT_DRAW_POST) {
        draw_list(e);
        res = lv_obj_event_base(MY_CLASS_LIST, e);
        if(res != LV_RESULT_OK) return;
    }
}

static void draw_main(lv_event_t * e)
{
    LV_ASSERT(e != NULL);
    lv_obj_t * obj = lv_event_get_current_target(e);
    lv_dropdown_t * dropdown = (lv_dropdown_t *)obj;
    lv_layer_t * layer = lv_event_get_layer(e);

    int32_t border_width = lv_obj_get_style_border_width_internal(obj, LV_PART_MAIN);
    int32_t left = lv_obj_get_style_pad_left_internal(obj, LV_PART_MAIN) + border_width;
    int32_t right = lv_obj_get_style_pad_right_internal(obj, LV_PART_MAIN) + border_width;

    lv_text_attributes_t attributes = {0};
    lv_draw_label_dsc_t symbol_dsc;
    lv_draw_label_dsc_init(&symbol_dsc);
    symbol_dsc.base.layer = layer;
    lv_obj_init_draw_label_dsc(obj, LV_PART_INDICATOR, &symbol_dsc);

    /*If no text specified use the selected option*/
    const char * opt_txt;
    char buf[128];
    if(dropdown->text) opt_txt = dropdown->text;
    else {
        lv_dropdown_get_selected_str(obj, buf, 128);
        opt_txt = buf;
    }

    bool symbol_to_left = false;
    if(dropdown->dir == LV_DIR_LEFT) symbol_to_left = true;
    if(lv_obj_get_style_base_dir_internal(obj, LV_PART_MAIN) == LV_BASE_DIR_RTL) symbol_to_left = true;

    int32_t symbol_w = -1;
    if(dropdown->symbol) {
        lv_image_src_t symbol_type = lv_image_src_get_type(dropdown->symbol);
        int32_t symbol_h;
        if(symbol_type == LV_IMAGE_SRC_SYMBOL) {
            lv_point_t size;

            attributes.letter_space = symbol_dsc.letter_space;
            attributes.line_space = symbol_dsc.line_space;
            attributes.max_width = LV_COORD_MAX;
            attributes.text_flags = symbol_dsc.flag;

            lv_text_get_size_attributes(&size, dropdown->symbol, symbol_dsc.font, &attributes);
            symbol_w = size.x;
            symbol_h = size.y;
        }
        else {
            lv_image_header_t header;
            lv_result_t res = lv_image_decoder_get_info(dropdown->symbol, &header);
            if(res == LV_RESULT_OK) {
                symbol_w = header.w;
                symbol_h = header.h;
            }
            else {
                symbol_w = -1;
                symbol_h = -1;
            }
        }

        lv_area_t symbol_area;
        symbol_area.y1 = obj->coords.y1;
        symbol_area.y2 = symbol_area.y1 + symbol_h - 1;
        symbol_area.x1 = obj->coords.x1;
        symbol_area.x2 = symbol_area.x1 + symbol_w - 1;
        if(symbol_to_left) {
            lv_area_align(&obj->coords, &symbol_area, LV_ALIGN_LEFT_MID, left, 0);
        }
        else {
            lv_area_align(&obj->coords, &symbol_area, LV_ALIGN_RIGHT_MID, -right, 0);
        }

        if(symbol_type == LV_IMAGE_SRC_SYMBOL) {
            symbol_dsc.text = dropdown->symbol;
            lv_draw_label(layer, &symbol_dsc, &symbol_area);
        }
        else {
            lv_draw_image_dsc_t img_dsc;
            lv_draw_image_dsc_init(&img_dsc);
            img_dsc.base.layer = layer;
            lv_obj_init_draw_image_dsc(obj, LV_PART_INDICATOR, &img_dsc);
            lv_point_set(&img_dsc.pivot, symbol_w / 2, symbol_h / 2);
            img_dsc.rotation = lv_obj_get_style_transform_rotation_internal(obj, LV_PART_INDICATOR);
            img_dsc.src = dropdown->symbol;
            lv_draw_image(layer, &img_dsc, &symbol_area);
        }
    }

    lv_draw_label_dsc_t label_dsc;
    lv_draw_label_dsc_init(&label_dsc);
    label_dsc.base.layer = layer;
    lv_obj_init_draw_label_dsc(obj, LV_PART_MAIN, &label_dsc);
    label_dsc.flag |= LV_TEXT_FLAG_EXPAND;

    attributes.letter_space = label_dsc.letter_space;
    attributes.max_width = LV_COORD_MAX;
    attributes.line_space = label_dsc.line_space;
    attributes.text_flags = label_dsc.flag;

    lv_point_t size;
    lv_text_get_size_attributes(&size, opt_txt, label_dsc.font, &attributes);

    lv_area_t txt_area;
    txt_area.x1 = obj->coords.x1 + left;
    txt_area.x2 = obj->coords.x2 - right;
    txt_area.y1 = obj->coords.y1;
    txt_area.y2 = txt_area.y1 + size.y - 1;
    lv_area_align(&obj->coords, &txt_area, LV_ALIGN_CENTER, 0, 0);

    /*Center align the text if no symbol*/
    if(dropdown->symbol == NULL && label_dsc.align == LV_TEXT_ALIGN_AUTO) {
        label_dsc.align = LV_TEXT_ALIGN_CENTER;
    }
    else {
        /*Add some space between the label and symbol*/
        symbol_w += lv_obj_get_style_pad_column_internal(obj, LV_PART_MAIN);

        /*Text to the right*/
        if(symbol_to_left) {
            if(label_dsc.align == LV_TEXT_ALIGN_AUTO) label_dsc.align = LV_TEXT_ALIGN_RIGHT;
            txt_area.x1 += symbol_w;
            lv_area_align(&obj->coords, &txt_area, LV_ALIGN_RIGHT_MID, -right, 0);
        }
        else {
            if(label_dsc.align == LV_TEXT_ALIGN_AUTO) label_dsc.align = LV_TEXT_ALIGN_LEFT;
            txt_area.x2 -= symbol_w;
            lv_area_align(&obj->coords, &txt_area, LV_ALIGN_LEFT_MID, left, 0);
        }
    }

    label_dsc.text = opt_txt;

    /*Clip the text horizontally so a long text doesn't run under the symbol*/
    const lv_area_t clip_area_ori = layer->_clip_area;
    layer->_clip_area.x1 = LV_MAX(clip_area_ori.x1, txt_area.x1);
    layer->_clip_area.x2 = LV_MIN(clip_area_ori.x2, txt_area.x2);
    if(layer->_clip_area.x1 <= layer->_clip_area.x2) {
        lv_draw_label(layer, &label_dsc, &txt_area);
    }
    layer->_clip_area = clip_area_ori;
}

static void refresh_size(lv_obj_t * obj)
{
    LV_ASSERT(obj != NULL);
    /*Always invalidate as `lv_obj_refresh_self_size` invalidates only content sized widgets*/
    lv_obj_invalidate(obj);
    lv_obj_refresh_self_size(obj);
}

static void draw_list(lv_event_t * e)
{
    LV_ASSERT(e != NULL);
    lv_obj_t * list_obj = lv_event_get_current_target(e);
    lv_dropdown_list_t * list = (lv_dropdown_list_t *)list_obj;
    lv_obj_t * dropdown_obj = list->dropdown;
    lv_dropdown_t * dropdown = (lv_dropdown_t *)dropdown_obj;
    lv_layer_t * layer = lv_event_get_layer(e);

    /* Clip area might be too large too to shadow but
     * the selected option can be drawn on only the background*/
    lv_area_t clip_area_core;
    bool has_common;
    has_common = lv_area_intersect(&clip_area_core, &layer->_clip_area, &dropdown->list->coords);
    if(has_common) {
        const lv_area_t clip_area_ori = layer->_clip_area;
        layer->_clip_area = clip_area_core;
        if(dropdown->selected_highlight) {
            if(dropdown->pr_opt_id == dropdown->sel_opt_id) {
                draw_box(dropdown_obj, layer, dropdown->pr_opt_id, LV_STATE_CHECKED | LV_STATE_PRESSED);
                draw_box_label(dropdown_obj, layer, dropdown->pr_opt_id, LV_STATE_CHECKED | LV_STATE_PRESSED);
            }
            else {
                draw_box(dropdown_obj, layer, dropdown->pr_opt_id, LV_STATE_PRESSED);
                draw_box_label(dropdown_obj, layer, dropdown->pr_opt_id, LV_STATE_PRESSED);
                draw_box(dropdown_obj, layer, dropdown->sel_opt_id, LV_STATE_CHECKED);
                draw_box_label(dropdown_obj, layer, dropdown->sel_opt_id, LV_STATE_CHECKED);
            }
        }
        else {
            draw_box(dropdown_obj, layer, dropdown->pr_opt_id, LV_STATE_PRESSED);
            draw_box_label(dropdown_obj, layer, dropdown->pr_opt_id, LV_STATE_PRESSED);
        }
        layer->_clip_area = clip_area_ori;
    }
}

static void draw_box(lv_obj_t * dropdown_obj, lv_layer_t * layer, uint32_t id, lv_state_t state)
{
    LV_ASSERT(dropdown_obj != NULL);
    LV_ASSERT(layer != NULL);
    if(id == LV_DROPDOWN_PR_NONE) return;

    lv_dropdown_t * dropdown = (lv_dropdown_t *)dropdown_obj;
    lv_obj_t * list_obj = dropdown->list;
    lv_state_t state_ori = list_obj->state;

    if(state != list_obj->state) {
        list_obj->state = state;
        list_obj->skip_trans = 1;
    }

    /*Draw a rectangle under the selected item*/
    const lv_font_t * font    = lv_obj_get_style_text_font_internal(list_obj, LV_PART_SELECTED);
    int32_t line_space = lv_obj_get_style_text_line_space_internal(list_obj,  LV_PART_SELECTED);
    int32_t font_h         = lv_font_get_line_height_internal(font);

    /*Draw the selected*/
    lv_obj_t * label = get_label(dropdown_obj);
    LV_ASSERT(label != NULL);
    lv_area_t rect_area;
    rect_area.y1 = label->coords.y1;
    rect_area.y1 += id * (font_h + line_space);
    rect_area.y1 -= line_space / 2;

    rect_area.y2 = rect_area.y1 + font_h + line_space - 1;
    rect_area.x1 = dropdown->list->coords.x1;
    rect_area.x2 = dropdown->list->coords.x2;

    lv_draw_rect_dsc_t sel_rect;
    lv_draw_rect_dsc_init(&sel_rect);
    sel_rect.base.layer = layer;
    lv_obj_init_draw_rect_dsc(list_obj,  LV_PART_SELECTED, &sel_rect);
    lv_draw_rect(layer, &sel_rect, &rect_area);

    list_obj->state = state_ori;
    list_obj->skip_trans = 0;
}

static void draw_box_label(lv_obj_t * dropdown_obj, lv_layer_t * layer, uint32_t id, lv_state_t state)
{
    LV_ASSERT(dropdown_obj != NULL);
    LV_ASSERT(layer != NULL);
    if(id == LV_DROPDOWN_PR_NONE) return;

    lv_dropdown_t * dropdown = (lv_dropdown_t *)dropdown_obj;
    lv_obj_t * list_obj = dropdown->list;
    lv_state_t state_orig = list_obj->state;

    if(state != list_obj->state) {
        list_obj->state = state;
        list_obj->skip_trans = 1;
    }

    lv_draw_label_dsc_t label_dsc;
    lv_draw_label_dsc_init(&label_dsc);
    label_dsc.base.layer = layer;
    lv_obj_init_draw_label_dsc(list_obj, LV_PART_SELECTED, &label_dsc);

    label_dsc.line_space = lv_obj_get_style_text_line_space_internal(list_obj,
                                                                     LV_PART_SELECTED);  /*Line space should come from the list*/

    lv_obj_t * label = get_label(dropdown_obj);
    if(label == NULL) return;

    int32_t font_h        = lv_font_get_line_height_internal(label_dsc.font);

    lv_area_t area_sel;
    area_sel.y1 = label->coords.y1;
    area_sel.y1 += id * (font_h + label_dsc.line_space);
    area_sel.y1 -= label_dsc.line_space / 2;

    area_sel.y2 = area_sel.y1 + font_h + label_dsc.line_space - 1;
    area_sel.x1 = list_obj->coords.x1;
    area_sel.x2 = list_obj->coords.x2;
    lv_area_t mask_sel;
    bool area_ok;
    area_ok = lv_area_intersect(&mask_sel, &layer->_clip_area, &area_sel);
    if(area_ok) {
        const lv_area_t clip_area_ori = layer->_clip_area;
        layer->_clip_area = mask_sel;
        label_dsc.text = lv_label_get_text(label);
        lv_draw_label(layer, &label_dsc, &label->coords);
        layer->_clip_area = clip_area_ori;
    }
    list_obj->state = state_orig;
    list_obj->skip_trans = 0;
}

static lv_result_t btn_release_handler(lv_obj_t * obj)
{
    LV_ASSERT(obj != NULL);
    lv_dropdown_t * dropdown = (lv_dropdown_t *)obj;
    lv_indev_t * indev = lv_indev_active();
    if(indev == NULL || lv_indev_get_scroll_obj(indev) == NULL) {
        if(lv_dropdown_is_open(obj)) {
            lv_dropdown_close(obj);
            if(dropdown->sel_opt_id_orig != dropdown->sel_opt_id) {
                dropdown->sel_opt_id_orig = dropdown->sel_opt_id;
                lv_result_t res;
                uint32_t id  = dropdown->sel_opt_id; /*Just to use uint32_t in event data*/
                res = lv_obj_send_event(obj, LV_EVENT_VALUE_CHANGED, &id);
                if(res != LV_RESULT_OK) return res;
                lv_obj_invalidate(obj);
            }
            lv_indev_type_t indev_type = lv_indev_get_type(indev);
            if(indev_type == LV_INDEV_TYPE_ENCODER) {
                lv_group_set_editing(lv_obj_get_group(obj), false);
            }
        }
        else {
            lv_dropdown_open(obj);
        }
    }
    else {
        dropdown->sel_opt_id = dropdown->sel_opt_id_orig;
        lv_obj_invalidate(obj);
    }
    return LV_RESULT_OK;
}

/**
 * Called when a drop down list is released to open it or set new option
 * @param list_obj pointer to the drop down list's list
 * @return LV_RESULT_INVALID if the list is not being deleted in the user callback. Else LV_RESULT_OK
 */
static lv_result_t list_release_handler(lv_obj_t * list_obj)
{
    LV_ASSERT(list_obj != NULL);
    lv_dropdown_list_t * list = (lv_dropdown_list_t *) list_obj;
    lv_obj_t * dropdown_obj = list->dropdown;
    lv_dropdown_t * dropdown = (lv_dropdown_t *)dropdown_obj;

    lv_indev_t * indev = lv_indev_active();
    /*Leave edit mode once a new item is selected*/
    if(lv_indev_get_type(indev) == LV_INDEV_TYPE_ENCODER) {
        dropdown->sel_opt_id_orig = dropdown->sel_opt_id;
        lv_group_t * g      = lv_obj_get_group(dropdown_obj);
        if(lv_group_get_editing(g)) {
            lv_group_set_editing(g, false);
        }
    }

    /*Search the clicked option (For KEYPAD and ENCODER the new value should be already set)*/
    if(lv_indev_get_type(indev) == LV_INDEV_TYPE_POINTER || lv_indev_get_type(indev) == LV_INDEV_TYPE_BUTTON) {
        lv_point_t p;
        lv_indev_get_point(indev, &p);
        dropdown->sel_opt_id     = get_id_on_point(dropdown_obj, p.y);
        dropdown->sel_opt_id_orig = dropdown->sel_opt_id;
    }

    lv_dropdown_close(dropdown_obj);

    /*Invalidate to refresh the text*/
    if(dropdown->text == NULL) lv_obj_invalidate(dropdown_obj);

    uint32_t id  = dropdown->sel_opt_id; /*Just to use uint32_t in event data*/
    lv_result_t res = lv_obj_send_event(dropdown_obj, LV_EVENT_VALUE_CHANGED, &id);
    if(res != LV_RESULT_OK) return res;

    return LV_RESULT_OK;
}

static void list_press_handler(lv_obj_t * list_obj)
{
    LV_ASSERT(list_obj != NULL);
    lv_dropdown_list_t * list = (lv_dropdown_list_t *) list_obj;
    lv_obj_t * dropdown_obj = list->dropdown;
    lv_dropdown_t * dropdown = (lv_dropdown_t *)dropdown_obj;

    lv_indev_t * indev = lv_indev_active();
    if(indev && (lv_indev_get_type(indev) == LV_INDEV_TYPE_POINTER || lv_indev_get_type(indev) == LV_INDEV_TYPE_BUTTON)) {
        lv_point_t p;
        lv_indev_get_point(indev, &p);
        dropdown->pr_opt_id = get_id_on_point(dropdown_obj, p.y);
        lv_obj_invalidate(list_obj);
    }
}

static uint32_t get_id_on_point(lv_obj_t * dropdown_obj, int32_t y)
{
    LV_ASSERT(dropdown_obj != NULL);
    lv_dropdown_t * dropdown = (lv_dropdown_t *)dropdown_obj;
    lv_obj_t * label = get_label(dropdown_obj);
    if(label == NULL) return 0;
    y -= label->coords.y1;

    const lv_font_t * font = lv_obj_get_style_text_font_internal(label, LV_PART_MAIN);
    int32_t font_h = lv_font_get_line_height_internal(font);
    int32_t line_space = lv_obj_get_style_text_line_space_internal(label, LV_PART_MAIN);

    y += line_space / 2;
    int32_t h = font_h + line_space;

    uint32_t opt = y / h;

    if(opt >= dropdown->option_cnt) opt = dropdown->option_cnt - 1;
    return opt;
}

/**
 * Set the position of list when it is closed to show the selected item
 * @param dropdown_obj pointer to a drop down list
 * @param anim_en whether to animate the position change
 */
static void position_to_selected(lv_obj_t * dropdown_obj, lv_anim_enable_t anim_en)
{
    LV_ASSERT(dropdown_obj != NULL);
    lv_dropdown_t * dropdown = (lv_dropdown_t *)dropdown_obj;

    lv_obj_t * label = get_label(dropdown_obj);
    if(label == NULL) return;

    if(lv_obj_get_height(label) <= lv_obj_get_content_height(dropdown_obj)) return;

    const lv_font_t * font = lv_obj_get_style_text_font_internal(label, LV_PART_MAIN);
    int32_t font_h = lv_font_get_line_height_internal(font);
    int32_t line_space = lv_obj_get_style_text_line_space_internal(label, LV_PART_MAIN);
    int32_t unit_h = font_h + line_space;
    int32_t line_y1 = dropdown->sel_opt_id * unit_h;

    /*Scroll to the selected option*/
    lv_obj_scroll_to_y(dropdown->list, line_y1, anim_en);
    lv_obj_invalidate(dropdown->list);
}

static lv_obj_t * get_label(const lv_obj_t * obj)
{
    LV_ASSERT(obj != NULL);
    lv_dropdown_t * dropdown = (lv_dropdown_t *)obj;
    if(dropdown->list == NULL) return NULL;

    return lv_obj_get_child(dropdown->list, 0);
}

/**
 * Point the list's label to the current options. The label shows them as static
 * text (see `lv_dropdown_open`), so it has to be updated whenever the options are
 * replaced or freed.
 */
static void refresh_list_label(lv_obj_t * obj)
{
    lv_dropdown_t * dropdown = (lv_dropdown_t *)obj;
    if(dropdown->list == NULL) return;

    lv_obj_t * label = get_label(obj);
    if(label) lv_label_set_text_static(label, dropdown->options ? dropdown->options : "");

    if(dropdown->option_cnt == 0) {
        dropdown->sel_opt_id = 0;
        dropdown->sel_opt_id_orig = 0;
    }
    else if(dropdown->sel_opt_id >= dropdown->option_cnt) {
        dropdown->sel_opt_id = dropdown->option_cnt - 1;
        dropdown->sel_opt_id_orig = dropdown->sel_opt_id;
    }

    dropdown->pr_opt_id = LV_DROPDOWN_PR_NONE;
    lv_obj_invalidate(dropdown->list);
    if(!lv_obj_is_hidden(dropdown->list)) refresh_list_layout(obj);
}

static void refresh_list_layout(lv_obj_t * dropdown_obj)
{
    lv_dropdown_t * dropdown = (lv_dropdown_t *)dropdown_obj;
    lv_obj_t * label = get_label(dropdown_obj);
    if(label == NULL) return;

    lv_obj_set_width(dropdown->list, LV_SIZE_CONTENT);

    /*Fails inside a layout update, but the sizes are already final there*/
    lv_obj_update_layout(dropdown->list);
    /*Set smaller width to the width of the button*/
    if(lv_obj_get_width(dropdown->list) <= lv_obj_get_width(dropdown_obj) &&
       (dropdown->dir == LV_DIR_TOP || dropdown->dir == LV_DIR_BOTTOM)) {
        lv_obj_set_width(dropdown->list, lv_obj_get_width(dropdown_obj));
    }

    int32_t label_h = lv_obj_get_height(label);
    int32_t border_width = lv_obj_get_style_border_width_internal(dropdown->list, LV_PART_MAIN);
    int32_t top = lv_obj_get_style_pad_top_internal(dropdown->list, LV_PART_MAIN) + border_width;
    int32_t bottom = lv_obj_get_style_pad_bottom_internal(dropdown->list, LV_PART_MAIN) + border_width;

    int32_t list_fit_h = label_h + top + bottom;
    int32_t list_h = list_fit_h;

    lv_dir_t dir = dropdown->dir;
    /*No space on the bottom? See if top is better.*/
    if(dropdown->dir == LV_DIR_BOTTOM) {
        if(dropdown_obj->coords.y2 + list_h > LV_VER_RES) {
            if(dropdown_obj->coords.y1 > LV_VER_RES - dropdown_obj->coords.y2) {
                /*There is more space on the top, so make it drop up*/
                dir = LV_DIR_TOP;
                list_h = dropdown_obj->coords.y1 - 1;
            }
            else {
                list_h = LV_VER_RES - dropdown_obj->coords.y2 - 1 ;
            }
        }
    }
    /*No space on the top? See if bottom is better.*/
    else if(dropdown->dir == LV_DIR_TOP) {
        if(dropdown_obj->coords.y1 - list_h < 0) {
            if(dropdown_obj->coords.y1 < LV_VER_RES - dropdown_obj->coords.y2) {
                /*There is more space on the top, so make it drop up*/
                dir = LV_DIR_BOTTOM;
                list_h = LV_VER_RES - dropdown_obj->coords.y2;
            }
            else {
                list_h = dropdown_obj->coords.y1;
            }
        }
    }

    if(list_h > list_fit_h) list_h = list_fit_h;
    lv_obj_set_height(dropdown->list, list_h);

    /*Update the layout to know the real size of the list. It can be smaller than `list_h`
     *e.g. if a `max_height` style is applied on it.*/
    /*Fails inside a layout update, but the sizes are already final there*/
    lv_obj_update_layout(dropdown->list);

    position_to_selected(dropdown_obj, LV_ANIM_OFF);

    if(dir == LV_DIR_BOTTOM)     dropdown_list_align_bidi(dropdown, LV_DIR_BOTTOM);
    else if(dir == LV_DIR_TOP)   dropdown_list_align_bidi(dropdown, LV_DIR_TOP);
    else if(dir == LV_DIR_LEFT)  lv_obj_align_to(dropdown->list, dropdown_obj, LV_ALIGN_OUT_LEFT_TOP, 0, 0);
    else if(dir == LV_DIR_RIGHT) lv_obj_align_to(dropdown->list, dropdown_obj, LV_ALIGN_OUT_RIGHT_TOP, 0, 0);

    /*Fails inside a layout update, but the sizes are already final there*/
    lv_obj_update_layout(dropdown->list);

    if(dropdown->dir == LV_DIR_LEFT || dropdown->dir == LV_DIR_RIGHT) {
        int32_t y1 = lv_obj_get_y(dropdown->list);
        int32_t y2 = lv_obj_get_y2(dropdown->list);
        if(y2 >= LV_VER_RES) {
            lv_obj_set_y(dropdown->list, y1 - (y2 - LV_VER_RES) - 1);
        }
    }

    lv_text_align_t align = lv_obj_calculate_style_text_align(label, LV_PART_MAIN, lv_label_get_text(label));

    switch(align) {
        default:
        case LV_TEXT_ALIGN_LEFT:
            lv_obj_align(label, LV_ALIGN_TOP_LEFT, 0, 0);
            break;
        case LV_TEXT_ALIGN_RIGHT:
            lv_obj_align(label, LV_ALIGN_TOP_RIGHT, 0, 0);
            break;
        case LV_TEXT_ALIGN_CENTER:
            lv_obj_align(label, LV_ALIGN_TOP_MID, 0, 0);
            break;

    }
}

static void dropdown_list_align_bidi(lv_dropdown_t * dropdown, lv_dir_t dir)
{
    LV_ASSERT(dir == LV_DIR_TOP || dir == LV_DIR_BOTTOM);

    int32_t x_offset, pos_x;
    lv_area_t * coord = &dropdown->obj.coords;

    bool rtl = lv_obj_get_style_base_dir(dropdown->list, LV_PART_MAIN) == LV_BASE_DIR_RTL;

    lv_obj_t * list_parent = lv_obj_get_parent(dropdown->list);
    int32_t scroll_x = lv_obj_get_scroll_x(list_parent);
    int32_t space_left = lv_obj_get_style_space_left(list_parent, LV_PART_MAIN);

    if(rtl) {
        x_offset = coord->x2 - lv_obj_get_width(dropdown->list) + 1;
        pos_x = (list_parent->coords.x1 + space_left - scroll_x) +
                (lv_obj_get_content_width(list_parent) - lv_obj_get_width(dropdown->list) - x_offset);
    }
    else {
        x_offset = coord->x1;
        pos_x = x_offset - list_parent->coords.x1 - space_left + scroll_x;
    }

    lv_obj_set_x(dropdown->list, pos_x);
    if(dir == LV_DIR_BOTTOM) lv_obj_set_y(dropdown->list, coord->y2 + 1);
    else lv_obj_set_y(dropdown->list, coord->y1 - lv_obj_get_height(dropdown->list));
}

static lv_result_t update_text(lv_obj_t * obj, const char * text)
{
    LV_ASSERT(obj);

    lv_dropdown_t * dropdown = (lv_dropdown_t *)obj;

    if(!dropdown->static_text && text && dropdown->text && lv_streq(text, dropdown->text)) {
        LV_LOG_INFO("Same text is set dynamically already");
        return LV_RESULT_OK;
    }

    char * copied_text = NULL;
    if(text) {
#if LV_USE_ARABIC_PERSIAN_CHARS == 0
        size_t len = lv_strlen(text) + 1;
#else
        size_t len = lv_text_ap_strlen(text) + 1;
#endif
        copied_text = lv_malloc(len);
        LV_ASSERT_MALLOC(copied_text);
        if(copied_text == NULL) {
            LV_LOG_WARN("Couldn't set the text.");
            return LV_RESULT_INVALID;
        }

#if LV_USE_ARABIC_PERSIAN_CHARS == 0
        lv_strcpy(copied_text, text);
#else
        lv_text_ap_proc(text, copied_text);
#endif
    }

    /*Free only when successfully allocated*/
    if(!dropdown->static_text) lv_free(dropdown->text);

    /*Now the text is dynamically allocated*/
    dropdown->static_text = 0;
    dropdown->text = copied_text;

    return LV_RESULT_OK;
}

static lv_result_t update_options(lv_obj_t * obj, const char * options)
{
    LV_ASSERT(obj);
    LV_ASSERT(options);
    lv_dropdown_t * dropdown = (lv_dropdown_t *)obj;

    /*If Arabic processing is enabled dropdown->options is preprocessed already
     *but options are not, so can't compare them*/
#if LV_USE_ARABIC_PERSIAN_CHARS == 0
    if(!dropdown->static_options && lv_streq(options, dropdown->options)) {
        LV_LOG_INFO("Same options are set dynamically already");
        dropdown->sel_opt_id = 0;
        dropdown->sel_opt_id_orig = 0;
        return LV_RESULT_OK;
    }
#endif

    /*Allocate space for the new text*/
#if LV_USE_ARABIC_PERSIAN_CHARS == 0
    size_t len = lv_strlen(options) + 1;
#else
    size_t len = lv_text_ap_strlen(options) + 1;
#endif

    char * new_options = lv_malloc(len);
    LV_ASSERT_MALLOC(new_options);
    if(new_options == NULL) {
        LV_LOG_WARN("Couldn't allocate the options");
        return LV_RESULT_INVALID;
    }

    /*Free only when successfully allocated*/
    if(!dropdown->static_options) {
        lv_free(dropdown->options);
        dropdown->options = NULL;
    }
    dropdown->options = new_options;

#if LV_USE_ARABIC_PERSIAN_CHARS == 0
    lv_strcpy(dropdown->options, options);
#else
    lv_text_ap_proc(options, dropdown->options);
#endif

    dropdown->option_cnt = count_options_in_str(options);

    /*Now the options are dynamically allocated*/
    dropdown->static_options = 0;
    dropdown->sel_opt_id = 0;
    dropdown->sel_opt_id_orig = 0;

    return LV_RESULT_OK;
}

static uint32_t count_options_in_str(const char * options)
{
    /*Count the '\n'-s to determine the number of options*/
    uint32_t cnt = 0;
    uint32_t i;
    for(i = 0; options[i] != '\0'; i++) {
        if(options[i] == '\n') cnt++;
    }
    return cnt + 1;   /*Last option has no `\n`*/
}

static int32_t find_option_index(const char * opts, uint32_t option_count, const char * option)
{
    const size_t option_len = lv_strlen(option);
    const char * start = opts;

    for(uint32_t opt_i = 0; opt_i < option_count; opt_i++) {
        uint32_t char_i;
        for(char_i = 0; (start[char_i] != '\n') && (start[char_i] != '\0'); char_i++);

        if(option_len == char_i && (option_len == 0 || lv_memcmp(start, option, option_len) == 0)) {
            return (int32_t)opt_i;
        }

        start = &start[char_i];
        if(start[0] == '\n') start++;
    }

    return -1;
}

static void remove_options_translation_tag(lv_obj_t * obj)
{
    LV_ASSERT(obj);

#if LV_USE_TRANSLATION
    lv_dropdown_t * dropdown = (lv_dropdown_t *)obj;
    if(dropdown->options_translation_tag) {
        lv_free(dropdown->options_translation_tag);
        dropdown->options_translation_tag = NULL;
    }
#else
    LV_UNUSED(obj);
#endif /*LV_USE_TRANSLATION*/
}

static void remove_text_translation_tag(lv_obj_t * obj)
{
    LV_ASSERT(obj);

#if LV_USE_TRANSLATION
    lv_dropdown_t * dropdown = (lv_dropdown_t *)obj;
    if(dropdown->text_translation_tag) {
        lv_free(dropdown->text_translation_tag);
        dropdown->text_translation_tag = NULL;
    }
#else
    LV_UNUSED(obj);
#endif /*LV_USE_TRANSLATION*/
}

#if LV_USE_OBSERVER

static void dropdown_value_changed_event_cb(lv_event_t * e)
{
    LV_ASSERT(e != NULL);
    lv_obj_t * dropdown = lv_event_get_current_target(e);
    lv_subject_t * subject = lv_event_get_user_data(e);

    lv_subject_set_int(subject, lv_dropdown_get_selected(dropdown));
}

static void dropdown_value_observer_cb(lv_observer_t * observer, lv_subject_t * subject)
{
    LV_ASSERT(observer != NULL);
    LV_ASSERT(observer->target != NULL);
    LV_ASSERT(subject != NULL);
    lv_dropdown_set_selected(observer->target, subject->value.num);
}

#endif /*LV_USE_OBSERVER*/


#endif
