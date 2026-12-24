/**
 * @file lv_bin_decoder.c
 *
 */

/*********************
 *      INCLUDES
 *********************/

#include "lv_image_decoder_private.h"
#include "../draw/lv_draw_buf_private.h"
#include "../libs/rle/lv_rle_private.h"
#include "../core/lv_global.h"

#if LV_USE_LZ4
    #if LV_USE_LZ4_INTERNAL
        #include "../libs/lz4/lz4.h"
    #else
        #include <lz4.h>
    #endif /*LV_USE_LZ4_INTERNAL*/
#endif /*LV_USE_LZ4*/

/*********************
 *      DEFINES
 *********************/

#define DECODER_NAME    "BIN"
#define COMPRESSED_HEADER_SIZE 12


/**********************
 *      TYPEDEFS
 **********************/

/**
 * Data format for compressed image data.
 */

typedef struct _lv_image_compressed_t {
    uint32_t method: 4; /*Compression method, see `lv_image_compress_t`*/
    uint32_t reserved : 28;  /*Reserved to be used later*/
    uint32_t compressed_size;  /*Compressed data size in byte*/
    uint32_t decompressed_size;  /*Decompressed data size in byte*/
    const uint8_t * data; /*Compressed data*/
} lv_image_compressed_t;

typedef struct {
    lv_fs_file_t * f;
    lv_color32_t * palette;
    lv_opa_t * opa;
    lv_image_compressed_t compressed;
    lv_draw_buf_t * decoded;            /*A draw buf to store decoded image*/
    lv_draw_buf_t * decompressed;       /*Decompressed data could be used directly, thus must also be draw buf*/
    lv_draw_buf_t * c_array;            /*A C-array image imported as a draw buf*/
    lv_draw_buf_t * decoded_partial;    /*A draw buf for decoded image via get_area_cb*/
    lv_image_dsc_t mapped_dsc;          /*The file's data when mapped (lv_fs_map)*/
} decoder_data_t;

/**********************
 *  STATIC PROTOTYPES
 **********************/
static decoder_data_t * get_decoder_data(lv_image_decoder_dsc_t * dsc);

static lv_result_t map_image(lv_fs_file_t * file, const lv_image_header_t * header, lv_image_dsc_t * mapped_dsc);
static const lv_image_dsc_t * mapped_image(lv_image_decoder_dsc_t * dsc);
static bool src_in_memory(lv_image_decoder_dsc_t * dsc);
static const uint8_t * src_data(lv_image_decoder_dsc_t * dsc, uint32_t * size);
static uint64_t image_data_size(const lv_image_header_t * header);

static void free_decoder_data(lv_image_decoder_dsc_t * dsc);
static lv_draw_buf_t * import_c_array(const lv_image_dsc_t * image, const lv_draw_buf_interface_t * ifc);
static lv_result_t decode_indexed(lv_image_decoder_t * decoder, lv_image_decoder_dsc_t * dsc);
static lv_result_t load_indexed(lv_image_decoder_t * decoder, lv_image_decoder_dsc_t * dsc);
#if LV_BIN_DECODER_RAM_LOAD
    static lv_result_t decode_rgb(lv_image_decoder_t * decoder, lv_image_decoder_dsc_t * dsc);
#endif
static lv_result_t decode_alpha_only(lv_image_decoder_t * decoder, lv_image_decoder_dsc_t * dsc);
static lv_result_t decode_indexed_line(lv_color_format_t color_format, const lv_color32_t * palette, int32_t x,
                                       int32_t w_px, const uint8_t * in, lv_color32_t * out);
static lv_result_t decode_compressed(lv_image_decoder_t * decoder, lv_image_decoder_dsc_t * dsc);
#if LV_BIN_DECODER_RAM_LOAD
    static lv_result_t load_decompressed(lv_image_decoder_dsc_t * dsc);
#endif

static lv_fs_res_t fs_read_file_at(lv_fs_file_t * f, uint32_t pos, void * buff, uint32_t btr, uint32_t * br);
#if LV_BIN_DECODER_RAM_LOAD
static lv_fs_res_t fs_read_rows_at(lv_fs_file_t * f, uint32_t pos, uint8_t * dest, uint32_t dest_stride,
                                   uint32_t src_stride, uint32_t row_bytes, uint32_t h);
#endif

static lv_result_t decompress_image(lv_image_decoder_dsc_t * dsc, const lv_image_compressed_t * compressed);
static const uint8_t * variable_data(const void * src, uint32_t * size);
static bool is_memory_src(lv_image_src_t src_type);

/**********************
 *  STATIC VARIABLES
 **********************/

/**********************
 *      MACROS
 **********************/

/**********************
 *   GLOBAL FUNCTIONS
 **********************/

/**
 * Initialize the lvgl binary image decoder module
 */
void lv_bin_decoder_init(void)
{
    lv_image_decoder_t * decoder;

    decoder = lv_image_decoder_create();
    if(decoder == NULL) {
        LV_LOG_WARN("Failed to create decoder");
        return;
    }

    lv_image_decoder_set_info_cb(decoder, lv_bin_decoder_info);
    lv_image_decoder_set_open_cb(decoder, lv_bin_decoder_open);
    lv_image_decoder_set_get_area_cb(decoder, lv_bin_decoder_get_area);
    lv_image_decoder_set_close_cb(decoder, lv_bin_decoder_close);

    decoder->name = DECODER_NAME;
}

lv_result_t lv_bin_decoder_info(lv_image_decoder_t * decoder, lv_image_decoder_dsc_t * dsc, lv_image_header_t * header)
{
    LV_CHECK_ARG(dsc != NULL, return LV_RESULT_INVALID);
    LV_CHECK_ARG(header != NULL, return LV_RESULT_INVALID);

    /*check it even if unused as it might be required in the future*/
    LV_CHECK_ARG(decoder != NULL, return LV_RESULT_INVALID);
    LV_UNUSED(decoder);

    const void * src = dsc->src;
    lv_image_src_t src_type = dsc->src_type;

    if(src_type == LV_IMAGE_SRC_DRAW_BUF) {
        *header = *lv_draw_buf_get_header(src);
    }
    else if(src_type == LV_IMAGE_SRC_VARIABLE) {
        const lv_image_dsc_t * image = src;
        lv_memcpy(header, &image->header, sizeof(lv_image_header_t));
    }
    else if(src_type == LV_IMAGE_SRC_FILE) {
        /*Support only "*.bin" files*/
        if(lv_strcmp(lv_fs_get_ext(src), "bin")) return LV_RESULT_INVALID;

        lv_fs_res_t res;
        uint32_t rn;
        res = lv_fs_read(&dsc->file, header, sizeof(lv_image_header_t), &rn);

        if(res != LV_FS_RES_OK || rn != sizeof(lv_image_header_t)) {
            LV_LOG_WARN("Read file header failed: %d with len: %" LV_PRIu32 ", expected: %zu", res, rn, sizeof(lv_image_header_t));
            return LV_RESULT_INVALID;
        }

        /**
         * @todo
         * This is a temp backward compatibility solution after adding
         * magic in image header.
         */
        if(header->magic != LV_IMAGE_HEADER_MAGIC) {
            LV_LOG_WARN("Legacy bin image detected: %s", (char *)src);
            header->cf = header->magic;
            header->magic = LV_IMAGE_HEADER_MAGIC;
        }

        uint32_t min_stride = ((uint32_t)header->w * lv_color_format_get_bpp(header->cf) + 7) >> 3;
        /*header->stride is max 16bits*/
        const uint32_t max_stride = 0xFFFF;
        if(min_stride > max_stride) {
            LV_LOG_WARN("Image too wide: %" LV_PRIu32 " bytes per row, the header's stride holds at most %" LV_PRIu32, min_stride,
                        max_stride);
            return LV_RESULT_INVALID;
        }

        /*Every reader walks `w` pixels per row, so a row can't be shorter than that */
        if(header->stride != LV_STRIDE_AUTO && header->stride < min_stride) {
            LV_LOG_WARN("Stride too small: %" LV_PRIu32 ", min: %" LV_PRIu32, (uint32_t)header->stride, min_stride);
            return LV_RESULT_INVALID;
        }
    }
    else if(src_type == LV_IMAGE_SRC_SYMBOL) {
        /*The size depend on the font but it is unknown here. It should be handled outside of the
         *function*/
        header->w = 1;
        header->h = 1;
        /*Symbols always have transparent parts. Important because of cover check in the draw
         *function. The actual value doesn't matter because lv_draw_label will draw it*/
        header->cf = LV_COLOR_FORMAT_A8;
    }
    else {
        LV_LOG_WARN("Image get info found unknown src type");
        return LV_RESULT_INVALID;
    }

    if(header->cf == LV_COLOR_FORMAT_UNKNOWN) {
        LV_LOG_WARN("Image color format is unknown");
        return LV_RESULT_INVALID;
    }

    /*For backward compatibility, all images are not premultiplied for now.*/
    if(header->magic != LV_IMAGE_HEADER_MAGIC && header->magic != LV_DRAW_BUF_HEADER_MAGIC) {
        header->flags &= ~LV_IMAGE_FLAGS_PREMULTIPLIED;
    }

    return LV_RESULT_OK;
}

lv_result_t lv_bin_decoder_open(lv_image_decoder_t * decoder, lv_image_decoder_dsc_t * dsc,
                                const lv_draw_buf_interface_t * ifc)
{
    LV_UNUSED(decoder);
    LV_CHECK_ARG(dsc != NULL, return LV_RESULT_INVALID);
    LV_CHECK_ARG(ifc != NULL, return LV_RESULT_INVALID);

    dsc->draw_buf_ifc = ifc;

    lv_result_t res = LV_RESULT_INVALID;
    lv_fs_res_t fs_res = LV_FS_RES_UNKNOWN;
    bool use_directly = false; /*If the image is already decoded and can be used directly*/
    bool mapped = false;

    /*Open the file if it's a file*/
    if(dsc->src_type == LV_IMAGE_SRC_FILE) {
        /*Support only "*.bin" files*/
        if(lv_strcmp(lv_fs_get_ext(dsc->src), "bin")) return LV_RESULT_INVALID;

        /*If the file was open successfully save the file descriptor*/
        decoder_data_t * decoder_data = get_decoder_data(dsc);
        if(decoder_data == NULL) {
            return LV_RESULT_INVALID;
        }

        dsc->user_data = decoder_data;
        lv_fs_file_t * f = lv_malloc(sizeof(*f));
        if(f == NULL) {
            free_decoder_data(dsc);
            return LV_RESULT_INVALID;
        }

        fs_res = lv_fs_open(f, dsc->src, LV_FS_MODE_RD);
        if(fs_res != LV_FS_RES_OK) {
            LV_LOG_WARN("Open file failed: %d", fs_res);
            lv_free(f);
            free_decoder_data(dsc);
            return LV_RESULT_INVALID;
        }

        decoder_data->f = f;    /*Now free_decoder_data will take care of the file*/
        if(map_image(f, &dsc->header, &decoder_data->mapped_dsc) != LV_RESULT_OK) {
            free_decoder_data(dsc);
            return LV_RESULT_INVALID;
        }
        mapped = decoder_data->mapped_dsc.data != NULL;
        if(!mapped) {
            lv_color_format_t cf = dsc->header.cf;

            if(dsc->header.flags & LV_IMAGE_FLAGS_COMPRESSED) {
                res = decode_compressed(decoder, dsc);
            }
            else if(LV_COLOR_FORMAT_IS_INDEXED(cf)) {
                if(dsc->args.use_indexed) {
                    /*Palette for indexed image and whole image of A8 image are always loaded to RAM for simplicity*/
                    res = load_indexed(decoder, dsc);
                }
                else {
                    res = decode_indexed(decoder, dsc);
                }
            }
            else if(LV_COLOR_FORMAT_IS_ALPHA_ONLY(cf)) {
                res = decode_alpha_only(decoder, dsc);
            }
#if LV_BIN_DECODER_RAM_LOAD
            else if(cf == LV_COLOR_FORMAT_ARGB8888      \
                    || cf == LV_COLOR_FORMAT_XRGB8888   \
                    || cf == LV_COLOR_FORMAT_RGB888     \
                    || cf == LV_COLOR_FORMAT_RGB565     \
                    || cf == LV_COLOR_FORMAT_RGB565_SWAPPED     \
                    || cf == LV_COLOR_FORMAT_RGB565A8   \
                    || cf == LV_COLOR_FORMAT_ARGB8565) {
                res = decode_rgb(decoder, dsc);
            }
#else
            else {
                /* decode them in get_area_cb */
                res = LV_RESULT_OK;
            }
#endif
        }
    }

    if(is_memory_src(dsc->src_type) || mapped) {
        lv_color_format_t cf;
        if(dsc->src_type == LV_IMAGE_SRC_DRAW_BUF) {
            cf = lv_draw_buf_get_header(dsc->src)->cf;
        }
        else {
            const lv_image_dsc_t * image = mapped ? mapped_image(dsc) : dsc->src;
            /*The variables should have valid data*/
            if(image->data == NULL) return LV_RESULT_INVALID;
            cf = image->header.cf;
        }
        if(dsc->header.flags & LV_IMAGE_FLAGS_COMPRESSED) {
            res = decode_compressed(decoder, dsc);
        }
        else if(LV_COLOR_FORMAT_IS_INDEXED(cf)) {
            /*Need decoder data to store converted image*/
            decoder_data_t * decoder_data = get_decoder_data(dsc);
            if(decoder_data == NULL) {
                return LV_RESULT_INVALID;
            }

            if(dsc->args.use_indexed) {
                /*Palette for indexed image and whole image of A8 image are always loaded to RAM for simplicity*/
                res = load_indexed(decoder, dsc);
                use_directly = true; /*If draw unit supports indexed image, it can be used directly.*/
            }
            else {
                res = decode_indexed(decoder, dsc);
            }
        }
        else if(LV_COLOR_FORMAT_IS_ALPHA_ONLY(cf) && cf != LV_COLOR_FORMAT_A8) {
            /*Alpha only image will need decoder data to store pointer to decoded image, to free it when decoder closes*/
            decoder_data_t * decoder_data = get_decoder_data(dsc);
            if(decoder_data == NULL) {
                return LV_RESULT_INVALID;
            }

            res = decode_alpha_only(decoder, dsc);
        }
        else {
            /*In case of uncompressed formats the image stored in the ROM/RAM.
             *So simply give its pointer*/

            decoder_data_t * decoder_data = get_decoder_data(dsc);
            lv_draw_buf_t * decoded;
            if(dsc->src_type == LV_IMAGE_SRC_DRAW_BUF) {
                decoded = (lv_draw_buf_t *)dsc->src;
                res = LV_RESULT_OK;
            }
            else {
                decoded = import_c_array(mapped ? mapped_image(dsc) : (const lv_image_dsc_t *)dsc->src, ifc);
                decoder_data->c_array = decoded;
                res = decoded ? LV_RESULT_OK : LV_RESULT_INVALID;
            }

            if(res == LV_RESULT_OK) {
                dsc->decoded = decoded;
                use_directly = true; /*A variable image that can be used directly.*/
            }
        }
    }

    if(res != LV_RESULT_OK) {
        free_decoder_data(dsc);
        return res;
    }

    if(dsc->decoded == NULL) return LV_RESULT_OK; /*Need to read via get_area_cb*/

    lv_draw_buf_t * decoded = (lv_draw_buf_t *)dsc->decoded;
    if(dsc->header.flags & LV_IMAGE_FLAGS_PREMULTIPLIED) {
        lv_draw_buf_set_flag(decoded, LV_IMAGE_FLAGS_PREMULTIPLIED);
    }

    lv_draw_buf_t * adjusted = lv_image_decoder_post_process(dsc, decoded);
    if(adjusted == NULL) {
        free_decoder_data(dsc);
        return LV_RESULT_INVALID;
    }

    /*The adjusted draw buffer is newly allocated.*/
    if(adjusted != decoded) {
        use_directly = false; /*Cannot use original image directly*/
        free_decoder_data(dsc);
        decoder_data_t * decoder_data = get_decoder_data(dsc);
        decoder_data->decoded = adjusted; /*Now this new buffer need to be free'd on decoder close*/
    }
    dsc->decoded = adjusted;

    /* Copy user flags to the decoded image */
    if(dsc->header.flags & LV_IMAGE_FLAGS_USER_MASK) {
        lv_draw_buf_set_flag((lv_draw_buf_t *)dsc->decoded, dsc->header.flags & LV_IMAGE_FLAGS_USER_MASK);
    }

    /*Do not put image to cache if it can be used directly.*/
    if(use_directly || dsc->args.no_cache) {
        if(dsc->args.flush_cache && use_directly) {
            dsc->args.flush_cache = false;
        }
        return LV_RESULT_OK;
    }

    /*If the image cache is disabled, just return the decoded image*/
    if(!lv_image_cache_is_enabled()) return LV_RESULT_OK;

    /*Add it to cache*/
    lv_image_cache_data_t search_key;
    search_key.src_type = dsc->src_type;
    search_key.src = dsc->src;
    search_key.slot.size = lv_draw_buf_calculate_size(dsc->decoded->header.h,
                                                      dsc->decoded->header.cf,
                                                      dsc->decoded->header.stride);

    lv_cache_entry_t * cache_entry = lv_image_decoder_add_to_cache(decoder, &search_key, ifc, dsc->decoded,
                                                                   dsc->user_data);
    if(cache_entry == NULL) {
        free_decoder_data(dsc);
        return LV_RESULT_INVALID;
    }
    dsc->cache_entry = cache_entry;
    decoder_data_t * decoder_data = get_decoder_data(dsc);
    decoder_data->decoded = NULL; /*Cache will take care of it*/

    return LV_RESULT_OK;
}

void lv_bin_decoder_close(lv_image_decoder_t * decoder, lv_image_decoder_dsc_t * dsc)
{
    LV_CHECK_ARG(dsc != NULL, return);
    LV_UNUSED(decoder);

    decoder_data_t * decoder_data = dsc->user_data;
    if(decoder_data && decoder_data->decoded_partial) {
        lv_draw_buf_destroy(decoder_data->decoded_partial);
        decoder_data->decoded_partial = NULL;
    }

    free_decoder_data(dsc);
}

lv_draw_buf_t * lv_bin_decoder_decompress(const void * src, lv_image_src_t src_type, const lv_image_header_t * header)
{
#if LV_BIN_DECODER_RAM_LOAD
    if(src == NULL || header == NULL) return NULL;

    /*Decoders that rewrite dsc->header (e.g. VG-Lite) can't be used here, so work on a private dsc*/
    lv_image_decoder_dsc_t dsc;
    lv_memzero(&dsc, sizeof(dsc));
    dsc.src = src;
    dsc.src_type = src_type;
    dsc.header = *header;
    /*The raw decompressed data is only read by the CPU (the caller converts it if needed)*/
    dsc.draw_buf_ifc = lv_draw_buf_get_cpu_interface();

    decoder_data_t * decoder_data = get_decoder_data(&dsc);
    if(decoder_data == NULL) return NULL;

    lv_draw_buf_t * decompressed = NULL;
    bool opened = true;

    if(src_type == LV_IMAGE_SRC_FILE) {
        lv_fs_file_t * f = lv_malloc(sizeof(*f));
        if(f == NULL) {
            LV_LOG_WARN("No memory for file %s", (const char *)src);
            opened = false;
        }
        else {
            lv_fs_res_t fs_res = lv_fs_open(f, src, LV_FS_MODE_RD);
            if(fs_res != LV_FS_RES_OK) {
                LV_LOG_WARN("Open file %s failed: %d", (const char *)src, fs_res);
                lv_free(f);
                opened = false;
            }
            else {
                decoder_data->f = f;
            }
        }
    }

    if(opened && load_decompressed(&dsc) == LV_RESULT_OK) {
        decompressed = decoder_data->decompressed;
        decoder_data->decompressed = NULL;
    }

    free_decoder_data(&dsc);
    return decompressed;
#else
    LV_UNUSED(src);
    LV_UNUSED(src_type);
    LV_UNUSED(header);
    LV_LOG_WARN_ONCE("Need LV_BIN_DECODER_RAM_LOAD to be enabled");
    return NULL;
#endif
}

lv_result_t lv_bin_decoder_get_area(lv_image_decoder_t * decoder, lv_image_decoder_dsc_t * dsc,
                                    const lv_draw_buf_interface_t * ifc, const lv_area_t * full_area,
                                    lv_area_t * decoded_area)
{
    LV_CHECK_ARG(dsc != NULL, return LV_RESULT_INVALID);
    LV_CHECK_ARG(ifc != NULL, return LV_RESULT_INVALID);
    LV_CHECK_ARG(full_area != NULL, return LV_RESULT_INVALID);
    LV_CHECK_ARG(decoded_area != NULL, return LV_RESULT_INVALID);

    LV_UNUSED(decoder);
    lv_color_format_t cf = dsc->header.cf;
    LV_CHECK_ARG_FORMAT_MSG(
        LV_COLOR_FORMAT_IS_INDEXED(cf)
        || cf == LV_COLOR_FORMAT_ARGB8888
        || cf == LV_COLOR_FORMAT_XRGB8888
        || cf == LV_COLOR_FORMAT_RGB888
        || cf == LV_COLOR_FORMAT_RGB565
        || cf == LV_COLOR_FORMAT_RGB565_SWAPPED
        || cf == LV_COLOR_FORMAT_ARGB8565
        || cf == LV_COLOR_FORMAT_RGB565A8,
        return LV_RESULT_INVALID, "Unsupported color format 0x%02x", cf);

    const bool in_memory = src_in_memory(dsc);
    LV_CHECK_ARG_MSG(!in_memory || LV_COLOR_FORMAT_IS_INDEXED(cf), return LV_RESULT_INVALID,
                     "Only indexed images in memory are decoded by area, the others are used directly");

    LV_CHECK_ARG_MSG(full_area->x1 >= 0 && full_area->x2 < (int32_t)dsc->header.w && full_area->y1 >= 0 &&
                     full_area->y2 < (int32_t)dsc->header.h, return LV_RESULT_INVALID, "Area outside image bounds");
    LV_CHECK_ARG_MSG(dsc->user_data, return LV_RESULT_INVALID, "decoder data unavailable");

    lv_fs_res_t res = LV_FS_RES_UNKNOWN;
    decoder_data_t * decoder_data = dsc->user_data;
    lv_fs_file_t * f = decoder_data->f;
    uint32_t bpp = lv_color_format_get_bpp(cf);
    int32_t w_px = lv_area_get_width(full_area);
    uint8_t * img_data = NULL;
    lv_draw_buf_t * decoded = NULL;
    uint32_t offset = in_memory ? 0 : sizeof(lv_image_header_t);   /*Skip the image header*/

    /*We only support read line by line for now*/
    if(decoded_area->y1 == LV_COORD_MIN) {
        /*Indexed image is converted to ARGB888*/
        lv_color_format_t cf_decoded = LV_COLOR_FORMAT_IS_INDEXED(cf) ? LV_COLOR_FORMAT_ARGB8888 : cf;

        decoded = lv_draw_buf_reshape(decoder_data->decoded_partial, cf_decoded, w_px, 1, LV_STRIDE_AUTO);
        if(decoded == NULL) {
            if(decoder_data->decoded_partial != NULL) {
                lv_draw_buf_destroy(decoder_data->decoded_partial);
                decoder_data->decoded_partial = NULL;
            }
            decoded = lv_draw_buf_create_image(ifc, w_px, 1, cf_decoded);
            if(decoded == NULL) return LV_RESULT_INVALID;
            decoder_data->decoded_partial = decoded; /*Free on decoder close*/
        }
        *decoded_area = *full_area;
        decoded_area->y2 = decoded_area->y1;
    }
    else {
        decoded_area->y1++;
        decoded_area->y2++;
        decoded = decoder_data->decoded_partial; /*Already allocated*/
    }

    if(decoded_area->y1 > full_area->y2) {
        return LV_RESULT_INVALID;
    }

    lv_draw_buf_mapping_t mapping;
    if(lv_draw_buf_map(decoded, NULL, LV_DRAW_BUF_ACCESS_WRITE, &mapping) != LV_RESULT_OK) {
        return LV_RESULT_INVALID;
    }
    img_data = mapping.data; /*Get the buffer to operate on*/
    lv_result_t result = LV_RESULT_INVALID;

    if(LV_COLOR_FORMAT_IS_INDEXED(cf)) {
        int32_t x_fraction = decoded_area->x1 % (8 / bpp);
        uint32_t len = (w_px * bpp + 7) / 8 + 1; /*10px for 1bpp may across 3bytes*/
        uint8_t * buf = NULL;

        offset += dsc->palette_size * 4; /*Skip palette*/
        offset += decoded_area->y1 * dsc->header.stride;
        offset += decoded_area->x1 * bpp / 8; /*Move to x1*/
        if(in_memory) {
            const uint8_t * data = src_data(dsc, NULL);
            if(data == NULL) goto unmap;
            buf = (void *)(data + offset);
        }
        else {
            buf = lv_malloc(len);
            LV_ASSERT_NULL(buf);
            if(buf == NULL)
                goto unmap;

            res = fs_read_file_at(f, offset, buf, len, NULL);
            if(res != LV_FS_RES_OK) {
                lv_free(buf);
                goto unmap;
            }
        }

        decode_indexed_line(cf, dsc->palette, x_fraction, w_px, buf, (lv_color32_t *)img_data);

        if(!in_memory) lv_free((void *)buf);

        dsc->decoded = decoded; /*Return decoded image*/
        result = LV_RESULT_OK;
        goto unmap;
    }

    if(cf == LV_COLOR_FORMAT_ARGB8888 || cf == LV_COLOR_FORMAT_XRGB8888 || cf == LV_COLOR_FORMAT_RGB888
       || cf == LV_COLOR_FORMAT_RGB565 || cf == LV_COLOR_FORMAT_RGB565_SWAPPED || cf == LV_COLOR_FORMAT_ARGB8565) {
        uint32_t len = (w_px * bpp) / 8;
        offset += decoded_area->y1 * dsc->header.stride;
        offset += decoded_area->x1 * bpp / 8; /*Move to x1*/
        res = fs_read_file_at(f, offset, img_data, len, NULL);
        if(res != LV_FS_RES_OK) {
            goto unmap;
        }

        dsc->decoded = decoded; /*Return decoded image*/
        result = LV_RESULT_OK;
        goto unmap;
    }

    if(cf == LV_COLOR_FORMAT_RGB565A8) {
        bpp = 16; /* RGB565 + A8 mask*/
        uint32_t len = decoded->header.stride;
        offset += decoded_area->y1 * dsc->header.stride; /*Move to y1*/
        offset += decoded_area->x1 * bpp / 8; /*Move to x1*/
        res = fs_read_file_at(f, offset, img_data, len, NULL);
        if(res != LV_FS_RES_OK) {
            goto unmap;
        }

        /*Now the A8 mask*/
        offset = sizeof(lv_image_header_t);
        offset += dsc->header.h * dsc->header.stride; /*Move to A8 map*/
        offset += decoded_area->y1 * (dsc->header.stride / 2); /*Move to y1*/
        offset += decoded_area->x1 * 1; /*Move to x1*/
        res = fs_read_file_at(f, offset, img_data + len, w_px * 1, NULL);
        if(res != LV_FS_RES_OK) {
            goto unmap;
        }

        dsc->decoded = decoded; /*Return decoded image*/
        result = LV_RESULT_OK;
    }

unmap:
    lv_draw_buf_unmap(&mapping);
    return result;
}

/**********************
 *   STATIC FUNCTIONS
 **********************/

static decoder_data_t * get_decoder_data(lv_image_decoder_dsc_t * dsc)
{
    LV_ASSERT(dsc != NULL);
    decoder_data_t * data = dsc->user_data;
    if(data == NULL) {
        data = lv_malloc_zeroed(sizeof(decoder_data_t));
        LV_ASSERT_MALLOC(data);
        if(data == NULL) {
            LV_LOG_ERROR("Out of memory");
            return NULL;
        }

        dsc->user_data = data;
    }

    return data;
}

static void free_decoder_data(lv_image_decoder_dsc_t * dsc)
{
    LV_ASSERT(dsc != NULL);
    decoder_data_t * decoder_data = dsc->user_data;
    if(decoder_data == NULL) return;

    /*Destroy it before the unmap: it can use the mapped memory*/
    lv_draw_buf_destroy(decoder_data->c_array);

    if(decoder_data->f) {
        lv_fs_unmap(decoder_data->f, decoder_data->mapped_dsc.data,
                    decoder_data->mapped_dsc.data_size);
        decoder_data->mapped_dsc.data = NULL;

        lv_fs_close(decoder_data->f);
        lv_free(decoder_data->f);
    }

    if(decoder_data->decoded) lv_draw_buf_destroy(decoder_data->decoded);
    if(decoder_data->decompressed) lv_draw_buf_destroy(decoder_data->decompressed);
    lv_free(decoder_data->palette);
    lv_free(decoder_data);
    dsc->user_data = NULL;
}

/**
 * Wrap a C-array image in a read-only draw buffer, so it's used where it is.
 * @param image     the image
 * @param ifc       the interface to import it with
 * @return          the draw buffer, or NULL if the interface can't use the image's memory
 */
static lv_draw_buf_t * import_c_array(const lv_image_dsc_t * image, const lv_draw_buf_interface_t * ifc)
{
    LV_PROFILER_DECODER_BEGIN;
    /*An image without a stride is in the LVGL v8 format, with packed rows*/
    uint32_t stride = image->header.stride;
    if(stride == 0) {
        stride = (image->header.w * lv_color_format_get_bpp(image->header.cf) + 7) >> 3;
    }

    lv_draw_buf_t * draw_buf = lv_draw_buf_import(ifc, (void *)image->data,
                                                  image->data_size, image->header.w, image->header.h,
                                                  image->header.cf, stride, LV_DRAW_BUF_IMPORT_FLAG_READ_ONLY);
    if(draw_buf == NULL) {
        LV_PROFILER_DECODER_END;
        return NULL;
    }

    /*Keep what the flags say about the pixels (e.g. premultiplied), but the memory is the image's, never written*/
    lv_draw_buf_set_flag(draw_buf, image->header.flags);
    LV_PROFILER_DECODER_END;
    return draw_buf;
}

static lv_result_t decode_indexed(lv_image_decoder_t * decoder, lv_image_decoder_dsc_t * dsc)
{
    LV_UNUSED(decoder); /*Unused*/
    LV_ASSERT(dsc != NULL);
    lv_fs_res_t res;
    uint32_t rn;
    decoder_data_t * decoder_data = dsc->user_data;
    lv_fs_file_t * f = decoder_data->f;
    lv_color_format_t cf = dsc->header.cf;
    uint32_t palette_len = sizeof(lv_color32_t) * LV_COLOR_INDEXED_PALETTE_SIZE(cf);
    const lv_color32_t * palette;
    const uint8_t * indexed_data = NULL;
    uint8_t * indexed_file_data = NULL;  /*The file's pixels, read in for the conversion*/
    lv_draw_buf_mapping_t indexed_mapping = {0};
    uint32_t stride = dsc->header.stride;
    uint32_t src_stride = dsc->header.stride;  /*Between the rows of `indexed_data`*/
    const bool in_memory = src_in_memory(dsc);

    bool is_compressed = dsc->header.flags & LV_IMAGE_FLAGS_COMPRESSED;
    if(is_compressed) {
        if(lv_draw_buf_map(decoder_data->decompressed, NULL, LV_DRAW_BUF_ACCESS_READ, &indexed_mapping) != LV_RESULT_OK) {
            return LV_RESULT_INVALID;
        }
        src_stride = indexed_mapping.stride;
        palette = indexed_mapping.palette;
        indexed_data = indexed_mapping.data;
    }
    else if(in_memory) {
        const uint8_t * data = src_data(dsc, NULL);
        if(data == NULL) {
            return LV_RESULT_INVALID;
        }
        palette = (lv_color32_t *)data;
        indexed_data = data + palette_len;
    }
    else if(dsc->src_type == LV_IMAGE_SRC_FILE) {
        /*read palette for indexed image*/
        palette = lv_malloc(palette_len);
        LV_ASSERT_MALLOC(palette);
        if(palette == NULL) {
            LV_LOG_ERROR("Out of memory");
            return LV_RESULT_INVALID;
        }

        res = fs_read_file_at(f, sizeof(lv_image_header_t), (uint8_t *)palette, palette_len, &rn);
        if(res != LV_FS_RES_OK || rn != palette_len) {
            LV_LOG_WARN("Read palette failed: %d, with len: %" LV_PRIu32 ", expected: %" LV_PRIu32, res, rn, palette_len);
            lv_free((void *)palette);
            return LV_RESULT_INVALID;
        }

        decoder_data->palette = (void *)palette; /*Need to free when decoder closes*/

#if LV_BIN_DECODER_RAM_LOAD
        uint32_t data_len = stride * dsc->header.h;
        indexed_file_data = lv_malloc(data_len);
        LV_ASSERT_MALLOC(indexed_file_data);
        if(indexed_file_data == NULL) {
            LV_LOG_ERROR("Out of memory");
            goto exit_with_buf;
        }
        indexed_data = indexed_file_data;

        uint32_t data_offset = sizeof(lv_image_header_t) + palette_len;
        res = fs_read_file_at(f, data_offset, (uint8_t *)indexed_data, data_len, &rn);
        if(res != LV_FS_RES_OK || rn != data_len) {
            LV_LOG_WARN("Read indexed image failed: %d, with len: %" LV_PRIu32 ", expected: %" LV_PRIu32, res, rn, data_len);
            goto exit_with_buf;
        }
#endif
    }
    else {
        return LV_RESULT_INVALID;
    }

    dsc->palette = palette;
    dsc->palette_size = LV_COLOR_INDEXED_PALETTE_SIZE(cf);

#if LV_BIN_DECODER_RAM_LOAD
    /*Convert to ARGB8888, since sw renderer cannot render it directly even it's in RAM*/
    lv_draw_buf_t * decoded = lv_draw_buf_create_image(dsc->draw_buf_ifc, dsc->header.w,
                                                       dsc->header.h, LV_COLOR_FORMAT_ARGB8888);
    if(decoded == NULL) {
        LV_LOG_ERROR("No memory for indexed image");
        goto exit_with_buf;
    }

    lv_draw_buf_mapping_t mapping;
    if(lv_draw_buf_map(decoded, NULL, LV_DRAW_BUF_ACCESS_WRITE, &mapping) != LV_RESULT_OK) {
        lv_draw_buf_destroy(decoded);
        goto exit_with_buf;
    }

    const uint8_t * in = indexed_data;
    uint8_t * out = mapping.data;
    for(uint32_t y = 0; y < dsc->header.h; y++) {
        decode_indexed_line(cf, dsc->palette, 0, dsc->header.w, in, (lv_color32_t *)out);
        in += src_stride;
        out += mapping.stride;
    }
    lv_draw_buf_unmap(&mapping);
    lv_draw_buf_unmap(&indexed_mapping);

    dsc->decoded = decoded;
    decoder_data->decoded = decoded; /*Free when decoder closes*/
    if(!in_memory && dsc->src_type == LV_IMAGE_SRC_FILE && !is_compressed) {
        decoder_data->palette = (void *)palette; /*Free decoder data on close*/
        lv_free(indexed_file_data);
    }

    return LV_RESULT_OK;
exit_with_buf:
    lv_draw_buf_unmap(&indexed_mapping);
    if(!in_memory && dsc->src_type == LV_IMAGE_SRC_FILE && !is_compressed) {
        lv_free((void *)palette);
        decoder_data->palette = NULL;
    }

    lv_free(indexed_file_data);
    return LV_RESULT_INVALID;
#else
    lv_draw_buf_unmap(&indexed_mapping);
    LV_UNUSED(in_memory);
    LV_UNUSED(stride);
    LV_UNUSED(src_stride);
    LV_UNUSED(indexed_data);
    LV_UNUSED(indexed_file_data);
    /*It needs to be read by get_area_cb later*/
    return LV_RESULT_OK;
#endif
}

static lv_result_t load_indexed(lv_image_decoder_t * decoder, lv_image_decoder_dsc_t * dsc)
{
#if LV_BIN_DECODER_RAM_LOAD == 0
    LV_UNUSED(decoder); /*Unused*/
    LV_UNUSED(dsc); /*Unused*/
    LV_LOG_ERROR("LV_BIN_DECODER_RAM_LOAD is disabled");
    return LV_RESULT_INVALID;
#else

    LV_UNUSED(decoder); /*Unused*/
    LV_ASSERT(dsc != NULL);

    lv_fs_res_t res;
    uint32_t rn;
    decoder_data_t * decoder_data = dsc->user_data;

    if(dsc->header.flags & LV_IMAGE_FLAGS_COMPRESSED) {
        /*The decompressed image is already loaded to RAM*/
        dsc->decoded = decoder_data->decompressed;

        /*Transfer ownership to decoded pointer because it's the final data we use.*/
        decoder_data->decoded = decoder_data->decompressed;
        decoder_data->decompressed = NULL;
        return LV_RESULT_OK;
    }

    if(src_in_memory(dsc)) {
        lv_draw_buf_t * decoded;
        const lv_image_dsc_t * image = mapped_image(dsc);
        if(dsc->src_type == LV_IMAGE_SRC_DRAW_BUF) {
            decoded = (lv_draw_buf_t *)dsc->src;
        }
        else {
            decoded = import_c_array(image ? image : (const lv_image_dsc_t *)dsc->src, dsc->draw_buf_ifc);
            if(decoded == NULL) {
                return LV_RESULT_INVALID;
            }
            decoder_data->c_array = decoded;
        }

        dsc->decoded = decoded;
        return LV_RESULT_OK;
    }

    if(dsc->src_type == LV_IMAGE_SRC_FILE) {
        lv_color_format_t cf = dsc->header.cf;
        lv_fs_file_t * f = decoder_data->f;
        lv_draw_buf_t * decoded = lv_draw_buf_create_image(dsc->draw_buf_ifc, dsc->header.w,
                                                           dsc->header.h, cf);
        if(decoded == NULL) {
            LV_LOG_ERROR("Draw buffer alloc failed");
            return LV_RESULT_INVALID;
        }

        lv_draw_buf_mapping_t mapping;
        if(lv_draw_buf_map(decoded, NULL, LV_DRAW_BUF_ACCESS_WRITE, &mapping) != LV_RESULT_OK) {
            lv_draw_buf_destroy(decoded);
            return LV_RESULT_INVALID;
        }

        uint32_t palette_len = sizeof(lv_color32_t) * LV_COLOR_INDEXED_PALETTE_SIZE(cf);
        res = fs_read_file_at(f, sizeof(lv_image_header_t), mapping.palette, palette_len, &rn);
        if(res != LV_FS_RES_OK || rn != palette_len) {
            LV_LOG_WARN("Read palette failed: %d, with len: %" LV_PRIu32 ", expected: %" LV_PRIu32, res, rn, palette_len);
            lv_draw_buf_unmap(&mapping);
            lv_draw_buf_destroy(decoded);
            return LV_RESULT_INVALID;
        }

        uint32_t row_bytes = (dsc->header.w * lv_color_format_get_bpp(cf) + 7) >> 3;
        uint32_t data_offset = sizeof(lv_image_header_t) + palette_len;
        res = fs_read_rows_at(f, data_offset, mapping.data, mapping.stride, dsc->header.stride, row_bytes,
                              dsc->header.h);
        lv_draw_buf_unmap(&mapping);
        if(res != LV_FS_RES_OK) {
            LV_LOG_WARN("Read indexed image failed: %d", res);
            lv_draw_buf_destroy(decoded);
            return LV_RESULT_INVALID;
        }

        decoder_data->decoded = decoded;
        dsc->decoded = decoded;
        return LV_RESULT_OK;
    }

    LV_LOG_ERROR("Unknown src type: %d", dsc->src_type);
    return LV_RESULT_INVALID;
#endif
}

#if LV_BIN_DECODER_RAM_LOAD
static lv_result_t decode_rgb(lv_image_decoder_t * decoder, lv_image_decoder_dsc_t * dsc)
{
    LV_UNUSED(decoder);
    LV_ASSERT(dsc != NULL);
    lv_fs_res_t res;
    decoder_data_t * decoder_data = dsc->user_data;
    lv_fs_file_t * f = decoder_data->f;
    lv_color_format_t cf = dsc->header.cf;

    lv_draw_buf_t * decoded = lv_draw_buf_create_image(dsc->draw_buf_ifc, dsc->header.w,
                                                       dsc->header.h, cf);
    if(decoded == NULL) {
        LV_LOG_ERROR("No memory for rgb file read");
        return LV_RESULT_INVALID;
    }

    lv_draw_buf_mapping_t mapping;
    if(lv_draw_buf_map(decoded, NULL, LV_DRAW_BUF_ACCESS_WRITE, &mapping) != LV_RESULT_OK) {
        lv_draw_buf_destroy(decoded);
        return LV_RESULT_INVALID;
    }

    uint32_t stride = dsc->header.stride;
    uint32_t h = dsc->header.h;
    uint32_t row_bytes = (dsc->header.w * lv_color_format_get_bpp(cf) + 7) >> 3;
    res = fs_read_rows_at(f, sizeof(lv_image_header_t), mapping.data, mapping.stride, stride, row_bytes, h);
    if(res == LV_FS_RES_OK && cf == LV_COLOR_FORMAT_RGB565A8) {
        /*The A8 mask follows the pixels, its rows half the stride*/
        res = fs_read_rows_at(f, sizeof(lv_image_header_t) + stride * h, mapping.alpha, mapping.stride / 2,
                              stride / 2, dsc->header.w, h);
    }
    lv_draw_buf_unmap(&mapping);
    if(res != LV_FS_RES_OK) {
        LV_LOG_WARN("Read rgb file failed: %d", res);
        lv_draw_buf_destroy(decoded);
        return LV_RESULT_INVALID;
    }

    dsc->decoded = decoded;
    decoder_data->decoded = decoded; /*Free when decoder closes*/
    return LV_RESULT_OK;
}
#endif

/**
 * Extend A1/2/4 to A8 with interpolation to reduce rounding error.
 */
static inline uint8_t bit_extend(uint8_t value, uint8_t bpp)
{
    if(value == 0) return 0;

    uint8_t res = value;
    uint8_t bpp_now = bpp;
    while(bpp_now < 8) {
        res |= value << (8 - bpp_now);
        bpp_now += bpp;
    };

    return res;
}

static lv_result_t decode_alpha_only(lv_image_decoder_t * decoder, lv_image_decoder_dsc_t * dsc)
{
    LV_UNUSED(decoder);
    LV_ASSERT(dsc != NULL);
    lv_fs_res_t res;
    uint32_t rn;
    decoder_data_t * decoder_data = dsc->user_data;
    uint8_t bpp = lv_color_format_get_bpp(dsc->header.cf);

    if(bpp == 0) {
        LV_LOG_ERROR("Error color format: %d", dsc->header.cf);
        return LV_RESULT_INVALID;
    }

    uint32_t w = dsc->header.w;
    uint32_t h = dsc->header.h;
    uint32_t src_stride = dsc->header.stride;
    uint32_t file_len = src_stride * h;

    lv_draw_buf_t * decoded = lv_draw_buf_create_image(dsc->draw_buf_ifc, w, h, LV_COLOR_FORMAT_A8);
    if(decoded == NULL) {
        LV_LOG_ERROR("Out of memory");
        return LV_RESULT_INVALID;
    }

    /*Get the source pixels: the decompressed buffer, the image's data, or the file read into memory*/
    const uint8_t * src = NULL;
    uint8_t * file_data = NULL;
    lv_draw_buf_mapping_t decompressed_mapping = {0};
    if(dsc->header.flags & LV_IMAGE_FLAGS_COMPRESSED) {
        if(lv_draw_buf_map(decoder_data->decompressed, NULL, LV_DRAW_BUF_ACCESS_READ,
                           &decompressed_mapping) != LV_RESULT_OK) {
            lv_draw_buf_destroy(decoded);
            return LV_RESULT_INVALID;
        }
        src = decompressed_mapping.data;
        src_stride = decompressed_mapping.stride;
    }
    else if(src_in_memory(dsc)) {
        src = src_data(dsc, NULL);
    }
    else if(dsc->src_type == LV_IMAGE_SRC_FILE) {
        file_data = lv_malloc(file_len);
        LV_ASSERT_MALLOC(file_data);
        if(file_data == NULL) {
            lv_draw_buf_destroy(decoded);
            return LV_RESULT_INVALID;
        }
        res = fs_read_file_at(decoder_data->f, sizeof(lv_image_header_t), file_data, file_len, &rn);
        if(res != LV_FS_RES_OK || rn != file_len) {
            LV_LOG_WARN("Read header failed: %d, with len: %" LV_PRIu32 ", expected: %" LV_PRIu32, res, rn, file_len);
            lv_free(file_data);
            lv_draw_buf_destroy(decoded);
            return LV_RESULT_INVALID;
        }
        src = file_data;
    }

    lv_draw_buf_mapping_t mapping;
    if(src == NULL || lv_draw_buf_map(decoded, NULL, LV_DRAW_BUF_ACCESS_WRITE, &mapping) != LV_RESULT_OK) {
        lv_draw_buf_unmap(&decompressed_mapping);
        lv_free(file_data);
        lv_draw_buf_destroy(decoded);
        return LV_RESULT_INVALID;
    }

    /*Convert A1/2/4 to A8, the first pixel of a byte in its most significant bits*/
    uint8_t mask = (1 << bpp) - 1;
    for(uint32_t y = 0; y < h; y++) {
        const uint8_t * in = src + y * src_stride;
        uint8_t * out = mapping.data + y * mapping.stride;
        if(bpp == 8) {
            lv_memcpy(out, in, w);
            continue;
        }
        for(uint32_t x = 0; x < w; x++) {
            uint32_t bit = x * bpp;
            /**
             * Rounding error:
             * Take bpp = 4 as example, alpha value of 0x0 to 0x0F should be
             * mapped to 0x00 to 0xFF. Using below equation will give us 0x00 to 0xF0
             * thus causes error. We can simply interpolate the value to fix it.
             *
             * Equation: *out = ((*in >> shift) & mask) << (8 - bpp);
             * Ideal: *out = ((*in >> shift) & mask) * 255 / ((1L << bpp) - 1)
             */
            uint8_t value = (in[bit / 8] >> (8 - bpp - bit % 8)) & mask;
            out[x] = bit_extend(value, bpp);
        }
    }
    lv_draw_buf_unmap(&decompressed_mapping);
    lv_free(file_data);
    lv_draw_buf_unmap(&mapping);

    decoder_data->decoded = decoded;
    dsc->decoded = decoded;
    return LV_RESULT_OK;
}

#if LV_BIN_DECODER_RAM_LOAD
/*Leaves the raw image data in decoder_data->decompressed*/
static lv_result_t load_decompressed(lv_image_decoder_dsc_t * dsc)
{
    uint32_t rn;
    uint32_t len;
    uint32_t compressed_len;
    LV_ASSERT(dsc != NULL);
    decoder_data_t * decoder_data = get_decoder_data(dsc);
    lv_result_t res;
    lv_fs_res_t fs_res;
    uint8_t * file_buf = NULL;

    if(decoder_data == NULL) {
        return LV_RESULT_INVALID;
    }

    lv_image_compressed_t * compressed = &decoder_data->compressed;

    lv_memzero(compressed, sizeof(lv_image_compressed_t));

    if(src_in_memory(dsc)) {
        const uint8_t * data = src_data(dsc, &compressed_len);
        if(data == NULL) {
            return LV_RESULT_INVALID;
        }
        if(compressed_len < COMPRESSED_HEADER_SIZE) {
            LV_LOG_WARN("Data too small to hold the compress header: %" LV_PRIu32, compressed_len);
            return LV_RESULT_INVALID;
        }

        /*Read compress header*/
        len = COMPRESSED_HEADER_SIZE;
        compressed_len -= len;
        lv_memcpy(compressed, data, len);
        compressed->data = data + len;
        if(compressed->compressed_size != compressed_len) {
            LV_LOG_WARN("Compressed size mismatch: %" LV_PRIu32" != %" LV_PRIu32, compressed->compressed_size, compressed_len);
            return LV_RESULT_INVALID;
        }
    }
    else if(dsc->src_type == LV_IMAGE_SRC_FILE) {
        lv_fs_file_t * f = decoder_data->f;

        if(lv_fs_seek(f, 0, LV_FS_SEEK_END) != LV_FS_RES_OK ||
           lv_fs_tell(f, &compressed_len) != LV_FS_RES_OK) {
            LV_LOG_WARN("Failed to get compressed file len");
            return LV_RESULT_INVALID;
        }

        if(compressed_len < sizeof(lv_image_header_t) + COMPRESSED_HEADER_SIZE) {
            LV_LOG_WARN("File too small to hold the compress header: %" LV_PRIu32, compressed_len);
            return LV_RESULT_INVALID;
        }
        compressed_len -= sizeof(lv_image_header_t);
        compressed_len -= COMPRESSED_HEADER_SIZE;

        /*Read compress header*/
        len = COMPRESSED_HEADER_SIZE;
        fs_res = fs_read_file_at(f, sizeof(lv_image_header_t), compressed, len, &rn);
        if(fs_res != LV_FS_RES_OK || rn != len) {
            LV_LOG_WARN("Read compressed header failed: %d, with len: %" LV_PRIu32 ", expected: %" LV_PRIu32, fs_res, rn, len);
            return LV_RESULT_INVALID;
        }

        if(compressed->compressed_size != compressed_len) {
            LV_LOG_WARN("Compressed size mismatch: %" LV_PRIu32" != %" LV_PRIu32, compressed->compressed_size, compressed_len);
            return LV_RESULT_INVALID;
        }

        file_buf = lv_malloc(compressed_len);
        if(file_buf == NULL) {
            LV_LOG_WARN("No memory for compressed file");
            return LV_RESULT_INVALID;

        }

        /*Continue to read the compressed data following compression header*/
        fs_res = lv_fs_read(f, file_buf, compressed_len, &rn);
        if(fs_res != LV_FS_RES_OK || rn != compressed_len) {
            LV_LOG_WARN("Read compressed file failed: %d, with len: %" LV_PRIu32 ", expected: %" LV_PRIu32, fs_res, rn,
                        compressed_len);
            lv_free(file_buf);
            return LV_RESULT_INVALID;
        }

        /*Decompress the image*/
        compressed->data = file_buf;
    }
    else {
        LV_LOG_WARN("Compressed image only support file or variable");
        return LV_RESULT_INVALID;
    }

    res = decompress_image(dsc, compressed);
    compressed->data = NULL; /*No need to store the data any more*/
    lv_free(file_buf);
    if(res != LV_RESULT_OK) {
        LV_LOG_WARN("Decompress failed");
        return LV_RESULT_INVALID;
    }

    return LV_RESULT_OK;
}
#endif

static lv_result_t decode_compressed(lv_image_decoder_t * decoder, lv_image_decoder_dsc_t * dsc)
{
#if LV_BIN_DECODER_RAM_LOAD
    decoder_data_t * decoder_data = get_decoder_data(dsc);
    if(decoder_data == NULL) {
        return LV_RESULT_INVALID;
    }

    lv_result_t res = load_decompressed(dsc);
    if(res != LV_RESULT_OK) {
        return res;
    }

    /*Depends on the cf, need to further decode image like an C-array image*/
    if(src_in_memory(dsc) && src_data(dsc, NULL) == NULL) {
        return LV_RESULT_INVALID;
    }

    lv_color_format_t cf = dsc->header.cf;
    if(LV_COLOR_FORMAT_IS_INDEXED(cf)) {
        if(dsc->args.use_indexed) res = load_indexed(decoder, dsc);
        else res = decode_indexed(decoder, dsc);
    }
    else if(LV_COLOR_FORMAT_IS_ALPHA_ONLY(cf)) {
        res = decode_alpha_only(decoder, dsc);
    }
    else {
        /*The decompressed data is the original image data.*/
        dsc->decoded = decoder_data->decompressed;

        /*Transfer ownership of decompressed to `decoded` since it can be used directly*/
        decoder_data->decoded = decoder_data->decompressed;
        decoder_data->decompressed = NULL;
        res = LV_RESULT_OK;
    }

    return res;
#else
    LV_UNUSED(decompress_image);
    LV_UNUSED(decoder);
    LV_UNUSED(dsc);
    LV_LOG_ERROR("Need LV_BIN_DECODER_RAM_LOAD to be enabled");
    return LV_RESULT_INVALID;
#endif
}

static lv_result_t decode_indexed_line_i1(const lv_color32_t * palette, int32_t x,
                                          int32_t w_px, const uint8_t * in, lv_color32_t * out)
{
    /*8 pixels per byte, MSB first (bit 7 is the left-most pixel)*/
    in += x >> 3;
    int32_t shift = 7 - (x & 0x7);

    int32_t i = 0;

    /*Head: consume the rest of the first byte so the main loop starts byte-aligned.
     *Skipped entirely when x is already byte-aligned (shift == 7).*/
    if(shift != 7) {
        uint8_t byte = *in++;
        while(shift >= 0 && i < w_px) {
            out[i++] = palette[(byte >> shift) & 0x1];
            shift--;
        }
    }

    /*Body: one full byte -> 8 pixels per iteration, fully unrolled.
     *No per-pixel branch or shift bookkeeping, so the compiler can pipeline it.*/
    for(; i + 8 <= w_px; i += 8) {
        uint8_t byte = *in++;
        out[i + 0] = palette[(byte >> 7) & 0x1];
        out[i + 1] = palette[(byte >> 6) & 0x1];
        out[i + 2] = palette[(byte >> 5) & 0x1];
        out[i + 3] = palette[(byte >> 4) & 0x1];
        out[i + 4] = palette[(byte >> 3) & 0x1];
        out[i + 5] = palette[(byte >> 2) & 0x1];
        out[i + 6] = palette[(byte >> 1) & 0x1];
        out[i + 7] = palette[(byte >> 0) & 0x1];
    }

    /*Tail: the remaining 1..7 pixels of the last partial byte.*/
    if(i < w_px) {
        uint8_t byte = *in;
        shift = 7;
        for(; i < w_px; i++) {
            out[i] = palette[(byte >> shift) & 0x1];
            shift--;
        }
    }

    return LV_RESULT_OK;
}


static lv_result_t decode_indexed_line_i2(const lv_color32_t * palette, int32_t x,
                                          int32_t w_px, const uint8_t * in, lv_color32_t * out)
{
    /*4 pixels per byte, MSB first: bits 6-7, 4-5, 2-3, 0-1.*/
    in += x >> 2;
    int32_t shift = 6 - 2 * (x & 0x3);

    int32_t i = 0;

    /*Head: consume the rest of the first byte so the main loop starts byte-aligned.
     *Skipped entirely when x is already byte-aligned (shift == 6).*/
    if(shift != 6) {
        uint8_t byte = *in++;
        while(shift >= 0 && i < w_px) {
            out[i++] = palette[(byte >> shift) & 0x3];
            shift -= 2;
        }
    }

    /*Body: one full byte -> 4 pixels per iteration, fully unrolled.*/
    for(; i + 4 <= w_px; i += 4) {
        uint8_t byte = *in++;
        out[i + 0] = palette[(byte >> 6) & 0x3];
        out[i + 1] = palette[(byte >> 4) & 0x3];
        out[i + 2] = palette[(byte >> 2) & 0x3];
        out[i + 3] = palette[(byte >> 0) & 0x3];
    }

    /*Tail: the remaining 1..3 pixels of the last partial byte.*/
    if(i < w_px) {
        uint8_t byte = *in;
        shift = 6;
        for(; i < w_px; i++) {
            out[i] = palette[(byte >> shift) & 0x3];
            shift -= 2;
        }
    }

    return LV_RESULT_OK;
}

static lv_result_t decode_indexed_line_i4(const lv_color32_t * palette, int32_t x,
                                          int32_t w_px, const uint8_t * in, lv_color32_t * out)
{
    /*2 pixels per byte: high nibble (bits 4-7) is the left pixel, low nibble (bits 0-3) the right.*/
    in += x >> 1;

    int32_t i = 0;

    /*Head: if x is odd we start mid-byte at the low nibble; consume it to byte-align.*/
    if((x & 0x1) && i < w_px) {
        out[i++] = palette[*in++ & 0x0F];
    }

    /*Body: one full byte -> 2 pixels per iteration, unrolled.*/
    for(; i + 2 <= w_px; i += 2) {
        uint8_t byte = *in++;
        out[i + 0] = palette[byte >> 4];
        out[i + 1] = palette[byte & 0x0F];
    }

    /*Tail: one pixel left -> high nibble of the last byte.*/
    if(i < w_px) {
        out[i] = palette[*in >> 4];
    }

    return LV_RESULT_OK;
}

static lv_result_t decode_indexed_line_i8(const lv_color32_t * palette, int32_t x,
                                          int32_t w_px, const uint8_t * in, lv_color32_t * out)
{
    LV_ASSERT(palette != NULL);
    LV_ASSERT(in != NULL);
    LV_ASSERT(out != NULL);
    in += x;

    for(int32_t i = 0; i < w_px; i++) {
        out[i] = palette[*in++];
    }

    return LV_RESULT_OK;
}

static lv_result_t decode_indexed_line(lv_color_format_t color_format, const lv_color32_t * palette, int32_t x,
                                       int32_t w_px, const uint8_t * in, lv_color32_t * out)
{
    switch(color_format) {
        case LV_COLOR_FORMAT_I1:
            return decode_indexed_line_i1(palette, x, w_px, in, out);
        case LV_COLOR_FORMAT_I2:
            return decode_indexed_line_i2(palette, x, w_px, in, out);
        case LV_COLOR_FORMAT_I4:
            return decode_indexed_line_i4(palette, x, w_px, in, out);
        case LV_COLOR_FORMAT_I8:
            return decode_indexed_line_i8(palette, x, w_px, in, out);
        default:
            return LV_RESULT_INVALID;
    }
}

static lv_fs_res_t fs_read_file_at(lv_fs_file_t * f, uint32_t pos, void * buff, uint32_t btr, uint32_t * br)
{
    LV_ASSERT(f != NULL);
    LV_ASSERT(buff != NULL);
    lv_fs_res_t res;
    if(br) *br = 0;

    res = lv_fs_seek(f, pos, LV_FS_SEEK_SET);
    if(res != LV_FS_RES_OK) {
        return res;
    }

    res |= lv_fs_read(f, buff, btr, br);
    if(res != LV_FS_RES_OK) {
        return res;
    }

    return LV_FS_RES_OK;
}

#if LV_BIN_DECODER_RAM_LOAD
/**
 * Read `h` rows of `row_bytes` from a file laid out with `src_stride` into rows `dest_stride` apart
 */
static lv_fs_res_t fs_read_rows_at(lv_fs_file_t * f, uint32_t pos, uint8_t * dest, uint32_t dest_stride,
                                   uint32_t src_stride, uint32_t row_bytes, uint32_t h)
{
    uint32_t rn;
    if(dest_stride == src_stride) {
        uint32_t len = src_stride * h;
        lv_fs_res_t res = fs_read_file_at(f, pos, dest, len, &rn);
        if(res != LV_FS_RES_OK) return res;
        return rn == len ? LV_FS_RES_OK : LV_FS_RES_UNKNOWN;
    }

    for(uint32_t y = 0; y < h; y++) {
        lv_fs_res_t res = fs_read_file_at(f, pos + y * src_stride, dest + y * dest_stride, row_bytes, &rn);
        if(res != LV_FS_RES_OK) return res;
        if(rn != row_bytes) return LV_FS_RES_UNKNOWN;
    }
    return LV_FS_RES_OK;
}
#endif

static lv_result_t decompress_image(lv_image_decoder_dsc_t * dsc, const lv_image_compressed_t * compressed)
{
    LV_ASSERT(dsc != NULL);
    LV_ASSERT(compressed != NULL);
    /* At least one compression method must be enabled */
#if (LV_USE_LZ4 || LV_USE_RLE)
    /* Check if the decompression method is enabled and valid */
    if(compressed->method == LV_IMAGE_COMPRESS_RLE) {
#if !LV_USE_RLE
        LV_LOG_WARN("RLE decompression is not enabled");
        return LV_RESULT_INVALID;
#endif
    }
    else if(compressed->method == LV_IMAGE_COMPRESS_LZ4) {
#if !LV_USE_LZ4
        LV_LOG_WARN("LZ4 decompression is not enabled");
        return LV_RESULT_INVALID;
#endif
    }
    else {
        LV_LOG_WARN("Unknown compression method: %" LV_PRIu32, (uint32_t)compressed->method);
        return LV_RESULT_INVALID;
    }

    /*Need to store decompressed data to decoder to free on close*/
    decoder_data_t * decoder_data = get_decoder_data(dsc);
    if(decoder_data == NULL) {
        return LV_RESULT_INVALID;
    }

    uint8_t * img_data;
    uint32_t out_len = compressed->decompressed_size;
    uint32_t input_len = compressed->compressed_size;
    uint32_t len = 0;

    /*For most formats it is the decoded image, so it comes from the interface the image is drawn with*/
    const lv_color_format_t cf = dsc->header.cf;
    lv_draw_buf_t * decompressed = lv_draw_buf_create_image(dsc->draw_buf_ifc, dsc->header.w, dsc->header.h, cf);
    if(decompressed == NULL) {
        LV_LOG_WARN("No memory for decompressed image, input: %" LV_PRIu32 ", output: %" LV_PRIu32, input_len, out_len);
        return LV_RESULT_INVALID;
    }

    /*The compressed data is the whole buffer in the file's layout, palette included*/
    lv_draw_buf_mapping_t mapping;
    if(lv_draw_buf_map(decompressed, NULL, LV_DRAW_BUF_ACCESS_WRITE, &mapping) != LV_RESULT_OK) {
        lv_draw_buf_destroy(decompressed);
        return LV_RESULT_INVALID;
    }

    /*Decompress into the buffer when its memory has the file's layout, else into a temporary and copy the rows*/
    const lv_draw_buf_cpu_t * cpu_buf = lv_draw_buf_cpu_get(decompressed);
    const uint32_t capacity = cpu_buf ? cpu_buf->data_size : mapping.stride * dsc->header.h;
    const bool in_place = mapping.stride == dsc->header.stride && out_len <= capacity;
    uint8_t * temp = NULL;
    if(in_place) {
        img_data = mapping.palette ? (uint8_t *)mapping.palette : mapping.data;
    }
    else {
        /*What the file holds: the palette, the rows, and for RGB565A8 the alpha plane*/
        uint32_t file_size = dsc->header.stride * dsc->header.h;
        if(LV_COLOR_FORMAT_IS_INDEXED(cf)) file_size += sizeof(lv_color32_t) * LV_COLOR_INDEXED_PALETTE_SIZE(cf);
        if(cf == LV_COLOR_FORMAT_RGB565A8) file_size += (dsc->header.stride / 2) * dsc->header.h;
        if(out_len < file_size) {
            LV_LOG_ERROR("Decompressed size mismatch: %" LV_PRIu32 " < %" LV_PRIu32, out_len, file_size);
            lv_draw_buf_unmap(&mapping);
            lv_draw_buf_destroy(decompressed);
            return LV_RESULT_INVALID;
        }
        temp = lv_malloc(out_len);
        if(temp == NULL) {
            LV_LOG_WARN("No memory for decompressed image, output: %" LV_PRIu32, out_len);
            lv_draw_buf_unmap(&mapping);
            lv_draw_buf_destroy(decompressed);
            return LV_RESULT_INVALID;
        }
        img_data = temp;
    }

    if(compressed->method == LV_IMAGE_COMPRESS_RLE) {
#if LV_USE_RLE
        /*Compress always happen on byte*/
        uint32_t pixel_byte;
        if(cf == LV_COLOR_FORMAT_RGB565A8)
            pixel_byte = 2;
        else
            pixel_byte = (lv_color_format_get_bpp(cf) + 7) >> 3;

        const uint8_t * input = compressed->data;
        uint8_t * output = img_data;

        len = lv_rle_decompress(input, input_len, output, out_len, pixel_byte);
#endif /* LV_USE_RLE */
    }
    else if(compressed->method == LV_IMAGE_COMPRESS_LZ4) {
#if LV_USE_LZ4
        const char * input = (const char *)compressed->data;
        char * output = (char *)img_data;

        int ret = LZ4_decompress_safe(input, output, (int)input_len, (int)out_len);
        if(ret >= 0) {
            /* Cast is safe because of the above check */
            len = (uint32_t)ret;
        }
#endif /* LV_USE_LZ4 */
    }

    bool copied = true;
    if(temp && len == compressed->decompressed_size) {
        /*Rows of the file's layout to the buffer's: the palette first, the alpha plane after the pixels*/
        const uint8_t * src = temp;
        if(LV_COLOR_FORMAT_IS_INDEXED(cf)) {
            const uint32_t palette_len = sizeof(lv_color32_t) * LV_COLOR_INDEXED_PALETTE_SIZE(cf);
            copied = mapping.palette != NULL;
            if(copied) lv_memcpy(mapping.palette, src, palette_len);
            src += palette_len;
        }
        if(cf == LV_COLOR_FORMAT_RGB565A8) copied = copied && mapping.alpha != NULL;
        if(copied) {
            const uint32_t row_bytes = (dsc->header.w * lv_color_format_get_bpp(cf) + 7) >> 3;
            for(uint32_t y = 0; y < dsc->header.h; y++) {
                lv_memcpy(mapping.data + y * mapping.stride, src + y * dsc->header.stride, row_bytes);
            }
            if(cf == LV_COLOR_FORMAT_RGB565A8) {
                const uint8_t * alpha = src + dsc->header.stride * dsc->header.h;
                for(uint32_t y = 0; y < dsc->header.h; y++) {
                    lv_memcpy(mapping.alpha + y * (mapping.stride / 2), alpha + y * (dsc->header.stride / 2), dsc->header.w);
                }
            }
        }
    }
    lv_free(temp);

    lv_draw_buf_unmap(&mapping);

    if(len != compressed->decompressed_size || !copied) {
        LV_LOG_WARN("Decompress failed: %" LV_PRIu32 ", got: %" LV_PRIu32, out_len, len);
        lv_draw_buf_destroy(decompressed);
        return LV_RESULT_INVALID;
    }

    decoder_data->decompressed = decompressed; /*Free on decoder close*/
    return LV_RESULT_OK;
#else
    LV_UNUSED(dsc);
    LV_UNUSED(compressed);
    LV_LOG_WARN("At least one compression method must be enabled");
    return LV_RESULT_INVALID;
#endif /* (LV_USE_LZ4 || LV_USE_RLE) */
}


/**
 * Get the bytes of a variable source: an `lv_image_dsc_t`, or a draw buffer in CPU memory
 * (`LV_DRAW_BUF_HEADER_MAGIC`)
 * @param src       the source
 * @param size      set to the size in bytes, or NULL
 * @return          the bytes, or NULL if there are none in CPU memory
 */
static bool is_memory_src(lv_image_src_t src_type)
{
    return src_type == LV_IMAGE_SRC_VARIABLE || src_type == LV_IMAGE_SRC_DRAW_BUF;
}

static const uint8_t * variable_data(const void * src, uint32_t * size)
{
    const lv_image_dsc_t * image = src;
    if(image->header.magic == LV_DRAW_BUF_HEADER_MAGIC) {
        const lv_draw_buf_cpu_t * cpu_buf = lv_draw_buf_cpu_get(src);
        if(cpu_buf == NULL) return NULL;
        if(size) *size = cpu_buf->data_size;
        return cpu_buf->data;
    }
    if(size) *size = image->data_size;
    return image->data;
}

static lv_result_t map_image(lv_fs_file_t * file, const lv_image_header_t * header, lv_image_dsc_t * mapped_dsc)
{
    uint32_t size;
    if(lv_fs_get_size(file, &size) != LV_FS_RES_OK || size <= sizeof(lv_image_header_t)) {
        return LV_RESULT_OK;
    }
    size -= sizeof(lv_image_header_t);

    const void * data;
    if(lv_fs_map(file, sizeof(lv_image_header_t), size, &data) != LV_FS_RES_OK) {
        return LV_RESULT_OK;
    }
    mapped_dsc->data = data;
    mapped_dsc->data_size = size;
    mapped_dsc->header = *header;

    /*Compressed data is decompressed into a buffer of its own, decode_compressed checks its size*/
    if(header->flags & LV_IMAGE_FLAGS_COMPRESSED) {
        return LV_RESULT_OK;
    }
    if(size < image_data_size(header)) {
        return LV_RESULT_INVALID;
    }
    return LV_RESULT_OK;
}

/**
 * The mapped file as an image
 * @param dsc       the decoder descriptor
 * @return          the image, or NULL if the source is not a mapped file
 */
static const lv_image_dsc_t * mapped_image(lv_image_decoder_dsc_t * dsc)
{
    decoder_data_t * decoder_data = dsc->user_data;
    if(dsc->src_type != LV_IMAGE_SRC_FILE || decoder_data == NULL || decoder_data->mapped_dsc.data == NULL) {
        return NULL;
    }
    return &decoder_data->mapped_dsc;
}

/**
 * Tell if the image is in memory: a variable, a draw buffer or a mapped file
 * @param dsc       the decoder descriptor
 * @return          true if the image is in memory
 */
static bool src_in_memory(lv_image_decoder_dsc_t * dsc)
{
    return is_memory_src(dsc->src_type) || mapped_image(dsc) != NULL;
}

/**
 * Get the bytes of an image in memory (see `src_in_memory`)
 * @param dsc       the decoder descriptor
 * @param size      set to the size in bytes, or NULL
 * @return          the bytes, or NULL if they are not in CPU memory
 */
static const uint8_t * src_data(lv_image_decoder_dsc_t * dsc, uint32_t * size)
{
    const lv_image_dsc_t * image = mapped_image(dsc);
    if(image == NULL) {
        return variable_data(dsc->src, size);
    }
    if(size) *size = image->data_size;
    return image->data;
}

static uint64_t image_data_size(const lv_image_header_t * header)
{
    uint64_t size = (uint64_t)header->stride * header->h;
    if(header->cf == LV_COLOR_FORMAT_RGB565A8) {
        size += (uint64_t)(header->stride / 2) * header->h; /*A8 mask*/
    }
    else if(LV_COLOR_FORMAT_IS_INDEXED(header->cf)) {
        size += sizeof(lv_color32_t) * LV_COLOR_INDEXED_PALETTE_SIZE(header->cf);
    }
    return size;
}
