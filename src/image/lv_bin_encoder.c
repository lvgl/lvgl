/**
 * @file lv_bin_encoder.c
 *
 */

/*********************
 *      INCLUDES
 *********************/

#include "lv_image_encoder_private.h"

/*********************
 *      DEFINES
 *********************/


/**********************
 *      TYPEDEFS
 **********************/

/**********************
 *  STATIC PROTOTYPES
 **********************/

static lv_result_t bin_encoder_save(lv_image_encoder_t * encoder, const lv_draw_buf_t * draw_buf,
                                    const char * path, const lv_image_encoder_args_t * args);
static lv_fs_res_t write_mapping(lv_fs_file_t * file, const lv_image_header_t * header,
                                 const lv_draw_buf_mapping_t * mapping);
static lv_fs_res_t write_rows(lv_fs_file_t * file, uint8_t * row_buf, uint32_t file_stride, const uint8_t * src,
                              uint32_t src_stride, uint32_t row_bytes, uint32_t h);

/**********************
 *  STATIC VARIABLES
 **********************/

/**********************
 *   GLOBAL FUNCTIONS
 **********************/

void lv_bin_encoder_init(void)
{
    lv_image_encoder_t * enc = lv_image_encoder_create();
    if(enc == NULL) return;
    lv_image_encoder_set_save_cb(enc, bin_encoder_save);
    lv_image_encoder_set_name(enc, "BIN");
}

/**********************
 *   STATIC FUNCTIONS
 **********************/

/**
 * Bin format encoder, accepts the `.bin` extension.
 * Writes lv_image_header_t + raw pixel data (including palette for indexed formats).
 */
static lv_result_t bin_encoder_save(lv_image_encoder_t * encoder, const lv_draw_buf_t * draw_buf,
                                    const char * path, const lv_image_encoder_args_t * args)
{
    LV_UNUSED(encoder);
    LV_UNUSED(args);

    if(lv_strcmp(lv_fs_get_ext(path), "bin") != 0) return LV_RESULT_INVALID;

    lv_fs_file_t file;
    lv_fs_res_t res = lv_fs_open(&file, path, LV_FS_MODE_WR | LV_FS_MODE_TRUNC | LV_FS_MODE_CREATE);
    if(res != LV_FS_RES_OK) {
        LV_LOG_ERROR("create file %s failed, res %d", path, (int)res);
        return LV_RESULT_INVALID;
    }

    /*The file holds an image, so it gets the magic of an image, not of a draw buffer*/
    lv_image_header_t header = draw_buf->header;
    header.magic = LV_IMAGE_HEADER_MAGIC;

    uint32_t bw;
    res = lv_fs_write(&file, &header, sizeof(header), &bw);
    if(res != LV_FS_RES_OK || bw != sizeof(header)) {
        LV_LOG_ERROR("write header failed, res %d, bw %d", (int)res, (int)bw);
        lv_fs_close(&file);
        return LV_RESULT_INVALID;
    }

    /*The file holds the buffer as laid out by the header: palette, rows `header.stride` apart, alpha plane*/
    lv_draw_buf_mapping_t mapping;
    if(lv_draw_buf_map((lv_draw_buf_t *)draw_buf, NULL, LV_DRAW_BUF_ACCESS_READ, &mapping) != LV_RESULT_OK) {
        LV_LOG_ERROR("map draw_buf failed");
        lv_fs_close(&file);
        return LV_RESULT_INVALID;
    }

    res = write_mapping(&file, &header, &mapping);
    lv_draw_buf_unmap(&mapping);
    if(res != LV_FS_RES_OK) {
        LV_LOG_ERROR("write data failed, res %d", (int)res);
        lv_fs_close(&file);
        return LV_RESULT_INVALID;
    }

    res = lv_fs_close(&file);
    if(res != LV_FS_RES_OK) {
        LV_LOG_ERROR("close file %s failed, res %d", path, (int)res);
        return LV_RESULT_INVALID;
    }

    return LV_RESULT_OK;
}

static lv_fs_res_t write_mapping(lv_fs_file_t * file, const lv_image_header_t * header,
                                 const lv_draw_buf_mapping_t * mapping)
{
    uint32_t bw;
    lv_fs_res_t res;

    if(mapping->palette) {
        uint32_t palette_size = LV_COLOR_INDEXED_PALETTE_SIZE(header->cf) * sizeof(lv_color32_t);
        res = lv_fs_write(file, mapping->palette, palette_size, &bw);
        if(res != LV_FS_RES_OK || bw != palette_size) return LV_FS_RES_UNKNOWN;
    }

    /*Write each row from the mapping and pad it to the header's stride*/
    uint32_t row_bytes = (header->w * lv_color_format_get_bpp(header->cf) + 7) >> 3;
    uint8_t * row_buf = lv_malloc_zeroed(header->stride);
    LV_ASSERT_MALLOC(row_buf);
    if(row_buf == NULL) return LV_FS_RES_OUT_OF_MEM;

    res = write_rows(file, row_buf, header->stride, mapping->data, mapping->stride, row_bytes, header->h);
    if(res == LV_FS_RES_OK && mapping->alpha) {
        lv_memzero(row_buf, header->stride);
        res = write_rows(file, row_buf, header->stride / 2, mapping->alpha, mapping->stride / 2, header->w,
                         header->h);
    }

    lv_free(row_buf);
    return res;
}

static lv_fs_res_t write_rows(lv_fs_file_t * file, uint8_t * row_buf, uint32_t file_stride, const uint8_t * src,
                              uint32_t src_stride, uint32_t row_bytes, uint32_t h)
{
    uint32_t y;
    for(y = 0; y < h; y++) {
        lv_memcpy(row_buf, src + y * src_stride, row_bytes);
        uint32_t bw;
        lv_fs_res_t res = lv_fs_write(file, row_buf, file_stride, &bw);
        if(res != LV_FS_RES_OK || bw != file_stride) return LV_FS_RES_UNKNOWN;
    }

    return LV_FS_RES_OK;
}
