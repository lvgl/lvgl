/**
 * @file lv_binfont_loader.c
 *
 */

/*********************
 *      INCLUDES
 *********************/

#include "../../lvgl_public.h"
#include "../fmt_txt/lv_font_fmt_txt_private.h"

/**********************
 *      TYPEDEFS
 **********************/

/* A single reader implementation to allow reading from:
 * 1. A buffer in memory (!r->has_file)
 * 2. A mapped file (r->mapped)
 * 3. A file (r->has_file)
 */
typedef struct {
    lv_fs_file_t file;      /**< Open file, if `has_file`*/
    const uint8_t * base;   /**< The file's content in memory (mapping or buffer), NULL: read `file`*/
    uint32_t size;          /**< Size of the content in bytes*/
    uint32_t pos;           /**< Read position*/
    bool has_file;
    bool mapped;            /**< `base` is a mapping of `file`*/
} font_reader_t;

typedef struct {
    font_reader_t * reader;
    int8_t bit_pos;
    uint8_t byte_value;
} bit_iterator_t;

typedef struct font_header_bin {
    uint32_t version;
    uint16_t tables_count;
    uint16_t font_size;
    uint16_t ascent;
    int16_t descent;
    uint16_t typo_ascent;
    int16_t typo_descent;
    uint16_t typo_line_gap;
    int16_t min_y;
    int16_t max_y;
    uint16_t default_advance_width;
    uint16_t kerning_scale;
    uint8_t index_to_loc_format;
    uint8_t glyph_id_format;
    uint8_t advance_width_format;
    uint8_t bits_per_pixel;
    uint8_t xy_bits;
    uint8_t wh_bits;
    uint8_t advance_width_bits;
    uint8_t compression_id;
    uint8_t subpixels_mode;
    uint8_t padding;
    int16_t underline_position;
    uint16_t underline_thickness;
} font_header_bin_t;

typedef struct {
    lv_font_fmt_txt_glyph_loader_t base;    /**< Must be the first member*/
    font_reader_t reader;
    uint8_t * bitmap_buf;                   /**< Scratch buffer, fits the largest glyph of the font*/
    uint32_t * glyph_offset_table;          /**< `loca_count` offsets, relative to `glyph_start`*/
    uint32_t loca_count;                    /**< Number of glyphs*/
    uint32_t glyph_start;                   /**< Position of the glyph table in the file*/
    uint32_t glyph_length;                  /**< Length of the glyph table in bytes*/
    uint32_t glyph_nbits;                   /**< Bits of the glyph header preceding the bitmap*/
    uint32_t bitmap_buf_size;               /**< Size of `bitmap_buf` in bytes*/
} lv_binfont_glyph_loader_t;

typedef struct cmap_table_bin {
    uint32_t data_offset;
    uint32_t range_start;
    uint16_t range_length;
    uint16_t glyph_id_start;
    uint16_t data_entries_count;
    uint8_t format_type;
    uint8_t padding;
} cmap_table_bin_t;

/**********************
 *  STATIC PROTOTYPES
 **********************/

static bool reader_open_path(font_reader_t * r, const char * path);
static void reader_open_buffer(font_reader_t * r, const void * buf, uint32_t size);
static void reader_close(font_reader_t * r);
static bool reader_read(font_reader_t * r, void * buf, uint32_t n);
static bool reader_seek(font_reader_t * r, uint32_t pos);
static uint32_t reader_size(const font_reader_t * r);
static const uint8_t * reader_peek(font_reader_t * r, uint32_t n);

static bit_iterator_t init_bit_iterator(font_reader_t * reader);
static bool load_font(font_reader_t * reader, lv_font_t * font, bool dynamic_glyph_load);
static int32_t load_kern(font_reader_t * reader, lv_font_fmt_txt_dsc_t * font_dsc, uint8_t format, uint32_t start,
                         uint32_t loca_count);

static int read_bits_signed(bit_iterator_t * it, unsigned int n_bits, lv_fs_res_t * res);
static unsigned int read_bits(bit_iterator_t * it, unsigned int n_bits, lv_fs_res_t * res);

static bool read_glyph_bitmap(font_reader_t * reader, uint32_t pos, uint32_t nbits, uint8_t * buf, uint32_t buf_size);
static const uint8_t * load_glyph_bitmap_cb(lv_font_fmt_txt_glyph_loader_t * loader, uint32_t gid);
static lv_binfont_glyph_loader_t * glyph_loader_create(font_reader_t * reader,
                                                       uint32_t * glyph_offset_table,
                                                       uint32_t loca_count, uint32_t glyph_start, uint32_t glyph_length,
                                                       uint32_t glyph_nbits, uint32_t max_bmp_size);
static void glyph_loader_delete(lv_binfont_glyph_loader_t * loader);

static lv_font_t * binfont_font_create_cb(const lv_font_info_t * info, const void * src);
static void binfont_font_delete_cb(lv_font_t * font);
static void * binfont_font_dup_src_cb(const void * src);
static void binfont_font_free_src_cb(void * src);

/**********************
 *      MACROS
 **********************/

/**********************
 *  GLOBAL VARIABLES
 **********************/

const lv_font_class_t lv_binfont_font_class = {
    .create_cb = binfont_font_create_cb,
    .delete_cb = binfont_font_delete_cb,
    .dup_src_cb = binfont_font_dup_src_cb,
    .free_src_cb = binfont_font_free_src_cb,
};

/**********************
 *   GLOBAL FUNCTIONS
 **********************/

lv_font_t * lv_binfont_create(const char * path)
{
    LV_CHECK_ARG(path != NULL, return NULL);

    const lv_binfont_dsc_t dsc = {
        .path = path,
    };

    return lv_binfont_create_ex(&dsc);
}

lv_font_t * lv_binfont_create_ex(const lv_binfont_dsc_t * dsc)
{
    LV_CHECK_ARG(dsc != NULL, return NULL);
    LV_CHECK_ARG(dsc->path != NULL || dsc->buffer != NULL, return NULL);

    const char * path = dsc->path;
    font_reader_t reader;
    if(path) {
        if(!reader_open_path(&reader, dsc->path)) {
            return NULL;
        }
    }
    else {
        reader_open_buffer(&reader, dsc->buffer, dsc->buffer_size);
    }

    lv_font_t * font = lv_zalloc(sizeof(*font));
    LV_ASSERT_MALLOC(font);
    if(!font) {
        LV_LOG_ERROR("Failed to allocate memory for font");
        reader_close(&reader);
        return NULL;
    }


    bool loaded = load_font(&reader, font, dsc->dynamic_glyph_load);

    const lv_font_fmt_txt_dsc_t * font_dsc = font->dsc;
    bool file_owned_by_loader = font_dsc != NULL && font_dsc->are_glyphs_dynamic_loaded;

    if(!loaded) {
        LV_LOG_WARN("Error loading font file: %s", path ? path : "buffer");
        lv_binfont_destroy(font);
        if(!file_owned_by_loader) {
            reader_close(&reader);
        }
        return NULL;
    }

    if(!file_owned_by_loader) {
        reader_close(&reader);
    }

    return font;
}

lv_font_t * lv_binfont_create_from_buffer(void * buffer, uint32_t size)
{
    LV_CHECK_ARG(buffer != NULL, return NULL);

    const lv_binfont_dsc_t dsc = {
        .buffer = buffer,
        .buffer_size = size,
    };

    return lv_binfont_create_ex(&dsc);
}

void lv_binfont_destroy(lv_font_t * font)
{
    if(font == NULL) return;

    const lv_font_fmt_txt_dsc_t * dsc = font->dsc;
    if(dsc == NULL) return;

    if(dsc->kern_classes == 0) {
        const lv_font_fmt_txt_kern_pair_t * kern_dsc = dsc->kern_dsc;
        if(NULL != kern_dsc) {
            lv_free((void *)kern_dsc->glyph_ids);
            lv_free((void *)kern_dsc->values);
            lv_free((void *)kern_dsc);
        }
    }
    else {
        const lv_font_fmt_txt_kern_classes_t * kern_dsc = dsc->kern_dsc;
        if(NULL != kern_dsc) {
            lv_free((void *)kern_dsc->class_pair_values);
            lv_free((void *)kern_dsc->left_class_mapping);
            lv_free((void *)kern_dsc->right_class_mapping);
            lv_free((void *)kern_dsc);
        }
    }

    const lv_font_fmt_txt_cmap_t * cmaps = dsc->cmaps;
    if(NULL != cmaps) {
        for(int i = 0; i < dsc->cmap_num; ++i) {
            lv_free((void *)cmaps[i].glyph_id_ofs_list);
            lv_free((void *)cmaps[i].unicode_list);
        }
        lv_free((void *)cmaps);
    }

    if(dsc->are_glyphs_dynamic_loaded) {
        glyph_loader_delete((lv_binfont_glyph_loader_t *)dsc->glyph_bitmap);
    }
    else {
        lv_free((void *)dsc->glyph_bitmap);
    }

    lv_free((void *)dsc->glyph_dsc);
    lv_free((void *)dsc);
    lv_free(font);
}

/**********************
 *   STATIC FUNCTIONS
 **********************/

static bit_iterator_t init_bit_iterator(font_reader_t * reader)
{
    LV_ASSERT(reader != NULL);
    bit_iterator_t it;
    it.reader = reader;
    it.bit_pos = -1;
    it.byte_value = 0;
    return it;
}

/*Reads `n_bits` bits as an unsigned value. The width comes from the file and can be
 *larger than the result type; such bits are consumed to keep the stream aligned but are
 *not shifted into the result.*/
static unsigned int read_bits(bit_iterator_t * it, unsigned int n_bits, lv_fs_res_t * res)
{
    LV_ASSERT(it != NULL);
    LV_ASSERT(res != NULL);

    unsigned int value = 0;
    while(n_bits--) {
        it->byte_value = it->byte_value << 1;
        it->bit_pos--;

        if(it->bit_pos < 0) {
            it->bit_pos = 7;
            const uint8_t * p = reader_peek(it->reader, 1);
            if(p) {
                it->byte_value = *p;
            }
            else if(!reader_read(it->reader, &it->byte_value, 1)) {
                *res = LV_FS_RES_INV_PARAM;
                return 0;
            }
            *res = LV_FS_RES_OK;
        }
        /*A width above 31 cannot fit the result; it is only used to skip a whole glyph
         *header, so the bits are consumed without being shifted in.*/
        if(n_bits < 32) {
            int8_t bit = (it->byte_value & 0x80) ? 1 : 0;
            value |= ((unsigned int)bit << n_bits);
        }
    }
    *res = LV_FS_RES_OK;
    return value;
}

/*Reads `n_bits` bits and sign extends the result. Only a width that fits in the result
 *type is sign extended.*/
static int read_bits_signed(bit_iterator_t * it, unsigned int n_bits, lv_fs_res_t * res)
{
    LV_ASSERT(it != NULL);
    LV_ASSERT(res != NULL);

    unsigned int value = read_bits(it, n_bits, res);
    if(*res != LV_FS_RES_OK) {
        return 0;
    }

    if(n_bits > 0 && n_bits < 32 && (value & ((unsigned int)1 << (n_bits - 1)))) {
        value |= ~0u << n_bits;
    }
    return value;
}

static int read_label(font_reader_t * reader, int start, const char * label)
{
    LV_ASSERT(reader != NULL);
    LV_ASSERT(label != NULL);
    reader_seek(reader, start);

    uint32_t length;
    char buf[4];

    if(!reader_read(reader, &length, 4)
       || !reader_read(reader, buf, 4)
       || lv_memcmp(label, buf, 4) != 0) {
        LV_LOG_WARN("Error reading '%s' label.", label);
        return -1;
    }

    return length;
}

/*Check that a section declared by the font fits in the file. The lengths are read
 *straight from the file, so they must not be trusted on their own.*/
static bool section_fits_in_file(font_reader_t * reader, uint32_t start, uint32_t length)
{
    LV_ASSERT(reader != NULL);

    uint32_t file_size = reader_size(reader);
    return (uint64_t)start + (uint64_t)length <= (uint64_t)file_size;
}

/*Validate a subtable before its data is read: the data has to stay inside the cmap
 *section and a 'format 0 full' subtable has to cover its whole range.*/
static bool validate_cmap_table(uint32_t cmaps_length, const cmap_table_bin_t * cmap_table)
{
    LV_ASSERT(cmap_table != NULL);

    uint32_t data_offset = cmap_table->data_offset;
    uint16_t data_entries = cmap_table->data_entries_count;
    uint32_t data_size;

    switch(cmap_table->format_type) {
        case LV_FONT_FMT_TXT_CMAP_FORMAT0_TINY:
            data_size = 0;
            break;
        case LV_FONT_FMT_TXT_CMAP_FORMAT0_FULL:
            data_size = sizeof(uint8_t) * data_entries;
            break;
        case LV_FONT_FMT_TXT_CMAP_SPARSE_TINY:
            data_size = sizeof(uint16_t) * data_entries;
            break;
        case LV_FONT_FMT_TXT_CMAP_SPARSE_FULL:
            /*The unicode list and the glyph id list are both stored*/
            data_size = 2U * sizeof(uint16_t) * data_entries;
            break;
        default:
            LV_LOG_WARN("Unknown cmaps format type %d.", cmap_table->format_type);
            return false;
    }

    /*The subtable data has to stay inside the cmap section.*/
    if((uint64_t)data_offset + (uint64_t)data_size > (uint64_t)cmaps_length) {
        LV_LOG_WARN("Cmap subtable is outside the cmap section.");
        return false;
    }

    /*A 'format 0 full' subtable is indexed by the whole range, so it needs at least one
     *entry for every character of the range.*/
    if(cmap_table->format_type == LV_FONT_FMT_TXT_CMAP_FORMAT0_FULL &&
       data_entries < cmap_table->range_length) {
        LV_LOG_WARN("Cmap subtable has fewer entries than its range.");
        return false;
    }

    return true;
}

static bool load_cmaps_tables(font_reader_t * reader, lv_font_fmt_txt_dsc_t * font_dsc,
                              uint32_t cmaps_start, uint32_t cmaps_length, cmap_table_bin_t * cmap_table)
{
    LV_ASSERT(reader != NULL);
    LV_ASSERT(font_dsc != NULL);
    LV_ASSERT(cmap_table != NULL);
    if(!reader_read(reader, cmap_table, font_dsc->cmap_num * sizeof(cmap_table_bin_t))) {
        return false;
    }

    for(unsigned int i = 0; i < font_dsc->cmap_num; ++i) {
        if(!validate_cmap_table(cmaps_length, &cmap_table[i])) {
            return false;
        }
    }

    for(unsigned int i = 0; i < font_dsc->cmap_num; ++i) {
        if(!reader_seek(reader, cmaps_start + cmap_table[i].data_offset)) {
            return false;
        }

        lv_font_fmt_txt_cmap_t * cmap = (lv_font_fmt_txt_cmap_t *) & (font_dsc->cmaps[i]);

        cmap->range_start = cmap_table[i].range_start;
        cmap->range_length = cmap_table[i].range_length;
        cmap->glyph_id_start = cmap_table[i].glyph_id_start;
        cmap->type = cmap_table[i].format_type;

        switch(cmap_table[i].format_type) {
            case LV_FONT_FMT_TXT_CMAP_FORMAT0_FULL: {
                    uint32_t ids_size = (uint32_t)(sizeof(uint8_t) * cmap_table[i].data_entries_count);
                    uint8_t * glyph_id_ofs_list = lv_malloc(ids_size);
                    LV_ASSERT_MALLOC(glyph_id_ofs_list);
                    if(!glyph_id_ofs_list) {
                        return false;
                    }

                    cmap->glyph_id_ofs_list = glyph_id_ofs_list;

                    if(!reader_read(reader, glyph_id_ofs_list, ids_size)) {
                        return false;
                    }

                    cmap->list_length = cmap->range_length;
                    break;
                }
            case LV_FONT_FMT_TXT_CMAP_FORMAT0_TINY:
                break;
            case LV_FONT_FMT_TXT_CMAP_SPARSE_FULL:
            case LV_FONT_FMT_TXT_CMAP_SPARSE_TINY: {
                    uint32_t list_size = sizeof(uint16_t) * cmap_table[i].data_entries_count;
                    uint16_t * unicode_list = (uint16_t *)lv_malloc(list_size);
                    LV_ASSERT_MALLOC(unicode_list);
                    if(!unicode_list) {
                        return false;
                    }

                    cmap->unicode_list = unicode_list;
                    cmap->list_length = cmap_table[i].data_entries_count;

                    if(!reader_read(reader, unicode_list, list_size)) {
                        return false;
                    }

                    if(cmap_table[i].format_type == LV_FONT_FMT_TXT_CMAP_SPARSE_FULL) {
                        uint16_t * buf = lv_malloc(sizeof(*buf) * cmap->list_length);
                        LV_ASSERT_MALLOC(buf);
                        if(!buf) {
                            return false;
                        }

                        cmap->glyph_id_ofs_list = buf;

                        if(!reader_read(reader, buf, sizeof(uint16_t) * cmap->list_length)) {
                            return false;
                        }
                    }
                    break;
                }
            default:
                LV_LOG_WARN("Unknown cmaps format type %d.", cmap_table[i].format_type);
                return false;
        }
    }
    return true;
}

static int32_t load_cmaps(font_reader_t * reader, lv_font_fmt_txt_dsc_t * font_dsc, uint32_t cmaps_start)
{
    LV_ASSERT(reader != NULL);
    LV_ASSERT(font_dsc != NULL);
    int32_t cmaps_length = read_label(reader, cmaps_start, "cmap");
    if(cmaps_length < 0) {
        return -1;
    }

    /*The length comes straight from the file, so it has to be checked before it is used
     *to size anything.*/
    if(!section_fits_in_file(reader, cmaps_start, (uint32_t)cmaps_length)) {
        LV_LOG_WARN("Cmap table is outside the file.");
        return -1;
    }

    /*The section is: 4 byte length + 4 byte label + 4 byte subtable count + the records.*/
    const uint32_t cmaps_header_size = 3U * sizeof(uint32_t);
    if((uint32_t)cmaps_length < cmaps_header_size) {
        LV_LOG_WARN("Invalid cmap section length %" LV_PRIu32 ".", (uint32_t)cmaps_length);
        return -1;
    }
    uint32_t cmaps_payload = (uint32_t)cmaps_length - cmaps_header_size;

    uint32_t cmaps_subtables_count;
    if(!reader_read(reader, &cmaps_subtables_count, sizeof(uint32_t))) {
        return -1;
    }

    /*The count is kept in a `uint16_t` field, larger values would silently drop subtables.*/
    if(cmaps_subtables_count > UINT16_MAX) {
        LV_LOG_WARN("Invalid cmap subtable count %" LV_PRIu32 ".", cmaps_subtables_count);
        return -1;
    }

    /*Both allocations multiply the count by a `sizeof`, which can wrap where `size_t` is
     *16 bits, so the count is bounded to what those products can hold.*/
#if SIZE_MAX <= UINT16_MAX
    if(cmaps_subtables_count > (uint32_t)(SIZE_MAX / sizeof(lv_font_fmt_txt_cmap_t)) ||
       cmaps_subtables_count > (uint32_t)(SIZE_MAX / sizeof(cmap_table_bin_t))) {
        LV_LOG_WARN("Cmap subtable count %" LV_PRIu32 " is too large.", cmaps_subtables_count);
        return -1;
    }
#endif

    /*The subtable records have to fit in the section.*/
    if(cmaps_subtables_count > cmaps_payload / sizeof(cmap_table_bin_t)) {
        LV_LOG_WARN("Invalid cmap subtable count %" LV_PRIu32 ".", cmaps_subtables_count);
        return -1;
    }

    lv_font_fmt_txt_cmap_t * cmaps = lv_zalloc(cmaps_subtables_count * sizeof(*cmaps));
    LV_ASSERT_MALLOC(cmaps);
    if(!cmaps) {
        return -1;
    }

    cmap_table_bin_t * cmaps_tables = lv_malloc(cmaps_subtables_count * sizeof(*cmaps_tables));
    LV_ASSERT_MALLOC(cmaps_tables);
    if(!cmaps_tables) {
        lv_free(cmaps);
        return -1;
    }

    font_dsc->cmaps = cmaps;
    font_dsc->cmap_num = (uint16_t)cmaps_subtables_count;
    bool success = load_cmaps_tables(reader, font_dsc, cmaps_start, (uint32_t)cmaps_length, cmaps_tables);

    lv_free(cmaps_tables);

    return success ? cmaps_length : -1;
}

static bool read_glyph_bitmap(font_reader_t * reader, uint32_t pos, uint32_t nbits, uint8_t * buf, uint32_t buf_size)
{
    LV_ASSERT(reader != NULL);
    LV_ASSERT(buf != NULL);
    LV_ASSERT(buf_size > 0);


    if(!reader_seek(reader, pos)) return false;

    lv_fs_res_t res = LV_FS_RES_OK;
    bit_iterator_t bit_it = init_bit_iterator(reader);

    /*Skip the glyph header*/
    read_bits(&bit_it, nbits, &res);
    if(res != LV_FS_RES_OK) return false;

    if(nbits % 8 == 0) {  /*Fast path: the bitmap is byte aligned in the file*/
        return reader_read(reader, buf, buf_size);
    }

    for(uint32_t k = 0; k < buf_size - 1; ++k) {
        buf[k] = read_bits(&bit_it, 8, &res);
        if(res != LV_FS_RES_OK) return false;
    }

    buf[buf_size - 1] = read_bits(&bit_it, 8 - nbits % 8, &res);
    if(res != LV_FS_RES_OK) return false;

    /*The last fragment should be on the MSB but read_bits() will place it to the LSB*/
    buf[buf_size - 1] = buf[buf_size - 1] << (nbits % 8);

    return true;
}

static const uint8_t * load_glyph_bitmap_cb(lv_font_fmt_txt_glyph_loader_t * base, uint32_t gid)
{
    LV_ASSERT(base != NULL);
    lv_binfont_glyph_loader_t * loader = (lv_binfont_glyph_loader_t *)base;

    if(gid >= loader->loca_count) {
        LV_LOG_WARN("Invalid glyph index: %" LV_PRIu32 " >= %" LV_PRIu32, gid, loader->loca_count);
        return NULL;
    }

    uint32_t offset = loader->glyph_offset_table[gid];
    uint32_t next_offset = gid < loader->loca_count - 1 ? loader->glyph_offset_table[gid + 1] : loader->glyph_length;
    uint32_t header_size = loader->glyph_nbits / 8;

    if(next_offset < offset + header_size) {
        LV_LOG_WARN("Invalid glyph offsets for glyph %" LV_PRIu32, gid);
        return NULL;
    }

    uint32_t bmp_size = next_offset - offset - header_size;
    if(bmp_size == 0 || bmp_size > loader->bitmap_buf_size) {
        LV_LOG_WARN("Invalid bitmap size for glyph %" LV_PRIu32, gid);
        return NULL;
    }

    if(!read_glyph_bitmap(&loader->reader, loader->glyph_start + offset, loader->glyph_nbits,
                          loader->bitmap_buf, bmp_size)) {
        return NULL;
    }

    return loader->bitmap_buf;
}

static void glyph_loader_delete(lv_binfont_glyph_loader_t * loader)
{
    if(loader == NULL) return;

    reader_close(&loader->reader);
    lv_mutex_delete(&loader->base.lock);
    lv_free(loader->bitmap_buf);
    loader->bitmap_buf = NULL;
    lv_free(loader->glyph_offset_table);
    loader->glyph_offset_table = NULL;
    lv_free(loader);
}

static lv_binfont_glyph_loader_t * glyph_loader_create(font_reader_t * reader,
                                                       uint32_t * glyph_offset_table,
                                                       uint32_t loca_count, uint32_t glyph_start, uint32_t glyph_length,
                                                       uint32_t glyph_nbits, uint32_t max_bmp_size)
{
    LV_ASSERT(reader != NULL);
    LV_ASSERT(glyph_offset_table != NULL);

    lv_binfont_glyph_loader_t * loader = lv_malloc_zeroed(sizeof(lv_binfont_glyph_loader_t));
    LV_ASSERT_MALLOC(loader);
    if(loader == NULL) {
        LV_LOG_ERROR("Failed to allocate memory for dynamic glyph loader");
        return NULL;
    }

    loader->bitmap_buf = lv_malloc(LV_MAX(max_bmp_size, 1));
    LV_ASSERT_MALLOC(loader->bitmap_buf);
    if(loader->bitmap_buf == NULL) {
        LV_LOG_ERROR("Failed to allocate memory for scratch glyph buffer");
        lv_free(loader);
        return NULL;
    }

    if(lv_mutex_init(&loader->base.lock) != LV_RESULT_OK) {
        LV_LOG_WARN("Couldn't create the mutex of the glyph loader");
        lv_free(loader->bitmap_buf);
        lv_free(loader);
        return NULL;
    }

    loader->base.get_glyph_bitmap_cb = load_glyph_bitmap_cb;
    loader->reader = *reader;
    loader->glyph_offset_table = glyph_offset_table;
    loader->loca_count = loca_count;
    loader->glyph_start = glyph_start;
    loader->glyph_length = glyph_length;
    loader->glyph_nbits = glyph_nbits;
    loader->bitmap_buf_size = max_bmp_size;
    return loader;
}

/*Verifies that every glyph id the cmaps can produce is within the glyph descriptor array.*/
static bool cmaps_validate_glyph_ids(const lv_font_fmt_txt_dsc_t * dsc, uint32_t glyph_count)
{
    uint16_t i;

    for(i = 0; i < dsc->cmap_num; i++) {
        const lv_font_fmt_txt_cmap_t * cmap = &dsc->cmaps[i];
        uint32_t max_id;

        switch(cmap->type) {
            case LV_FONT_FMT_TXT_CMAP_FORMAT0_TINY:
                if(cmap->range_length == 0) continue;
                max_id = (uint32_t)cmap->glyph_id_start + cmap->range_length - 1;
                break;
            case LV_FONT_FMT_TXT_CMAP_FORMAT0_FULL: {
                    const uint8_t * ofs = cmap->glyph_id_ofs_list;
                    uint32_t j, max_ofs = 0;
                    if(cmap->range_length == 0) continue;
                    for(j = 0; j < cmap->range_length; j++) {
                        max_ofs = LV_MAX(max_ofs, ofs[j]);
                    }
                    max_id = (uint32_t)cmap->glyph_id_start + max_ofs;
                    break;
                }
            case LV_FONT_FMT_TXT_CMAP_SPARSE_TINY:
                if(cmap->list_length == 0) continue;
                max_id = (uint32_t)cmap->glyph_id_start + cmap->list_length - 1;
                break;
            case LV_FONT_FMT_TXT_CMAP_SPARSE_FULL: {
                    const uint16_t * ofs = cmap->glyph_id_ofs_list;
                    uint32_t j, max_ofs = 0;
                    if(cmap->list_length == 0) continue;
                    for(j = 0; j < cmap->list_length; j++) {
                        max_ofs = LV_MAX(max_ofs, ofs[j]);
                    }
                    max_id = (uint32_t)cmap->glyph_id_start + max_ofs;
                    break;
                }
            default:
                return false;
        }

        if(max_id >= glyph_count) {
            LV_LOG_WARN("cmap %u: glyph id %" LV_PRIu32 " is out of range (%" LV_PRIu32 " glyphs)",
                        i, max_id, glyph_count);
            return false;
        }
    }

    return true;
}

/**
 * Read the glyph table of the font.
 * @param dynamic_glyph_load    if `true` only the glyph descriptors are read and the bitmaps are
 *                              left in the file. `max_bmp_size` then receives the size of the
 *                              largest glyph bitmap, otherwise it's set to 0.
 * @return                      the length of the glyph table in bytes or -1 on error
 */
static int32_t load_glyph(font_reader_t * reader, lv_font_fmt_txt_dsc_t * font_dsc,
                          uint32_t start, uint32_t * glyph_offset_table, uint32_t loca_count, font_header_bin_t * header,
                          bool dynamic_glyph_load, uint32_t * max_bmp_size)
{
    LV_ASSERT(reader != NULL);
    LV_ASSERT(font_dsc != NULL);
    LV_ASSERT(glyph_offset_table != NULL);
    LV_ASSERT(header != NULL);
    LV_ASSERT(max_bmp_size != NULL);

    int32_t glyph_length = read_label(reader, start, "glyf");
    if(glyph_length < 0) {
        return -1;
    }

    /*The glyph table, and every offset in it, must stay inside the file.*/
    if(!section_fits_in_file(reader, start, (uint32_t)glyph_length)) {
        LV_LOG_WARN("Glyph table is outside the file");
        return -1;
    }

    /*The glyph header fields are read into a 32-bit value, so each width has to fit it:
     *`read_bits()` only skips a wider value, it cannot return it. The glyph descriptor
     *fields are narrower (for example `box_w` is 8 or 16 bits), so a width that does fit
     *here can still be truncated when it is stored.*/
    if(header->advance_width_bits > 32 || header->xy_bits > 32 || header->wh_bits > 32) {
        LV_LOG_WARN("Invalid glyph field width.");
        return -1;
    }
    /*The glyph descriptor array is allocated from `loca_count`. Where `size_t` is 32 bits
     *the multiplication can wrap, so the count is bounded to what the allocator can hold.*/
#if SIZE_MAX <= UINT32_MAX
    if(loca_count > (uint32_t)(SIZE_MAX / sizeof(lv_font_fmt_txt_glyph_dsc_t))) {
        LV_LOG_WARN("Glyph count %" LV_PRIu32 " is too large.", loca_count);
        return -1;
    }
#endif

    lv_font_fmt_txt_glyph_dsc_t * glyph_dsc = lv_zalloc(loca_count * sizeof(*glyph_dsc));
    LV_ASSERT_MALLOC(glyph_dsc);
    if(!glyph_dsc) {
        return -1;
    }

    font_dsc->glyph_dsc = glyph_dsc;

    int32_t nbits = header->advance_width_bits + 2 * header->xy_bits + 2 * header->wh_bits;
    int32_t cur_bmp_size = 0;
    *max_bmp_size = 0;

    for(unsigned int i = 0; i < loca_count; ++i) {
        lv_font_fmt_txt_glyph_dsc_t * gdsc = &glyph_dsc[i];

        if(!reader_seek(reader, start + glyph_offset_table[i])) {
            return -1;
        }

        lv_fs_res_t res = LV_FS_RES_OK;
        bit_iterator_t bit_it = init_bit_iterator(reader);

        if(header->advance_width_bits == 0) {
            gdsc->adv_w = header->default_advance_width;
        }
        else {
            gdsc->adv_w = read_bits(&bit_it, header->advance_width_bits, &res);
            if(res != LV_FS_RES_OK) {
                return -1;
            }
        }

        if(header->advance_width_format == 0) {
            gdsc->adv_w *= 16;
        }

        gdsc->ofs_x = read_bits_signed(&bit_it, header->xy_bits, &res);
        if(res != LV_FS_RES_OK) {
            return -1;
        }

        gdsc->ofs_y = read_bits_signed(&bit_it, header->xy_bits, &res);
        if(res != LV_FS_RES_OK) {
            return -1;
        }

        gdsc->box_w = read_bits(&bit_it, header->wh_bits, &res);
        if(res != LV_FS_RES_OK) {
            return -1;
        }

        gdsc->box_h = read_bits(&bit_it, header->wh_bits, &res);
        if(res != LV_FS_RES_OK) {
            return -1;
        }

        int next_offset = (i < loca_count - 1) ? glyph_offset_table[i + 1] : (uint32_t)glyph_length;
        if(glyph_offset_table[i] > (uint32_t)glyph_length || (uint32_t)next_offset > (uint32_t)glyph_length) {
            LV_LOG_WARN("Invalid glyph offset for glyph %u", i);
            return -1;
        }
        int bmp_size = next_offset - glyph_offset_table[i] - nbits / 8;

        if(i == 0) {
            gdsc->adv_w = 0;
            gdsc->box_w = 0;
            gdsc->box_h = 0;
            gdsc->ofs_x = 0;
            gdsc->ofs_y = 0;
        }

        gdsc->bitmap_index = cur_bmp_size;

        if(gdsc->box_w * gdsc->box_h == 0) continue;

        if(bmp_size <= 0) {
            LV_LOG_WARN("Invalid bitmap size of glyph %u", i);
            return -1;
        }

        /*A plain bitmap is read as box_w * box_h pixels, so it must fit its stored
         *data. Compressed bitmaps are bounded by their length at read time instead.*/
        if(font_dsc->bitmap_format == LV_FONT_FMT_TXT_PLAIN &&
           ((uint64_t)gdsc->box_w * gdsc->box_h * font_dsc->bpp + 7) / 8 > (uint64_t)bmp_size) {
            LV_LOG_WARN("Invalid bitmap size of glyph %u", i);
            return -1;
        }

        if(dynamic_glyph_load) {
            /* store the biggest bmp size so that we can allocate a buffer for it*/
            *max_bmp_size = LV_MAX(*max_bmp_size, (uint32_t)bmp_size);
        }
        else {
            cur_bmp_size += bmp_size;
        }
    }

    if(dynamic_glyph_load) {
        return glyph_length;
    }

    uint8_t * glyph_bmp = (uint8_t *)lv_malloc(LV_MAX(cur_bmp_size, 1));
    LV_ASSERT_MALLOC(glyph_bmp);
    if(!glyph_bmp) {
        return -1;
    }

    font_dsc->glyph_bitmap = glyph_bmp;
    font_dsc->glyph_bitmap_len = (uint32_t)cur_bmp_size;
    font_dsc->are_glyphs_dynamic_loaded = false;

    for(unsigned int i = 1; i < loca_count; ++i) {
        if(glyph_dsc[i].box_w * glyph_dsc[i].box_h == 0) {
            continue;
        }

        int next_offset = (i < loca_count - 1) ? glyph_offset_table[i + 1] : (uint32_t)glyph_length;
        int bmp_size = next_offset - glyph_offset_table[i] - nbits / 8;

        if(!read_glyph_bitmap(reader, start + glyph_offset_table[i], nbits,
                              &glyph_bmp[glyph_dsc[i].bitmap_index], bmp_size)) {
            return -1;
        }
    }
    return glyph_length;
}

static void release_glyph_cb(const lv_font_t * font, lv_font_glyph_dsc_t * glyph_dsc)
{
    LV_UNUSED(font);
    LV_UNUSED(glyph_dsc);
    /*No custom memory management needed*/
}

/*
 * Loads a `lv_font_t` from a binary file, given a `lv_fs_file_t`.
 *
 * Memory allocations on `lvgl_load_font` should be immediately zeroed and
 * the pointer should be set on the `lv_font_t` data before any possible return.
 *
 * When something fails, it returns `false` and the memory on the `lv_font_t`
 * still needs to be freed using `lv_binfont_destroy`.
 *
 * `lv_binfont_destroy` will assume that all non-null pointers are allocated and
 * should be freed.
 */
static bool load_font(font_reader_t * reader, lv_font_t * font, bool dynamic_glyph_load)
{
    LV_ASSERT(reader != NULL);
    LV_ASSERT(font != NULL);
    lv_font_fmt_txt_dsc_t * font_dsc = lv_zalloc(sizeof(*font_dsc));
    LV_ASSERT_MALLOC(font_dsc);
    if(!font_dsc) {
        return false;
    }

    font->dsc = font_dsc;

    /*header*/
    int32_t header_length = read_label(reader, 0, "head");
    if(header_length < 0) {
        return false;
    }

    font_header_bin_t font_header;
    if(!reader_read(reader, &font_header, sizeof(font_header_bin_t))) {
        return false;
    }

    font->base_line = -font_header.descent;
    font->line_height = font_header.ascent - font_header.descent;
    font->get_glyph_dsc = lv_font_get_glyph_dsc_fmt_txt;
    font->get_glyph_bitmap = lv_font_get_bitmap_fmt_txt;
    font->release_glyph = release_glyph_cb;
    font->subpx = font_header.subpixels_mode;
    font->underline_position = (int8_t) font_header.underline_position;
    font->underline_thickness = (int8_t) font_header.underline_thickness;

    font_dsc->bpp = font_header.bits_per_pixel;
    font_dsc->kern_scale = font_header.kerning_scale;
    font_dsc->bitmap_format = font_header.compression_id;

    /*The plain reader walks `box_w * box_h` pixels at `bpp` bits and asserts on any
     *other depth, so reject a plain font with an unsupported one while loading.*/
    if(font_dsc->bitmap_format == LV_FONT_FMT_TXT_PLAIN &&
       font_dsc->bpp != 1 && font_dsc->bpp != 2 && font_dsc->bpp != 4 && font_dsc->bpp != 8) {
        LV_LOG_WARN("Unsupported bits per pixel %d of a plain binary font", font_dsc->bpp);
        return false;
    }

    /*cmaps*/
    uint32_t cmaps_start = header_length;
    int32_t cmaps_length = load_cmaps(reader, font_dsc, cmaps_start);
    if(cmaps_length < 0) {
        return false;
    }

    /*loca*/
    uint32_t loca_start = cmaps_start + cmaps_length;
    int32_t loca_length = read_label(reader, loca_start, "loca");
    if(loca_length < 0) {
        return false;
    }

    if(!section_fits_in_file(reader, loca_start, (uint32_t)loca_length)) {
        LV_LOG_WARN("Loca table is outside the file.");
        return false;
    }

    /*`loca` is: 4 byte length + 4 byte label + 4 byte count + `loca_count` entries.*/
    const uint32_t loca_header_size = 3U * sizeof(uint32_t);
    if((uint32_t)loca_length < loca_header_size) {
        LV_LOG_WARN("Invalid loca section length %" LV_PRIu32 ".", (uint32_t)loca_length);
        return false;
    }
    uint32_t loca_payload = (uint32_t)loca_length - loca_header_size;

    uint32_t loca_count;
    if(!reader_read(reader, &loca_count, sizeof(uint32_t))) {
        return false;
    }

    uint32_t loca_entry_size;
    switch(font_header.index_to_loc_format) {
        case 0:
            loca_entry_size = sizeof(uint16_t);
            break;
        case 1:
            loca_entry_size = sizeof(uint32_t);
            break;
        default:
            LV_LOG_WARN("Unknown index_to_loc_format: %d.", font_header.index_to_loc_format);
            return false;
    }

    /*The glyph offsets have to fit in the loca section. This also bounds the allocations
     *that are made from `loca_count`.*/
    if(loca_count > loca_payload / loca_entry_size) {
        LV_LOG_WARN("Invalid glyph count %" LV_PRIu32 ".", loca_count);
        return false;
    }

    /*The glyph offset table is allocated from `loca_count`. Where `size_t` is 32 bits the
     *multiplication can wrap, so the count is bounded to what the allocator can hold.*/
#if SIZE_MAX <= UINT32_MAX
    if(loca_count > (uint32_t)(SIZE_MAX / sizeof(uint32_t))) {
        LV_LOG_WARN("Glyph count %" LV_PRIu32 " is too large.", loca_count);
        return false;
    }
#endif

    /*A cmap must not reference glyphs that the loca table doesn't describe.*/
    if(!cmaps_validate_glyph_ids(font_dsc, loca_count)) {
        return false;
    }

    uint32_t * glyph_offset_table = lv_malloc(sizeof(uint32_t) * loca_count);
    LV_ASSERT_MALLOC(glyph_offset_table);
    if(!glyph_offset_table) {
        LV_LOG_ERROR("Failed to load allocate glyph offset table");
        return false;
    }

    switch(font_header.index_to_loc_format) {
        case 0:
            for(unsigned int i = 0; i < loca_count; ++i) {
                uint16_t offset;
                if(!reader_read(reader, &offset, sizeof(uint16_t))) {
                    lv_free(glyph_offset_table);
                    return false;
                }
                glyph_offset_table[i] = offset;
            }
            break;
        case 1:
            if(!reader_read(reader, glyph_offset_table, loca_count * sizeof(uint32_t))) {
                lv_free(glyph_offset_table);
                return false;
            }
            break;
        default:
            LV_LOG_WARN("Unknown index_to_loc_format: %d.", font_header.index_to_loc_format);
            lv_free(glyph_offset_table);
            return false;
    }

    /*glyph*/
    uint32_t glyph_start = loca_start + loca_length;
    uint32_t max_bmp_size = 0;
    int32_t glyph_length = load_glyph(reader, font_dsc, glyph_start, glyph_offset_table, loca_count, &font_header,
                                      dynamic_glyph_load, &max_bmp_size);

    if(glyph_length < 0) {
        lv_free(glyph_offset_table);
        return false;
    }

    if(dynamic_glyph_load) {
        /*The scratch buffer holds the largest glyph, which bounds every reader.*/
        font_dsc->glyph_bitmap_len = max_bmp_size;
        uint32_t glyph_nbits = font_header.advance_width_bits + 2 * font_header.xy_bits + 2 * font_header.wh_bits;

        lv_binfont_glyph_loader_t * loader = glyph_loader_create(reader,
                                                                 glyph_offset_table,
                                                                 loca_count,
                                                                 glyph_start,
                                                                 (uint32_t)glyph_length,
                                                                 glyph_nbits,
                                                                 max_bmp_size);

        /*On success the loader takes over `fp` and `glyph_offset_table`*/
        if(!loader) {
            lv_free(glyph_offset_table);
            return false;
        }
        font_dsc->glyph_bitmap = (const uint8_t *)loader;
        font_dsc->are_glyphs_dynamic_loaded = true;
    }
    else {
        lv_free(glyph_offset_table);
    }

    /*kerning*/
    if(font_header.tables_count < 4) {
        font_dsc->kern_dsc = NULL;
        font_dsc->kern_classes = 0;
        font_dsc->kern_scale = 0;
        return true;
    }

    uint32_t kern_start = glyph_start + glyph_length;
    int32_t kern_length = load_kern(reader, font_dsc, font_header.glyph_id_format, kern_start, loca_count);

    return kern_length >= 0;
}

static int32_t load_kern(font_reader_t * reader, lv_font_fmt_txt_dsc_t * font_dsc, uint8_t format, uint32_t start,
                         uint32_t loca_count)
{
    LV_ASSERT(reader != NULL);
    LV_ASSERT(font_dsc != NULL);
    int32_t kern_length = read_label(reader, start, "kern");
    if(kern_length < 0) {
        return -1;
    }

    uint8_t kern_format_type;
    int32_t padding;
    if(!reader_read(reader, &kern_format_type, sizeof(uint8_t)) ||
       !reader_read(reader, &padding, 3 * sizeof(uint8_t))) {
        return -1;
    }

    if(0 == kern_format_type) { /*sorted pairs*/
        lv_font_fmt_txt_kern_pair_t * kern_pair = lv_zalloc(sizeof(*kern_pair));
        LV_ASSERT_MALLOC(kern_pair);
        if(!kern_pair) {
            return -1;
        }

        font_dsc->kern_dsc = kern_pair;
        font_dsc->kern_classes = 0;

        uint32_t glyph_entries;
        if(!reader_read(reader, &glyph_entries, sizeof(uint32_t))) {
            return -1;
        }

        int ids_size;
        if(format == 0) {
            ids_size = sizeof(int8_t) * 2 * glyph_entries;
        }
        else {
            ids_size = sizeof(int16_t) * 2 * glyph_entries;
        }

        uint8_t * glyph_ids = lv_malloc(ids_size);
        LV_ASSERT_MALLOC(glyph_ids);
        int8_t * values = lv_malloc(glyph_entries);
        LV_ASSERT_MALLOC(values);
        if(!glyph_ids || !values) {
            lv_free(values);
            lv_free(glyph_ids);
            return -1;
        }

        kern_pair->glyph_ids_size = format;
        kern_pair->pair_cnt = glyph_entries;
        kern_pair->glyph_ids = glyph_ids;
        kern_pair->values = values;

        if(!reader_read(reader, glyph_ids, ids_size)) {
            return -1;
        }

        if(!reader_read(reader, values, glyph_entries)) {
            return -1;
        }
    }
    else if(3 == kern_format_type) { /*array M*N of classes*/

        lv_font_fmt_txt_kern_classes_t * kern_classes = lv_zalloc(sizeof(*kern_classes));
        LV_ASSERT_MALLOC(kern_classes);
        if(!kern_classes) {
            return -1;
        }

        font_dsc->kern_dsc = kern_classes;
        font_dsc->kern_classes = 1;

        uint16_t kern_class_mapping_length;
        uint8_t kern_table_rows;
        uint8_t kern_table_cols;

        if(!reader_read(reader, &kern_class_mapping_length, sizeof(uint16_t)) ||
           !reader_read(reader, &kern_table_rows, sizeof(uint8_t)) ||
           !reader_read(reader, &kern_table_cols, sizeof(uint8_t))) {
            return -1;
        }

        /*The class mappings are indexed by glyph id*/
        if(kern_class_mapping_length < loca_count) {
            LV_LOG_WARN("Kern class mapping length %d is less than the glyph count %d",
                        (int)kern_class_mapping_length, (int)loca_count);
            return -1;
        }

        int kern_values_length = sizeof(int8_t) * kern_table_rows * kern_table_cols;

        uint8_t * kern_left = lv_malloc(kern_class_mapping_length);
        LV_ASSERT_MALLOC(kern_left);
        uint8_t * kern_right = lv_malloc(kern_class_mapping_length);
        LV_ASSERT_MALLOC(kern_right);
        int8_t * kern_values = lv_malloc(kern_values_length);
        LV_ASSERT_MALLOC(kern_values);

        if(!kern_left || !kern_right || !kern_values) {
            lv_free(kern_left);
            lv_free(kern_right);
            lv_free(kern_values);
            return -1;
        }

        kern_classes->left_class_mapping  = kern_left;
        kern_classes->right_class_mapping = kern_right;
        kern_classes->left_class_cnt = kern_table_rows;
        kern_classes->right_class_cnt = kern_table_cols;
        kern_classes->class_pair_values = kern_values;

        if(!reader_read(reader, kern_left, kern_class_mapping_length) ||
           !reader_read(reader, kern_right, kern_class_mapping_length) ||
           !reader_read(reader, kern_values, kern_values_length)) {
            return -1;
        }

        /*Classes are 1-based and are used to index `kern_values` without further checks*/
        for(uint32_t i = 0; i < kern_class_mapping_length; i++) {
            if(kern_left[i] > kern_table_rows || kern_right[i] > kern_table_cols) {
                LV_LOG_WARN("Kern class of glyph %d is out of range", (int)i);
                return -1;
            }
        }
    }
    else {
        LV_LOG_WARN("Unknown kern_format_type: %d", kern_format_type);
        return -1;
    }

    return kern_length;
}

static lv_font_t * binfont_font_create_cb(const lv_font_info_t * info, const void * src)
{
    LV_ASSERT(info != NULL);
    LV_ASSERT(src != NULL);
    const lv_binfont_font_src_t * font_src = src;

    if(info->size != font_src->font_size) return NULL;

    const lv_binfont_dsc_t dsc = {
        .path = font_src->path,
        .buffer = font_src->buffer,
        .buffer_size = font_src->buffer_size,
        .dynamic_glyph_load = font_src->dynamic_glyph_load,
    };

    return lv_binfont_create_ex(&dsc);
}

static void binfont_font_delete_cb(lv_font_t * font)
{
    lv_binfont_destroy(font);
}

static void * binfont_font_dup_src_cb(const void * src)
{
    LV_ASSERT(src != NULL);
    const lv_binfont_font_src_t * font_src = src;

    lv_binfont_font_src_t * new_src = lv_malloc_zeroed(sizeof(lv_binfont_font_src_t));
    LV_ASSERT_MALLOC(new_src);
    if(!new_src) {
        return NULL;
    }
    *new_src = *font_src;

    if(font_src->path) {
        new_src->path = lv_strdup(font_src->path);
    }

    return new_src;
}

static void binfont_font_free_src_cb(void * src)
{
    LV_ASSERT(src != NULL);
    lv_binfont_font_src_t * font_src = src;

    lv_free((char *)font_src->path);
    font_src->path = NULL;
    lv_free(font_src);
}

static bool reader_open_path(font_reader_t * r, const char * path)
{
    lv_memset(r, 0, sizeof(*r));
    lv_fs_res_t res = lv_fs_open(&r->file, path, LV_FS_MODE_RD);
    if(res != LV_FS_RES_OK) {
        return false;
    }
    r->has_file = true;

    uint32_t file_size = 0;
    res = lv_fs_get_size(&r->file, &file_size);
    if(res != LV_FS_RES_OK) {
        lv_fs_close(&r->file);
        return false;
    }

    r->size = file_size;
    if(file_size == 0) {
        lv_fs_close(&r->file);
        return false;
    }
    const void * p = NULL;
    if(lv_fs_map(&r->file, 0, file_size, &p) == LV_FS_RES_OK) {
        r->base = p;
        r->mapped = true;
    }
    return true;
}

static void reader_open_buffer(font_reader_t * r, const void * buf, uint32_t size)
{
    lv_memset(r, 0, sizeof(*r));
    r->base = buf;
    r->size = size;
    r->has_file = false;
}

static void reader_close(font_reader_t * r)
{
    if(r->mapped) {
        lv_fs_unmap(&r->file, r->base, r->size);
        r->mapped = false;
    }
    if(r->has_file) {
        lv_fs_close(&r->file);
        r->has_file = false;
    }
    r->base = NULL;
}

static bool reader_read(font_reader_t * r, void * buf, uint32_t n)
{
    if(!r->base) {
        uint32_t br = 0;
        lv_fs_res_t res = lv_fs_read(&r->file, buf, n, &br);
        return res == LV_FS_RES_OK && n == br;
    }
    if(n > r->size || r->pos > r->size - n) {
        return false;
    }
    lv_memcpy(buf, r->base + r->pos, n);
    r->pos += n;
    return true;
}

static bool reader_seek(font_reader_t * r, uint32_t pos)
{
    if(!r->base) {
        return lv_fs_seek(&r->file, pos, LV_FS_SEEK_SET) == LV_FS_RES_OK;
    }
    r->pos = pos;
    return true;
}

static uint32_t reader_size(const font_reader_t * r)
{
    return r->size;
}

static const uint8_t * reader_peek(font_reader_t * r, uint32_t n)
{
    if(!r->base) {
        /* can't peek into a file */
        return NULL;
    }

    if(n > r->size || r->pos > r->size - n) {
        return NULL;
    }
    const uint8_t * ret =  r->base + r->pos;
    r->pos += n;
    return ret;
}
