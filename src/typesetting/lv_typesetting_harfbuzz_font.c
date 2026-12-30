/**
 * @file lv_typesetting_harfbuzz_font.c
 * Creates the HarfBuzz faces and fonts for the LVGL fonts.
 */

/*********************
 *      INCLUDES
 *********************/

#include "lv_typesetting_harfbuzz_private.h"

#if LV_USE_TYPESETTING == LV_TYPESETTING_HARFBUZZ

#include "../font/lv_font_private.h"
#include <hb.h>

/*********************
 *      DEFINES
 *********************/

#define TTF_HEADER_SIZE         12
#define TTF_TABLE_RECORD_SIZE   16

/**********************
 *      TYPEDEFS
 **********************/

/** A TTF file opened with `lv_fs`. Its tables are loaded only when HarfBuzz needs them.*/
typedef struct {
    char * path;            /**< Path of the file with the drive letter of `lv_fs`*/
    uint8_t * records;      /**< The table records from the beginning of the file. They tell where the tables are*/
    uint32_t record_cnt;    /**< Number of table records*/
    uint32_t file_size;     /**< Size of the file in bytes. Used to detect the corrupted table records*/
} ttf_file_t;

/** A parsed TTF file. It doesn't depend on the font size, so the fonts made from the same file share it.*/
typedef struct _lv_hb_face_t {
    char * path;            /**< NULL if the file is in the memory*/
    const void * data;      /**< The file in the memory, or NULL if `path` is set*/
    uint32_t face_index;    /**< Index of the font in the file*/
    uint32_t ref_cnt;       /**< Number of fonts using this face. It's deleted when no font uses it*/
    bool is_os_path;        /**< true: `path` is opened with the OS; false: with `lv_fs`*/
    hb_face_t * hb_face;    /**< The parsed file in HarfBuzz*/
} lv_hb_face_t;

/** A font without a TTF file*/
typedef struct {
    const void * dsc;       /**< Identifies the font together with the callback, as `lv_font_t` can be copied*/

    /** Same as in `lv_font_t`. Used only to identify the font*/
    bool (*get_character_glyph)(const lv_font_t * font, lv_font_character_glyph_t * out, uint32_t character,
                                uint32_t character_next);
    const lv_font_t * font; /**< The font being shaped now. Valid only while shaping*/
    hb_font_t * hb_font;    /**< Makes HarfBuzz get the characters from `font`*/
} character_font_t;

/**********************
 *  STATIC PROTOTYPES
 **********************/

static hb_face_t * create_face(const lv_font_ttf_src_t * ttf_src);
static ttf_file_t * ttf_file_open(const char * path, uint32_t face_index);
static void ttf_file_close(void * user_data);
static hb_blob_t * ttf_file_load_table(hb_face_t * face, hb_tag_t tag, void * user_data);
static bool read_at(lv_fs_file_t * file, uint32_t pos, void * buf, uint32_t size);
static uint32_t get_u32(const uint8_t * buf);
static void free_table(void * user_data);

static character_font_t * find_character_font(const lv_font_t * font);
static hb_bool_t get_nominal_glyph_cb(hb_font_t * hb_font, void * font_data, hb_codepoint_t character,
                                      hb_codepoint_t * glyph, void * user_data);
static hb_position_t get_h_advance_cb(hb_font_t * hb_font, void * font_data, hb_codepoint_t glyph, void * user_data);

/**********************
 *  STATIC VARIABLES
 **********************/

/**********************
 *      MACROS
 **********************/

/**********************
 *   GLOBAL FUNCTIONS
 **********************/

void lv_typesetting_engine_hb_lists_init(struct _lv_typesetting_harfbuzz_t * state)
{
    LV_ASSERT(state != NULL);
    lv_ll_init(&state->faces, sizeof(lv_hb_face_t));
    lv_ll_init(&state->character_fonts, sizeof(character_font_t));
}

lv_hb_face_t * lv_typesetting_engine_hb_face_acquire(const lv_font_ttf_src_t * ttf_src)
{
    LV_ASSERT(ttf_src != NULL);

    lv_ll_t * faces = &lv_typesetting_engine_hb_get_state()->faces;
    lv_hb_face_t * face;
    LV_LL_READ(faces, face) {
        if(face->face_index != ttf_src->face_index) continue;

        bool is_same;
        if(ttf_src->path == NULL) is_same = face->path == NULL && face->data == ttf_src->data;
        else is_same = face->path && face->is_os_path == ttf_src->is_os_path && lv_streq(face->path, ttf_src->path);

        if(is_same) {
            face->ref_cnt++;
            return face;
        }
    }

    hb_face_t * hb_face = create_face(ttf_src);
    if(hb_face == NULL) return NULL;

    char * path = NULL;
    if(ttf_src->path) {
        path = lv_strdup(ttf_src->path);
        if(path == NULL) {
            hb_face_destroy(hb_face);
            return NULL;
        }
    }

    face = lv_ll_ins_head(faces);
    if(face == NULL) {
        lv_free(path);
        hb_face_destroy(hb_face);
        return NULL;
    }

    face->path = path;
    face->data = ttf_src->path ? NULL : ttf_src->data;
    face->face_index = ttf_src->face_index;
    face->ref_cnt = 1;
    face->is_os_path = ttf_src->is_os_path;
    face->hb_face = hb_face;
    return face;
}

void lv_typesetting_engine_hb_face_release(lv_hb_face_t * face)
{
    LV_ASSERT(face != NULL);
    LV_ASSERT(face->ref_cnt > 0);

    face->ref_cnt--;
    if(face->ref_cnt > 0) return;

    hb_face_destroy(face->hb_face);
    lv_free(face->path);
    lv_ll_remove(&lv_typesetting_engine_hb_get_state()->faces, face);
    lv_free(face);
}

hb_face_t * lv_typesetting_engine_hb_face_get(const lv_hb_face_t * face)
{
    LV_ASSERT(face != NULL);
    return face->hb_face;
}

hb_font_funcs_t * lv_typesetting_engine_hb_character_funcs_create(void)
{
    hb_font_funcs_t * funcs = hb_font_funcs_create();
    hb_font_funcs_set_nominal_glyph_func(funcs, get_nominal_glyph_cb, NULL, NULL);
    hb_font_funcs_set_glyph_h_advance_func(funcs, get_h_advance_cb, NULL, NULL);
    hb_font_funcs_make_immutable(funcs);
    return funcs;
}

hb_font_t * lv_typesetting_engine_hb_get_font(const lv_font_t * font)
{
    LV_ASSERT(font != NULL);

    if(font->typeset_data) return ((lv_hb_ttf_font_t *)font->typeset_data)->hb_font;

    character_font_t * character_font = find_character_font(font);
    if(character_font == NULL) {
        struct _lv_typesetting_harfbuzz_t * state = lv_typesetting_engine_hb_get_state();
        character_font = lv_ll_ins_head(&state->character_fonts);
        if(character_font == NULL) return NULL;

        /*The empty face of HarfBuzz can't be used for shaping, so create a face without tables.
         *It can't be shared, because it caches which Arabic characters are in the font.*/
        hb_face_t * hb_face = hb_face_builder_create();
        character_font->hb_font = hb_font_create(hb_face);
        hb_face_destroy(hb_face);
        character_font->dsc = font->dsc;
        character_font->get_character_glyph = font->get_character_glyph;
        const int scale = (int)lv_font_get_line_height_internal(font) * (1 << LV_HB_SCALE_SHIFT);
        hb_font_set_scale(character_font->hb_font, scale, scale);
        hb_font_set_funcs(character_font->hb_font, state->character_funcs, character_font, NULL);
    }

    character_font->font = font;
    return character_font->hb_font;
}

void lv_typesetting_engine_hb_character_font_remove(const lv_font_t * font)
{
    LV_ASSERT(font != NULL);

    character_font_t * character_font = find_character_font(font);
    if(character_font == NULL) return;

    hb_font_destroy(character_font->hb_font);
    lv_ll_remove(&lv_typesetting_engine_hb_get_state()->character_fonts, character_font);
    lv_free(character_font);
}

void lv_typesetting_engine_hb_character_font_remove_all(void)
{
    lv_ll_t * character_fonts = &lv_typesetting_engine_hb_get_state()->character_fonts;
    character_font_t * character_font;
    LV_LL_READ(character_fonts, character_font) hb_font_destroy(character_font->hb_font);
    lv_ll_clear(character_fonts);
}

/**********************
 *   STATIC FUNCTIONS
 **********************/

static hb_face_t * create_face(const lv_font_ttf_src_t * ttf_src)
{
    hb_face_t * hb_face = NULL;
    if(ttf_src->path && !ttf_src->is_os_path) {
        ttf_file_t * file = ttf_file_open(ttf_src->path, ttf_src->face_index);
        if(file == NULL) return NULL;
        hb_face = hb_face_create_for_tables(ttf_file_load_table, file, ttf_file_close);
    }
    else {
        hb_blob_t * blob;
        if(ttf_src->path) blob = hb_blob_create_from_file_or_fail(ttf_src->path);
        else blob = hb_blob_create_or_fail(ttf_src->data, (unsigned int)ttf_src->data_size, HB_MEMORY_MODE_READONLY, NULL,
                                               NULL);
        if(blob == NULL) return NULL;
        hb_face = hb_face_create(blob, ttf_src->face_index);
        hb_blob_destroy(blob);
    }

    /*HarfBuzz doesn't tell if the file is not a font, but then there are no glyphs*/
    if(hb_face_get_glyph_count(hb_face) == 0) {
        hb_face_destroy(hb_face);
        return NULL;
    }

    hb_face_make_immutable(hb_face);
    return hb_face;
}

static ttf_file_t * ttf_file_open(const char * path, uint32_t face_index)
{
    lv_fs_file_t file;
    if(lv_fs_open(&file, path, LV_FS_MODE_RD) != LV_FS_RES_OK) return NULL;

    ttf_file_t * ttf = lv_zalloc(sizeof(ttf_file_t));
    if(ttf == NULL) goto failed;

    ttf->path = lv_strdup(path);
    if(ttf->path == NULL) goto failed;
    if(lv_fs_get_size(&file, &ttf->file_size) != LV_FS_RES_OK) goto failed;

    uint8_t header[TTF_HEADER_SIZE];
    uint32_t header_pos = 0;
    if(!read_at(&file, 0, header, sizeof(header))) goto failed;

    /*There can be more fonts in a file. In this case it starts with the positions of the fonts.*/
    if(get_u32(header) == HB_TAG('t', 't', 'c', 'f')) {
        if(face_index >= get_u32(&header[8])) goto failed;
        uint8_t pos_buf[4];
        if(!read_at(&file, TTF_HEADER_SIZE + face_index * 4, pos_buf, sizeof(pos_buf))) goto failed;
        header_pos = get_u32(pos_buf);
        if(!read_at(&file, header_pos, header, sizeof(header))) goto failed;
    }

    ttf->record_cnt = ((uint32_t)header[4] << 8) | header[5];
    if(ttf->record_cnt == 0) goto failed;

    const uint32_t records_size = ttf->record_cnt * TTF_TABLE_RECORD_SIZE;
    if(records_size > ttf->file_size) goto failed;
    ttf->records = lv_malloc(records_size);
    if(ttf->records == NULL) goto failed;
    if(!read_at(&file, header_pos + TTF_HEADER_SIZE, ttf->records, records_size)) goto failed;

    lv_fs_close(&file);
    return ttf;

failed:
    lv_fs_close(&file);
    ttf_file_close(ttf);
    return NULL;
}

static void ttf_file_close(void * user_data)
{
    ttf_file_t * ttf = user_data;
    if(ttf == NULL) return;
    lv_free(ttf->records);
    lv_free(ttf->path);
    lv_free(ttf);
}

static hb_blob_t * ttf_file_load_table(hb_face_t * face, hb_tag_t tag, void * user_data)
{
    LV_UNUSED(face);
    const ttf_file_t * ttf = user_data;

    const uint8_t * record = NULL;
    uint32_t i;
    for(i = 0; i < ttf->record_cnt; i++) {
        if(get_u32(&ttf->records[i * TTF_TABLE_RECORD_SIZE]) == tag) {
            record = &ttf->records[i * TTF_TABLE_RECORD_SIZE];
            break;
        }
    }
    if(record == NULL) return NULL;

    const uint32_t pos = get_u32(&record[8]);
    const uint32_t size = get_u32(&record[12]);
    if(size == 0 || pos > ttf->file_size || size > ttf->file_size - pos) return NULL;

    lv_fs_file_t file;
    if(lv_fs_open(&file, ttf->path, LV_FS_MODE_RD) != LV_FS_RES_OK) {
        LV_LOG_WARN("Couldn't open '%s'", ttf->path);
        return NULL;
    }

    void * table = lv_malloc(size);
    bool success = table && read_at(&file, pos, table, size);
    lv_fs_close(&file);
    if(!success) {
        LV_LOG_WARN("Couldn't load a table of '%s'", ttf->path);
        lv_free(table);
        return NULL;
    }

    return hb_blob_create(table, size, HB_MEMORY_MODE_READONLY, table, free_table);
}

static bool read_at(lv_fs_file_t * file, uint32_t pos, void * buf, uint32_t size)
{
    uint32_t read_size = 0;
    if(lv_fs_seek(file, pos, LV_FS_SEEK_SET) != LV_FS_RES_OK) return false;
    return lv_fs_read(file, buf, size, &read_size) == LV_FS_RES_OK && read_size == size;
}

static uint32_t get_u32(const uint8_t * buf)
{
    return ((uint32_t)buf[0] << 24) | ((uint32_t)buf[1] << 16) | ((uint32_t)buf[2] << 8) | buf[3];
}

static void free_table(void * user_data)
{
    lv_free(user_data);
}

static character_font_t * find_character_font(const lv_font_t * font)
{
    character_font_t * character_font;
    LV_LL_READ(&lv_typesetting_engine_hb_get_state()->character_fonts, character_font) {
        if(character_font->dsc == font->dsc && character_font->get_character_glyph == font->get_character_glyph) {
            return character_font;
        }
    }
    return NULL;
}

static hb_bool_t get_nominal_glyph_cb(hb_font_t * hb_font, void * font_data, hb_codepoint_t character,
                                      hb_codepoint_t * glyph, void * user_data)
{
    LV_UNUSED(hb_font);
    LV_UNUSED(user_data);
    const lv_font_t * font = ((character_font_t *)font_data)->font;

    lv_font_character_glyph_t out;
    lv_memzero(&out, sizeof(out));
    if(!font->get_character_glyph(font, &out, character, 0) || out.is_placeholder) return false;

    *glyph = character;
    return true;
}

static hb_position_t get_h_advance_cb(hb_font_t * hb_font, void * font_data, hb_codepoint_t glyph, void * user_data)
{
    LV_UNUSED(hb_font);
    LV_UNUSED(user_data);
    const lv_font_t * font = ((character_font_t *)font_data)->font;

    lv_font_character_glyph_t out;
    lv_memzero(&out, sizeof(out));
    if(!font->get_character_glyph(font, &out, glyph, 0)) return 0;
    return (hb_position_t)out.adv_w * (1 << LV_HB_SCALE_SHIFT);
}

#endif /*LV_USE_TYPESETTING == LV_TYPESETTING_HARFBUZZ*/
