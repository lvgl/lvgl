/**
 * @file lv_font_fmt_txt.c
 *
 */

/*********************
 *      INCLUDES
 *********************/
#include "../lv_font_private.h"
#include "lv_font_fmt_txt_private.h"
#include "../../core/lv_global.h"
#include "../../misc/lv_utils.h"

/*********************
 *      DEFINES
 *********************/

/**********************
 *      TYPEDEFS
 **********************/
typedef struct {
    uint32_t gid_left;
    uint32_t gid_right;
} kern_pair_ref_t;

/**********************
 *  STATIC PROTOTYPES
 **********************/
static uint32_t get_glyph_dsc_id(const lv_font_t * font, uint32_t letter);
static int8_t get_kern_value(const lv_font_t * font, uint32_t gid_left, uint32_t gid_right);
static int unicode_list_compare(const void * ref, const void * element);
static int kern_pair_8_compare(const void * ref, const void * element);
static int kern_pair_16_compare(const void * ref, const void * element);
static const uint8_t * glyph_bitmap_acquire(lv_font_fmt_txt_dsc_t * fdsc,
                                            const lv_font_fmt_txt_glyph_dsc_t * gdsc, uint32_t gid,
                                            uint32_t * len);
static void glyph_bitmap_release(lv_font_fmt_txt_dsc_t * fdsc);

#if LV_USE_FONT_COMPRESSED
static void decompress(const uint8_t * in, uint32_t in_len, uint8_t * out, uint32_t stride, int32_t w, int32_t h,
                       uint8_t bpp, bool prefilter);
static inline void decompress_line(lv_font_fmt_rle_t * rle, uint8_t * out, int32_t w);
static inline uint8_t get_bits(const uint8_t * in, uint32_t in_len, uint32_t bit_pos, uint8_t len);
static inline void rle_init(lv_font_fmt_rle_t * rle, const uint8_t * in, uint32_t in_len, uint8_t bpp);
static inline uint8_t rle_next(lv_font_fmt_rle_t * rle);
#endif /*LV_USE_FONT_COMPRESSED*/

static lv_font_t * builtin_font_create_cb(const lv_font_info_t * info, const void * src);
static void builtin_font_delete_cb(lv_font_t * font);
static void * builtin_font_dup_src_cb(const void * src);
static void builtin_font_free_src_cb(void * src);

/**********************
 *  STATIC VARIABLES
 **********************/

static const uint8_t opa4_table[16] = {0,  17, 34,  51,
                                       68, 85, 102, 119,
                                       136, 153, 170, 187,
                                       204, 221, 238, 255
                                      };

#if LV_USE_FONT_COMPRESSED
static const uint8_t opa3_table[8] = {0, 36, 73, 109, 146, 182, 218, 255};
#endif

static const uint8_t opa2_table[4] = {0, 85, 170, 255};

const lv_font_class_t lv_builtin_font_class = {
    .create_cb = builtin_font_create_cb,
    .delete_cb = builtin_font_delete_cb,
    .dup_src_cb = builtin_font_dup_src_cb,
    .free_src_cb = builtin_font_free_src_cb,
};

/**********************
 * GLOBAL PROTOTYPES
 **********************/

/**********************
 *      MACROS
 **********************/

/**********************
 *   GLOBAL FUNCTIONS
 **********************/

const void * lv_font_get_bitmap_fmt_txt(lv_font_glyph_dsc_t * g_dsc, lv_draw_buf_t * draw_buf,
                                        const lv_draw_buf_interface_t * ifc)
{
    LV_UNUSED(ifc); /*The glyph is written to `draw_buf` or returned as it is stored*/
    /* TODO: We can't add an arg check here because this is used in a hot path for all fonts stored as a C array
     * changing this will mean also changing the font converter so for now these assertions are an exception */
    LV_ASSERT(g_dsc != NULL);

    const lv_font_t * font = g_dsc->resolved_font;
    LV_ASSERT(font != NULL);
    lv_font_fmt_txt_dsc_t * fdsc = (lv_font_fmt_txt_dsc_t *)font->dsc;
    LV_ASSERT(fdsc != NULL);

    uint32_t gid = g_dsc->gid.index;
    if(!gid) return NULL;

    const lv_font_fmt_txt_glyph_dsc_t * gdsc = &fdsc->glyph_dsc[gid];

    if(g_dsc->req_raw_bitmap) {
        /*With a loader the bitmap is read into a scratch buffer which is overwritten by the next
         *glyph, so the returned pointer is only valid until then. Such fonts have
         *`static_bitmap == 0` which tells the draw units not to hold on to the pointer.*/
        uint32_t raw_len;
        const uint8_t * raw = glyph_bitmap_acquire(fdsc, gdsc, gid, &raw_len);
        if(raw == NULL) return NULL;
        LV_UNUSED(raw_len);

        glyph_bitmap_release(fdsc);
        return raw;
    }

    LV_ASSERT(draw_buf != NULL);
    int32_t gsize = (int32_t) gdsc->box_w * gdsc->box_h;
    if(gsize == 0) return NULL;

    lv_draw_buf_mapping_t mapping;
    if(lv_draw_buf_map_inline(draw_buf, NULL, LV_DRAW_BUF_ACCESS_WRITE, &mapping) != LV_RESULT_OK) {
        LV_LOG_WARN("Couldn't map the glyph buffer");
        return NULL;
    }
    uint8_t * bitmap_out = mapping.data;

    uint32_t stride_in = g_dsc->stride;


    if(fdsc->bitmap_format == LV_FONT_FMT_TXT_PLAIN) {
        LV_ASSERT_FORMAT_MSG(fdsc->bpp == 1 || fdsc->bpp == 2 || fdsc->bpp == 4 || fdsc->bpp == 8, "bpp was %d", fdsc->bpp);

        uint32_t bitmap_len;
        const uint8_t * bitmap_in = glyph_bitmap_acquire(fdsc, gdsc, gid, &bitmap_len);
        if(bitmap_in == NULL) {
            lv_draw_buf_unmap(&mapping);
            return NULL;
        }

        /*The reader walks box_w * box_h pixels; make sure they fit the glyph's data.*/
        uint64_t needed = ((uint64_t)gdsc->box_w * gdsc->box_h * fdsc->bpp + 7) / 8;
        if(bitmap_len != 0 && needed > bitmap_len) {
            LV_LOG_WARN("Glyph %" LV_PRIu32 " bitmap overruns its data", gid);
            glyph_bitmap_release(fdsc);
            lv_draw_buf_unmap(&mapping);
            return NULL;
        }

        /* A packed A4 glyph with a tight A8 destination is one continuous pixel stream.
         * Odd-width rows share a byte. Only the final pixel can have a spare nibble. */
        if(fdsc->bpp == 4 && stride_in == 0 && mapping.stride == gdsc->box_w) {
            uint32_t n = (uint32_t)gdsc->box_w * gdsc->box_h;
            for(uint32_t i = 0; i < n / 2; i++) {
                uint8_t pair = bitmap_in[i];
                bitmap_out[2 * i] = opa4_table[pair >> 4];
                bitmap_out[2 * i + 1] = opa4_table[pair & 15];
            }
            if(n & 1) bitmap_out[n - 1] = opa4_table[bitmap_in[n / 2] >> 4];
            glyph_bitmap_release(fdsc);
            lv_draw_buf_unmap_inline(&mapping);
            return draw_buf;
        }

        uint8_t * bitmap_out_tmp = bitmap_out;
        int32_t x, y;
        uint32_t stride_out = mapping.stride;
        /*Whole source bytes are read at a time, so a pixel costs a shift and a table lookup
         *instead of walking a compare chain. `shift` carries the bit position between rows,
         *because without a stride the rows are packed continuously.*/
        int32_t shift = 8;
        uint8_t cur = 0;

        for(y = 0; y < gdsc->box_h; y++) {
            uint32_t used = 0;
            if(stride_in) shift = 8;    /*with a stride every row starts on a byte boundary*/

            if(fdsc->bpp == 4) {
                x = 0;
                if(shift == 4) {        /*the row starts mid byte, finish the low nibble*/
                    bitmap_out_tmp[x++] = opa4_table[cur & 0xF];
                    shift = 8;
                }
                for(; x + 1 < gdsc->box_w; x += 2) {
                    cur = *bitmap_in++;
                    used++;
                    bitmap_out_tmp[x] = opa4_table[cur >> 4];
                    bitmap_out_tmp[x + 1] = opa4_table[cur & 0xF];
                }
                if(x < gdsc->box_w) {   /*odd width, the low nibble belongs to the next row*/
                    cur = *bitmap_in++;
                    used++;
                    bitmap_out_tmp[x] = opa4_table[cur >> 4];
                    shift = 4;
                }
            }
            else if(fdsc->bpp == 8) {
                for(x = 0; x < gdsc->box_w; x++) bitmap_out_tmp[x] = *bitmap_in++;
                used = gdsc->box_w;
            }
            else if(fdsc->bpp == 1 || fdsc->bpp == 2) {
                int32_t per = 8 / fdsc->bpp;
                uint32_t mask = (1u << fdsc->bpp) - 1u;
                x = 0;
                while(x < gdsc->box_w) {
                    if(shift >= 8) {
                        cur = *bitmap_in++;
                        used++;
                        shift = 0;
                    }
                    int32_t n = per - shift / fdsc->bpp;
                    if(n > gdsc->box_w - x) n = gdsc->box_w - x;
                    while(n--) {
                        uint32_t v = (cur >> (8 - fdsc->bpp - shift)) & mask;
                        bitmap_out_tmp[x++] = fdsc->bpp == 1 ? (v ? 0xff : 0x00) : opa2_table[v];
                        shift += fdsc->bpp;
                    }
                }
                if(shift >= 8) shift = 8;
            }

            if(stride_in) {
                bitmap_in += stride_in - used;
                shift = 8;
            }
            bitmap_out_tmp += stride_out;
        }

        glyph_bitmap_release(fdsc);

        lv_draw_buf_unmap_inline(&mapping);
        return draw_buf;
    }
    /*Handle compressed bitmap*/
    else {
#if LV_USE_FONT_COMPRESSED
        bool prefilter = fdsc->bitmap_format == LV_FONT_FMT_TXT_COMPRESSED;
        uint32_t bitmap_len;
        const uint8_t * bitmap_in = glyph_bitmap_acquire(fdsc, gdsc, gid, &bitmap_len);
        if(bitmap_in == NULL) {
            lv_draw_buf_unmap(&mapping);
            return NULL;
        }

        decompress(bitmap_in, bitmap_len, bitmap_out, mapping.stride, gdsc->box_w, gdsc->box_h,
                   (uint8_t)fdsc->bpp, prefilter);
        glyph_bitmap_release(fdsc);

        lv_draw_buf_unmap_inline(&mapping);
        return draw_buf;
#else /*!LV_USE_FONT_COMPRESSED*/
        LV_LOG_WARN("Compressed fonts is used but LV_USE_FONT_COMPRESSED is not enabled in lv_conf.h");
        lv_draw_buf_unmap(&mapping);
        return NULL;
#endif
    }

    /*If not returned earlier then the letter is not found in this font*/
    return NULL;
}

bool lv_font_get_glyph_dsc_fmt_txt(const lv_font_t * font, lv_font_glyph_dsc_t * dsc_out, uint32_t unicode_letter,
                                   uint32_t unicode_letter_next)
{
    /* TODO: We can't add an arg check here because this is used in a hot path for all fonts stored as a C array
     * changing this will mean also changing the font converter so for now these assertions are an exception */
    LV_ASSERT(font != NULL);
    LV_ASSERT(dsc_out != NULL);
    /*It fixes a strange compiler optimization issue: https://github.com/lvgl/lvgl/issues/4370*/
    bool is_tab = unicode_letter == '\t';
    if(is_tab) {
        unicode_letter = ' ';
    }
    lv_font_fmt_txt_dsc_t * fdsc = (lv_font_fmt_txt_dsc_t *)font->dsc;
    LV_ASSERT(fdsc != NULL);
    uint32_t gid = get_glyph_dsc_id(font, unicode_letter);
    if(!gid) return false;

    int8_t kvalue = 0;
    if(fdsc->kern_dsc) {
        uint32_t gid_next = get_glyph_dsc_id(font, unicode_letter_next);
        if(gid_next) {
            kvalue = get_kern_value(font, gid, gid_next);
        }
    }

    /*Put together a glyph dsc*/
    const lv_font_fmt_txt_glyph_dsc_t * gdsc = &fdsc->glyph_dsc[gid];

    int32_t kv = ((int32_t)((int32_t)kvalue * fdsc->kern_scale) >> 4);

    uint32_t adv_w = gdsc->adv_w;
    if(is_tab) adv_w *= 2;

    adv_w = (uint32_t)LV_CLAMP(0, (int32_t)adv_w + kv, INT32_MAX);
    adv_w  = (adv_w + (1 << 3)) >> 4;

    dsc_out->adv_w = adv_w;
    dsc_out->box_h = gdsc->box_h;
    dsc_out->box_w = gdsc->box_w;
    dsc_out->ofs_x = gdsc->ofs_x;
    dsc_out->ofs_y = gdsc->ofs_y;

    if(fdsc->stride == 0) dsc_out->stride = 0;
    else {
        /*E.g. w = 5, bpp = 2, means 2 bytes/line*/
        uint32_t bit_count = dsc_out->box_w * fdsc->bpp;
        uint32_t width_in_bytes = (bit_count + 7) >> 3; /*No division round up*/

        /*E.g. font_dsc stride == 4 means align to 4 byte boundary.
         *In glyph_dsc store the actual line length in bytes*/
        dsc_out->stride = LV_ROUND_UP(width_in_bytes, fdsc->stride);
    }

    dsc_out->format = (uint8_t)fdsc->bpp;
    dsc_out->is_placeholder = false;
    dsc_out->gid.index = gid;

    if(is_tab) dsc_out->box_w = dsc_out->box_w * 2;

    return true;
}

/**********************
 *   STATIC FUNCTIONS
 **********************/

/**
 * Get the raw bitmap of a glyph.
 * If the font has a loader the bitmap is read into the font's scratch buffer and the loader stays
 * locked until `glyph_bitmap_release()` is called.
 * @param fdsc      the font descriptor
 * @param gdsc      the descriptor of the glyph, i.e. `fdsc->glyph_dsc[gid]`
 * @param gid       glyph index
 * @return          pointer to the raw bitmap or `NULL` on error
 */
static const uint8_t * glyph_bitmap_acquire(lv_font_fmt_txt_dsc_t * fdsc,
                                            const lv_font_fmt_txt_glyph_dsc_t * gdsc, uint32_t gid,
                                            uint32_t * len)
{
    if(!fdsc->are_glyphs_dynamic_loaded) {
        const uint8_t * bitmap = fdsc->glyph_bitmap;
        if(fdsc->glyph_bitmap_len > gdsc->bitmap_index) {
            *len = fdsc->glyph_bitmap_len - gdsc->bitmap_index;
        }
        else {
            *len = 0;
        }
        return &bitmap[gdsc->bitmap_index];
    }

    lv_font_fmt_txt_glyph_loader_t * loader = (lv_font_fmt_txt_glyph_loader_t *) fdsc->glyph_bitmap;
    lv_mutex_lock(&loader->lock);

    /*The loader validates each glyph against the scratch buffer, whose size this is.*/
    *len = fdsc->glyph_bitmap_len;

    const uint8_t * bitmap = loader->get_glyph_bitmap_cb(loader, gid);
    if(bitmap == NULL) {
        LV_LOG_WARN("Couldn't load the bitmap of glyph %" LV_PRIu32, gid);
        lv_mutex_unlock(&loader->lock);
    }

    return bitmap;
}

/**
 * Release the bitmap returned by a successful `glyph_bitmap_acquire()` call.
 * @param fdsc      the font descriptor
 */
static void glyph_bitmap_release(lv_font_fmt_txt_dsc_t * fdsc)
{
    if(!fdsc->are_glyphs_dynamic_loaded) {
        return;
    }

    lv_font_fmt_txt_glyph_loader_t * loader = (lv_font_fmt_txt_glyph_loader_t *) fdsc->glyph_bitmap;
    lv_mutex_unlock(&loader->lock);
}

static uint32_t get_glyph_dsc_id(const lv_font_t * font, uint32_t letter)
{
    LV_ASSERT(font != NULL);
    if(letter == '\0') return 0;

    lv_font_fmt_txt_dsc_t * fdsc = (lv_font_fmt_txt_dsc_t *)font->dsc;

    uint16_t i;
    for(i = 0; i < fdsc->cmap_num; i++) {

        /*Relative code point*/
        uint32_t rcp = letter - fdsc->cmaps[i].range_start;
        if(rcp >= fdsc->cmaps[i].range_length) continue;
        uint32_t glyph_id = 0;
        if(fdsc->cmaps[i].type == LV_FONT_FMT_TXT_CMAP_FORMAT0_TINY) {
            glyph_id = fdsc->cmaps[i].glyph_id_start + rcp;
        }
        else if(fdsc->cmaps[i].type == LV_FONT_FMT_TXT_CMAP_FORMAT0_FULL) {
            const uint8_t * gid_ofs_8 = fdsc->cmaps[i].glyph_id_ofs_list;
            /* The first character is always valid and should have offset = 0
             * However if a character is missing it also has offset=0.
             * So if there is a 0 not on the first position then it's a missing character */
            if(gid_ofs_8[rcp] == 0 && letter != fdsc->cmaps[i].range_start) continue;
            glyph_id = fdsc->cmaps[i].glyph_id_start + gid_ofs_8[rcp];
        }
        else if(fdsc->cmaps[i].type == LV_FONT_FMT_TXT_CMAP_SPARSE_TINY) {
            uint16_t key = rcp;
            uint16_t * p = lv_utils_bsearch(&key, fdsc->cmaps[i].unicode_list, fdsc->cmaps[i].list_length,
                                            sizeof(fdsc->cmaps[i].unicode_list[0]), unicode_list_compare);

            if(p) {
                lv_uintptr_t ofs = p - fdsc->cmaps[i].unicode_list;
                glyph_id = fdsc->cmaps[i].glyph_id_start + (uint32_t) ofs;
            }
        }
        else if(fdsc->cmaps[i].type == LV_FONT_FMT_TXT_CMAP_SPARSE_FULL) {
            uint16_t key = rcp;
            uint16_t * p = lv_utils_bsearch(&key, fdsc->cmaps[i].unicode_list, fdsc->cmaps[i].list_length,
                                            sizeof(fdsc->cmaps[i].unicode_list[0]), unicode_list_compare);

            if(p) {
                lv_uintptr_t ofs = p - fdsc->cmaps[i].unicode_list;
                const uint16_t * gid_ofs_16 = fdsc->cmaps[i].glyph_id_ofs_list;
                glyph_id = fdsc->cmaps[i].glyph_id_start + gid_ofs_16[ofs];
            }
        }

        return glyph_id;
    }

    return 0;

}

static int8_t get_kern_value(const lv_font_t * font, uint32_t gid_left, uint32_t gid_right)
{
    LV_ASSERT(font != NULL);
    lv_font_fmt_txt_dsc_t * fdsc = (lv_font_fmt_txt_dsc_t *)font->dsc;
    LV_ASSERT(fdsc != NULL);

    int8_t value = 0;

    if(fdsc->kern_classes == 0) {
        /*Kern pairs*/
        const lv_font_fmt_txt_kern_pair_t * kdsc = fdsc->kern_dsc;
        if(kdsc->glyph_ids_size == 0) {
            /*Use binary search to find the kern value.
             *The pairs are ordered left_id first, then right_id secondly.*/
            const uint16_t * g_ids = kdsc->glyph_ids;
            kern_pair_ref_t g_id_both = {gid_left, gid_right};
            uint16_t * kid_p = lv_utils_bsearch(&g_id_both, g_ids, kdsc->pair_cnt, 2, kern_pair_8_compare);

            /*If the `g_id_both` were found get its index from the pointer*/
            if(kid_p) {
                lv_uintptr_t ofs = kid_p - g_ids;
                value = kdsc->values[ofs];
            }
        }
        else if(kdsc->glyph_ids_size == 1) {
            /*Use binary search to find the kern value.
             *The pairs are ordered left_id first, then right_id secondly.*/
            const uint32_t * g_ids = kdsc->glyph_ids;
            kern_pair_ref_t g_id_both = {gid_left, gid_right};
            uint32_t * kid_p = lv_utils_bsearch(&g_id_both, g_ids, kdsc->pair_cnt, 4, kern_pair_16_compare);

            /*If the `g_id_both` were found get its index from the pointer*/
            if(kid_p) {
                lv_uintptr_t ofs = kid_p - g_ids;
                value = kdsc->values[ofs];
            }

        }
        else {
            /*Invalid value*/
        }
    }
    else {
        /*Kern classes*/
        const lv_font_fmt_txt_kern_classes_t * kdsc = fdsc->kern_dsc;
        uint8_t left_class = kdsc->left_class_mapping[gid_left];
        uint8_t right_class = kdsc->right_class_mapping[gid_right];

        /*If class = 0, kerning not exist for that glyph
         *else got the value form `class_pair_values` 2D array*/
        if(left_class > 0 && right_class > 0) {
            value = kdsc->class_pair_values[(left_class - 1) * kdsc->right_class_cnt + (right_class - 1)];
        }

    }
    return value;
}

static int kern_pair_8_compare(const void * ref, const void * element)
{
    LV_ASSERT(ref != NULL);
    LV_ASSERT(element != NULL);
    const kern_pair_ref_t * ref8_p = ref;
    const uint8_t * element8_p = element;

    /*If the MSB is different it will matter. If not return the diff. of the LSB*/
    if(ref8_p->gid_left != element8_p[0]) return ref8_p->gid_left - element8_p[0];
    else return ref8_p->gid_right - element8_p[1];
}

static int kern_pair_16_compare(const void * ref, const void * element)
{
    LV_ASSERT(ref != NULL);
    LV_ASSERT(element != NULL);
    const kern_pair_ref_t * ref16_p = ref;
    const uint16_t * element16_p = element;

    /*If the MSB is different it will matter. If not return the diff. of the LSB*/
    if(ref16_p->gid_left != element16_p[0]) return ref16_p->gid_left - element16_p[0];
    else return ref16_p->gid_right - element16_p[1];
}

#if LV_USE_FONT_COMPRESSED

/**
 * The compress a glyph's bitmap
 * @param in the compressed bitmap
 * @param out buffer to store the result
 * @param w width of the glyph in pixels
 * @param h height of the glyph in pixels
 * @param bpp bit per pixel (bpp = 3 will be converted to bpp = 4)
 * @param prefilter true: the lines are XORed
 */
static void decompress(const uint8_t * in, uint32_t in_len, uint8_t * out, uint32_t stride, int32_t w, int32_t h,
                       uint8_t bpp, bool prefilter)
{
    LV_ASSERT(in != NULL);
    LV_ASSERT(out != NULL);
    const lv_opa_t * opa_table;
    switch(bpp) {
        case 2:
            opa_table = opa2_table;
            break;
        case 3:
            opa_table = opa3_table;
            break;
        case 4:
            opa_table = opa4_table;
            break;
        default:
            LV_LOG_WARN("%d bpp is not handled", bpp);
            return;
    }

    lv_font_fmt_rle_t rle;
    rle_init(&rle, in, in_len, bpp);

    uint8_t * line_buf1 = lv_malloc(w);

    uint8_t * line_buf2 = NULL;

    if(prefilter) {
        line_buf2 = lv_malloc(w);
    }

    decompress_line(&rle, line_buf1, w);

    int32_t y;
    int32_t x;
    for(x = 0; x < w; x++) {
        out[x] = opa_table[line_buf1[x]];
    }
    out += stride;

    for(y = 1; y < h; y++) {
        if(prefilter) {
            decompress_line(&rle, line_buf2, w);

            for(x = 0; x < w; x++) {
                line_buf1[x] = line_buf2[x] ^ line_buf1[x];
                out[x] = opa_table[line_buf1[x]];
            }
        }
        else {
            decompress_line(&rle, line_buf1, w);

            for(x = 0; x < w; x++) {
                out[x] = opa_table[line_buf1[x]];
            }
        }
        out += stride;
    }

    lv_free(line_buf1);
    lv_free(line_buf2);
}

/**
 * Decompress one line. Store one pixel per byte
 * @param rle the RLE decoder state, owned by the caller
 * @param out output buffer
 * @param w width of the line in pixel count
 */
static inline void decompress_line(lv_font_fmt_rle_t * rle, uint8_t * out, int32_t w)
{
    LV_ASSERT(out != NULL);
    int32_t i;
    for(i = 0; i < w; i++) {
        out[i] = rle_next(rle);
    }
}

/**
 * Read bits from an input buffer. The read can cross byte boundary.
 * @param in the input buffer to read from.
 * @param bit_pos index of the first bit to read.
 * @param len number of bits to read (must be <= 8).
 * @return the read bits
 */
static inline uint8_t get_bits(const uint8_t * in, uint32_t in_len, uint32_t bit_pos, uint8_t len)
{
    LV_ASSERT(in != NULL);
    uint8_t bit_mask;
    switch(len) {
        case 1:
            bit_mask = 0x1;
            break;
        case 2:
            bit_mask = 0x3;
            break;
        case 3:
            bit_mask = 0x7;
            break;
        case 4:
            bit_mask = 0xF;
            break;
        case 8:
            bit_mask = 0xFF;
            break;
        default:
            bit_mask = (uint16_t)((uint16_t) 1 << len) - 1;
    }

    uint32_t byte_pos = bit_pos >> 3;
    bit_pos = bit_pos & 0x7;

    /*in_len == 0 means the source length is unknown (fonts stored as C arrays).*/
    if(in_len != 0 && byte_pos >= in_len) {
        return 0;
    }

    if(bit_pos + len > 8) {
        if(in_len != 0 && byte_pos + 1 >= in_len) {
            return 0;
        }
        uint16_t in16 = (in[byte_pos] << 8) + in[byte_pos + 1];
        return (in16 >> (16 - bit_pos - len)) & bit_mask;
    }
    else {
        return (in[byte_pos] >> (8 - bit_pos - len)) & bit_mask;
    }
}

static inline void rle_init(lv_font_fmt_rle_t * rle, const uint8_t * in, uint32_t in_len, uint8_t bpp)
{
    LV_ASSERT(in != NULL);
    rle->in = in;
    rle->in_len = in_len;
    rle->bpp = bpp;
    rle->state = RLE_STATE_SINGLE;
    rle->rdp = 0;
    rle->prev_v = 0;
    rle->count = 0;
}

static inline uint8_t rle_next(lv_font_fmt_rle_t * rle)
{
    uint8_t v = 0;
    uint8_t ret = 0;

    if(rle->state == RLE_STATE_SINGLE) {
        ret = get_bits(rle->in, rle->in_len, rle->rdp, rle->bpp);
        if(rle->rdp != 0 && rle->prev_v == ret) {
            rle->count = 0;
            rle->state = RLE_STATE_REPEATED;
        }

        rle->prev_v = ret;
        rle->rdp += rle->bpp;
    }
    else if(rle->state == RLE_STATE_REPEATED) {
        v = get_bits(rle->in, rle->in_len, rle->rdp, 1);
        rle->count++;
        rle->rdp += 1;
        if(v == 1) {
            ret = rle->prev_v;
            if(rle->count == 11) {
                rle->count = get_bits(rle->in, rle->in_len, rle->rdp, 6);
                rle->rdp += 6;
                if(rle->count != 0) {
                    rle->state = RLE_STATE_COUNTER;
                }
                else {
                    ret = get_bits(rle->in, rle->in_len, rle->rdp, rle->bpp);
                    rle->prev_v = ret;
                    rle->rdp += rle->bpp;
                    rle->state = RLE_STATE_SINGLE;
                }
            }
        }
        else {
            ret = get_bits(rle->in, rle->in_len, rle->rdp, rle->bpp);
            rle->prev_v = ret;
            rle->rdp += rle->bpp;
            rle->state = RLE_STATE_SINGLE;
        }

    }
    else if(rle->state == RLE_STATE_COUNTER) {
        ret = rle->prev_v;
        rle->count--;
        if(rle->count == 0) {
            ret = get_bits(rle->in, rle->in_len, rle->rdp, rle->bpp);
            rle->prev_v = ret;
            rle->rdp += rle->bpp;
            rle->state = RLE_STATE_SINGLE;
        }
    }

    return ret;
}
#endif /*LV_USE_FONT_COMPRESSED*/

/** Code Comparator.
 *
 *  Compares the value of both input arguments.
 *
 *  @param[in]  ref         Pointer to the reference.
 *  @param[in]  element     Pointer to the element to compare.
 *
 *  @return Result of comparison.
 *  @retval < 0   Reference is less than element.
 *  @retval = 0   Reference is equal to element.
 *  @retval > 0   Reference is greater than element.
 *
 */
static int unicode_list_compare(const void * ref, const void * element)
{
    LV_ASSERT(ref != NULL);
    LV_ASSERT(element != NULL);
    return (*(uint16_t *)ref) - (*(uint16_t *)element);
}

static lv_font_t * builtin_font_create_cb(const lv_font_info_t * info, const void * src)
{
    LV_ASSERT(info != NULL);
    LV_ASSERT(src != NULL);
    const lv_builtin_font_src_t * font_src = src;

    /**
     * If a crash occurs here, please check whether the last font in
     * the lv_builtin_font_src array is set to NULL as required to mark the end of the array.
     */
    while(font_src->font_p) {
        if(info->size == font_src->size) {
            return (lv_font_t *)font_src->font_p;
        }
        font_src++;
    }

    LV_LOG_WARN("No built-in font found with size: %" LV_PRIu32, info->size);
    return NULL;
}

static void builtin_font_delete_cb(lv_font_t * font)
{
    /*Nothing to delete*/
    LV_UNUSED(font);
}

static void * builtin_font_dup_src_cb(const void * src)
{
    LV_ASSERT(src != NULL);
    const lv_builtin_font_src_t * font_src = src;
    uint32_t len = 0;

    /*Measure the size of the source data*/

    /**
     * If a crash occurs here, please check whether the last font in
     * the lv_builtin_font_src array is set to NULL as required to mark the end of the array.
     */
    while(font_src->font_p) {
        len++;
        font_src++;
    }

    if(len == 0) {
        LV_LOG_WARN("No source data found");
        return NULL;
    }

    lv_builtin_font_src_t * new_src = lv_malloc_zeroed(sizeof(lv_builtin_font_src_t) * (len + 1));
    LV_ASSERT_MALLOC(new_src);
    lv_memcpy(new_src, src, sizeof(lv_builtin_font_src_t) * len);

    return new_src;
}

static void builtin_font_free_src_cb(void * src)
{
    lv_free(src);
}
