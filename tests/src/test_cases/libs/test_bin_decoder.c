#if LV_BUILD_TEST
#include "../lvgl.h"
#include "../../lvgl_private.h"

#include "unity/unity.h"

/*The interface of the buffers that the default display draws*/
static inline const lv_draw_buf_interface_t * display_ifc(void)
{
    return lv_display_get_draw_buf_interface(lv_display_get_default());
}

void setUp(void)
{
    /* Function run before every test */
}

static void memdrv_cleanup(void);
static void memdrv_register(void);
static void memdrv_reset(void);
static void by_area_cleanup(void);

void tearDown(void)
{
    lv_obj_clean(lv_screen_active());
    memdrv_cleanup();
    by_area_cleanup();
}

static void create_image(const void * src)
{
    lv_obj_t * img = lv_image_create(lv_screen_active());
    lv_image_set_src(img, src);
    lv_obj_center(img);
}

static void bin_decoder(const void * src, const char * screenshot)
{
    lv_image_cache_drop(src);
    create_image(src);
    TEST_ASSERT_EQUAL_SCREENSHOT(screenshot);
    lv_obj_clean(lv_screen_active());

    size_t mem_before = lv_test_get_free_mem();
    for(uint32_t i = 0; i < 20; i++) {
        lv_obj_clean(lv_screen_active());
        create_image(src);

        lv_obj_invalidate(lv_screen_active());
        lv_refr_now(NULL);
    }
    TEST_ASSERT_EQUAL_SCREENSHOT(screenshot);
    lv_obj_clean(lv_screen_active());
    TEST_ASSERT_MEM_LEAK_LESS_THAN(mem_before, 0);
}

static void create_image_tile(const void * src)
{
    lv_obj_t * img = lv_image_create(lv_screen_active());
    lv_image_set_src(img, src);
    lv_obj_center(img);
    lv_obj_set_size(img, 275, 175);
    lv_image_set_inner_align(img, LV_IMAGE_ALIGN_TILE);
}

static lv_image_dsc_t * get_image_dsc(void)
{
#define IMAGE_WIDTH 32
#define IMAGE_HEIGHT 2
    static LV_ATTRIBUTE_MEM_ALIGN uint8_t image_map[IMAGE_WIDTH * IMAGE_HEIGHT * sizeof(lv_color32_t)] = { 0 };
    static lv_image_dsc_t image_dsc = { 0 };

    image_dsc.header.magic = LV_IMAGE_HEADER_MAGIC,
    image_dsc.header.cf = LV_COLOR_FORMAT_ARGB8888;
    image_dsc.header.w = IMAGE_WIDTH;
    image_dsc.header.h = IMAGE_HEIGHT;
    image_dsc.header.stride = IMAGE_WIDTH * sizeof(lv_color32_t);
    image_dsc.header.flags = 0;
    image_dsc.data_size = sizeof(image_map);
    image_dsc.data = image_map;

    return &image_dsc;
}

static lv_image_decoder_dsc_t * get_image_decoder_dsc(void)
{
    static lv_image_decoder_dsc_t decoder_dsc = { 0 };
    decoder_dsc.src_type = LV_IMAGE_SRC_FILE;
    decoder_dsc.src = NULL;
    decoder_dsc.header.flags = 0;
    return &decoder_dsc;
}

void bin_decoder_tile(const void * src, const char * screenshot)
{
    create_image_tile(src);
    TEST_ASSERT_EQUAL_SCREENSHOT(screenshot);
    lv_obj_clean(lv_screen_active());

    size_t mem_before = lv_test_get_free_mem();
    for(uint32_t i = 0; i < 20; i++) {
        lv_obj_clean(lv_screen_active());
        create_image_tile(src);

        lv_obj_invalidate(lv_screen_active());
        lv_refr_now(NULL);
    }
    TEST_ASSERT_EQUAL_SCREENSHOT(screenshot);
    lv_obj_clean(lv_screen_active());
    TEST_ASSERT_MEM_LEAK_LESS_THAN(mem_before, 0);
}

void test_bin_decoder_i4(void)
{
    LV_IMAGE_DECLARE(test_image_cogwheel_i4);
    bin_decoder(&test_image_cogwheel_i4, "libs/bin_decoder_1.png");
}
void test_bin_decoder_i4_tile(void)
{
    LV_IMAGE_DECLARE(test_image_cogwheel_i4);
    bin_decoder_tile(&test_image_cogwheel_i4, "libs/bin_decoder_2.png");
}
void test_bin_decoder_argb8888(void)
{
    LV_IMAGE_DECLARE(test_image_cogwheel_argb8888);
    bin_decoder(&test_image_cogwheel_argb8888, "libs/bin_decoder_3.png");
}
void test_bin_decoder_argb8888_tile(void)
{
    LV_IMAGE_DECLARE(test_image_cogwheel_argb8888);
    bin_decoder_tile(&test_image_cogwheel_argb8888, "libs/bin_decoder_4.png");
}
void test_bin_decoder_bin_file(void)
{
    bin_decoder("A:src/test_files/binimages/cogwheel.ARGB8888.bin", "libs/cogwheel.ARGB8888.png");
}
void test_bin_decoder_bin_file_posix(void)
{
#if LV_USE_FS_POSIX
    /* The posix drive maps the file: the pixels start at an unaligned file offset */
    bin_decoder("B:src/test_files/binimages/cogwheel.ARGB8888.bin", "libs/cogwheel.ARGB8888.png");
#else
    TEST_IGNORE_MESSAGE("needs LV_USE_FS_POSIX");
#endif
}
void test_bin_decoder_flush_cache(void)
{
#if LV_BIN_DECODER_RAM_LOAD == 1
    LV_IMAGE_DECLARE(test_I1_NONE_align64);
    LV_IMAGE_DECLARE(test_I2_NONE_align64);
    LV_IMAGE_DECLARE(test_I4_NONE_align64);
    LV_IMAGE_DECLARE(test_I8_NONE_align64);
    LV_IMAGE_DECLARE(test_A1_NONE_align64);
    LV_IMAGE_DECLARE(test_A2_NONE_align64);
    LV_IMAGE_DECLARE(test_A4_NONE_align64);
    LV_IMAGE_DECLARE(test_A8_NONE_align64);
    LV_IMAGE_DECLARE(test_RGB565A8_NONE_align64);
    LV_IMAGE_DECLARE(test_RGB565_NONE_align64);
    LV_IMAGE_DECLARE(test_RGB888_NONE_align64);
    LV_IMAGE_DECLARE(test_XRGB8888_NONE_align64);
    LV_IMAGE_DECLARE(test_ARGB8888_NONE_align64);

    const lv_image_dsc_t * img_dscs[] = {
        &test_I1_NONE_align64,
        &test_I2_NONE_align64,
        &test_I4_NONE_align64,
        &test_I8_NONE_align64,
        &test_A1_NONE_align64,
        &test_A2_NONE_align64,
        &test_A4_NONE_align64,
        &test_A8_NONE_align64,
        &test_RGB565A8_NONE_align64,
        &test_RGB565_NONE_align64,
        &test_RGB888_NONE_align64,
        &test_XRGB8888_NONE_align64,
        &test_ARGB8888_NONE_align64,
    };
    const lv_image_decoder_args_t args = {
        .no_cache = true,
        .premultiply = false,
        .stride_align = false,
        .use_indexed = true,
    };

    for(unsigned long i = 0; i < sizeof(img_dscs) / sizeof(img_dscs[0]); i++) {
        lv_image_decoder_dsc_t decoder_dsc;
        lv_result_t res = lv_image_decoder_open(&decoder_dsc, img_dscs[i], display_ifc(), &args);
        TEST_ASSERT_EQUAL(LV_RESULT_OK, res);
        lv_image_decoder_close(&decoder_dsc);
    }
#endif
}

void test_bin_decoder_header_from_cache(void)
{
#if LV_BIN_DECODER_RAM_LOAD == 1
    const char * src = "A:src/test_files/binimages/cogwheel.ARGB8888.bin";
    lv_image_cache_drop(src);

    lv_image_decoder_dsc_t first;
    TEST_ASSERT_EQUAL(LV_RESULT_OK, lv_image_decoder_open(&first, src, display_ifc(), NULL));
    TEST_ASSERT_NOT_NULL(first.cache_entry);

    lv_image_decoder_dsc_t cached;
    TEST_ASSERT_EQUAL(LV_RESULT_OK, lv_image_decoder_open(&cached, src, display_ifc(), NULL));
    TEST_ASSERT_EQUAL_PTR(first.cache_entry, cached.cache_entry);

    TEST_ASSERT_EQUAL(100, first.header.w);
    TEST_ASSERT_EQUAL(first.header.magic, cached.header.magic);
    TEST_ASSERT_EQUAL(first.header.cf, cached.header.cf);
    TEST_ASSERT_EQUAL(first.header.flags, cached.header.flags);
    TEST_ASSERT_EQUAL(first.header.w, cached.header.w);
    TEST_ASSERT_EQUAL(first.header.h, cached.header.h);
    TEST_ASSERT_EQUAL(first.header.stride, cached.header.stride);

    lv_image_decoder_close(&cached);
    lv_image_decoder_close(&first);
    lv_image_cache_drop(src);
#endif
}

static void render_transformed_image(const void * src)
{
    lv_image_cache_drop(src);

    lv_obj_t * img = lv_image_create(lv_screen_active());
    lv_image_set_src(img, src);
    lv_obj_center(img);
    lv_image_set_pivot(img, 0, 0);
    lv_image_set_rotation(img, 300);
    lv_image_set_scale(img, 400);
    lv_refr_now(NULL);

    lv_obj_clean(lv_screen_active());
    lv_image_cache_drop(src);
}

void test_bin_decoder_transformed_partial_decode(void)
{
    LV_IMAGE_DECLARE(test_image_cogwheel_i4);
    render_transformed_image(&test_image_cogwheel_i4);
    render_transformed_image("A:src/test_files/binimages/cogwheel.I4.bin");
    render_transformed_image("A:src/test_files/binimages/cogwheel.RGB565.bin");
    render_transformed_image("A:src/test_files/binimages/cogwheel.RGB565A8.bin");
}

void test_bin_decoder_open_stride_zero_handling(void)
{
    /* Test open image with stride zero */
    lv_image_dsc_t * image_dsc = get_image_dsc();
    image_dsc->header.stride = 0;
    lv_image_decoder_dsc_t * decoder_dsc = get_image_decoder_dsc();
    decoder_dsc->src = image_dsc;
    decoder_dsc->src_type = LV_IMAGE_SRC_VARIABLE;
    decoder_dsc->header.stride = image_dsc->header.w * sizeof(lv_color32_t);

    lv_result_t result = lv_bin_decoder_open(NULL, decoder_dsc, display_ifc());
    TEST_ASSERT_EQUAL(LV_RESULT_OK, result);
    lv_bin_decoder_close(decoder_dsc->decoder, decoder_dsc);

    /* Test open image with stride zero for indexed image */
    image_dsc = get_image_dsc();
    image_dsc->header.stride = 0;
    image_dsc->header.cf = LV_COLOR_FORMAT_I1;
    decoder_dsc = get_image_decoder_dsc();
    decoder_dsc->src = image_dsc;
    decoder_dsc->src_type = LV_IMAGE_SRC_VARIABLE;
    decoder_dsc->header.stride = image_dsc->header.w * sizeof(lv_color32_t);
    decoder_dsc->args.use_indexed = 1;
    result = lv_bin_decoder_open(NULL, decoder_dsc, display_ifc());
#if LV_BIN_DECODER_RAM_LOAD == 0
    TEST_ASSERT_EQUAL(LV_RESULT_INVALID, result);
#else
    TEST_ASSERT_EQUAL(LV_RESULT_OK, result);
#endif

    lv_bin_decoder_close(decoder_dsc->decoder, decoder_dsc);
}

static void write_bin(const char * path, lv_color_format_t cf, uint32_t w, uint32_t h, uint32_t stride,
                      uint32_t data_len)
{
    lv_image_header_t header = {
        .magic = LV_IMAGE_HEADER_MAGIC,
        .cf = cf,
        .w = w,
        .h = h,
        .stride = stride,
    };

    lv_fs_file_t f;
    uint32_t bw;
    TEST_ASSERT_EQUAL(LV_FS_RES_OK, lv_fs_open(&f, path, LV_FS_MODE_WR));
    TEST_ASSERT_EQUAL(LV_FS_RES_OK, lv_fs_write(&f, &header, sizeof(header), &bw));

    static const uint8_t zeros[256];
    while(data_len > 0) {
        uint32_t n = LV_MIN(data_len, sizeof(zeros));
        TEST_ASSERT_EQUAL(LV_FS_RES_OK, lv_fs_write(&f, zeros, n, &bw));
        data_len -= n;
    }
    lv_fs_close(&f);
}

void test_bin_decoder_indexed_trailing_data(void)
{
#if LV_BIN_DECODER_RAM_LOAD
    /*The header describes 1x1 I8 pixels, but the file has 4 KB more: only the described pixels may be read*/
    const char * src = "A:bin_decoder_i8_trailing.bin";
    write_bin(src, LV_COLOR_FORMAT_I8, 1, 1, 1, 256 * 4 + 4096);

    lv_image_decoder_dsc_t dsc;
    lv_image_decoder_args_t args = { .use_indexed = false };
    /*decode_indexed()*/
    TEST_ASSERT_EQUAL(LV_RESULT_OK, lv_image_decoder_open(&dsc, src, display_ifc(), &args));
    lv_image_decoder_close(&dsc);

    lv_image_cache_drop(src);
    args.use_indexed = true;
    /*load_indexed()*/
    TEST_ASSERT_EQUAL(LV_RESULT_OK, lv_image_decoder_open(&dsc, src, display_ifc(), &args));
    lv_image_decoder_close(&dsc);
#else
    TEST_IGNORE_MESSAGE("Requires LV_BIN_DECODER_RAM_LOAD");
#endif
}

void test_bin_decoder_stride_align_copy_keeps_premultiplied_flag(void)
{
    /*A read-only image whose stride can't be adjusted in place gets copied*/
    static LV_ATTRIBUTE_MEM_ALIGN uint8_t image_map[4 * (16 * 4 + 4)];
    lv_image_dsc_t image_dsc = { 0 };
    image_dsc.header.magic = LV_IMAGE_HEADER_MAGIC;
    image_dsc.header.cf = LV_COLOR_FORMAT_ARGB8888;
    image_dsc.header.flags = LV_IMAGE_FLAGS_PREMULTIPLIED;
    image_dsc.header.w = 16;
    image_dsc.header.h = 4;
    image_dsc.header.stride = lv_draw_buf_get_stride(lv_draw_buf_get_cpu_interface(), 16, LV_COLOR_FORMAT_ARGB8888) + 4;
    image_dsc.data = image_map;
    image_dsc.data_size = image_dsc.header.stride * image_dsc.header.h;
    for(uint32_t i = 0; i < image_dsc.data_size; i++) image_map[i] = (uint8_t)(i * 7);

    lv_image_decoder_args_t args = { 0 };
    args.stride_align = true;
    args.premultiply = true;
    args.no_cache = true;

    lv_image_decoder_dsc_t decoder_dsc;
    TEST_ASSERT_EQUAL(LV_RESULT_OK, lv_image_decoder_open(&decoder_dsc, &image_dsc, display_ifc(),
                                                          &args));
    const lv_draw_buf_t * decoded = decoder_dsc.decoded;
    TEST_ASSERT_NOT_EQUAL(image_dsc.header.stride, decoded->header.stride);
    /*Already premultiplied: copied as it is, not premultiplied again*/
    TEST_ASSERT_TRUE(lv_draw_buf_has_flag(decoded, LV_IMAGE_FLAGS_PREMULTIPLIED));
    lv_draw_buf_mapping_t mapping;
    TEST_ASSERT_EQUAL(LV_RESULT_OK, lv_draw_buf_map((lv_draw_buf_t *)decoded, NULL, LV_DRAW_BUF_ACCESS_READ, &mapping));
    for(uint32_t y = 0; y < image_dsc.header.h; y++) {
        TEST_ASSERT_EQUAL_MEMORY(image_map + y * image_dsc.header.stride, mapping.data + y * mapping.stride, 16 * 4);
    }
    lv_draw_buf_unmap(&mapping);
    lv_image_decoder_close(&decoder_dsc);
}

void test_bin_decoder_stride_too_small(void)
{
    const char * src = "A:bin_decoder_stride_small.bin";
    write_bin(src, LV_COLOR_FORMAT_ARGB8888, 4000, 1, 1, 4);

    lv_image_header_t header;
    TEST_ASSERT_EQUAL(LV_RESULT_INVALID, lv_image_decoder_get_info(src, &header));
}

void test_bin_decoder_auto_stride_too_wide(void)
{
    /*16384 px of ARGB8888 is 65536 bytes per row, which the 16-bit stride can't hold*/
    const char * src = "A:bin_decoder_stride_wide.bin";
    write_bin(src, LV_COLOR_FORMAT_ARGB8888, 16384, 1, LV_STRIDE_AUTO, 0);

    lv_image_header_t header;
    TEST_ASSERT_EQUAL(LV_RESULT_INVALID, lv_image_decoder_get_info(src, &header));
}

/*The compressed image tests need LZ4 (or RLE for the RLE test) and loading the whole image to RAM.
 *The test functions are always defined (the runner calls every `test_*`), and skipped if unsupported.*/
#define BIN_DECODER_COMPRESSED_TEST (LV_USE_LZ4 && LV_BIN_DECODER_RAM_LOAD)
#define BIN_DECODER_COMPRESSED_RLE_TEST (LV_USE_RLE && LV_BIN_DECODER_RAM_LOAD)
#define BIN_DECODER_COMPRESSED_SKIP_MSG "Needs LV_USE_LZ4 and LV_BIN_DECODER_RAM_LOAD"

#if BIN_DECODER_COMPRESSED_TEST || BIN_DECODER_COMPRESSED_RLE_TEST

#define COMPRESSED_A8_LZ4 "A:test_images/stride_align1/LZ4/test_A8.bin"
#define COMPRESSED_A8_RLE "A:test_images/stride_align1/RLE/test_A8.bin"
#define COMPRESSED_A8_RAW "A:test_images/stride_align1/UNCOMPRESSED/test_A8.bin"
#define TMP_FILE_NAME     "A:tmp_bin_decoder.bin"

/*Read a whole file into an exactly sized heap buffer, so ASAN reports any access beyond it.*/
static uint8_t * read_file_exact(const char * path, uint32_t * size)
{
    lv_fs_file_t f;
    TEST_ASSERT_EQUAL(LV_FS_RES_OK, lv_fs_open(&f, path, LV_FS_MODE_RD));
    TEST_ASSERT_EQUAL(LV_FS_RES_OK, lv_fs_seek(&f, 0, LV_FS_SEEK_END));
    TEST_ASSERT_EQUAL(LV_FS_RES_OK, lv_fs_tell(&f, size));
    TEST_ASSERT_EQUAL(LV_FS_RES_OK, lv_fs_seek(&f, 0, LV_FS_SEEK_SET));
    uint8_t * buf = lv_malloc(*size);
    TEST_ASSERT_NOT_NULL(buf);
    uint32_t rn;
    TEST_ASSERT_EQUAL(LV_FS_RES_OK, lv_fs_read(&f, buf, *size, &rn));
    TEST_ASSERT_EQUAL_UINT32(*size, rn);
    lv_fs_close(&f);
    return buf;
}

static void write_tmp_file(const uint8_t * data, uint32_t size)
{
    lv_fs_file_t f;
    TEST_ASSERT_EQUAL(LV_FS_RES_OK, lv_fs_open(&f, TMP_FILE_NAME, LV_FS_MODE_WR | LV_FS_MODE_CREATE | LV_FS_MODE_TRUNC));
    uint32_t wn;
    TEST_ASSERT_EQUAL(LV_FS_RES_OK, lv_fs_write(&f, data, size, &wn));
    TEST_ASSERT_EQUAL_UINT32(size, wn);
    lv_fs_close(&f);
}

/*Open `src` without cache and return the result. If it is OK, compare the pixels with the uncompressed image.*/
static lv_result_t open_and_check_a8(const void * src, const uint8_t * ref, uint32_t ref_size)
{
    lv_image_decoder_dsc_t dsc;
    lv_image_decoder_args_t args = { .no_cache = true };
    lv_result_t res = lv_image_decoder_open(&dsc, src, display_ifc(), &args);
    if(res != LV_RESULT_OK) return res;

    TEST_ASSERT_EQUAL(LV_COLOR_FORMAT_A8, dsc.header.cf);
    TEST_ASSERT_NOT_NULL(dsc.decoded);
    if(ref) {
        uint32_t ref_stride = ref_size / dsc.header.h;
        TEST_ASSERT_GREATER_OR_EQUAL_UINT32(dsc.header.w, ref_stride);

        lv_draw_buf_mapping_t mapping;
        TEST_ASSERT_EQUAL(LV_RESULT_OK, lv_draw_buf_map((lv_draw_buf_t *)dsc.decoded, NULL, LV_DRAW_BUF_ACCESS_READ,
                                                        &mapping));
        for(uint32_t y = 0; y < dsc.header.h; y++) {
            TEST_ASSERT_EQUAL_UINT8_ARRAY(ref + y * ref_stride, mapping.data + y * mapping.stride, dsc.header.w);
        }
        lv_draw_buf_unmap(&mapping);
    }
    lv_image_decoder_close(&dsc);
    return LV_RESULT_OK;
}

/*The source is a path. A short path must not be read as an `lv_image_dsc_t`.*/
static void test_short_path(const char * image_path)
{
    uint32_t ref_size;
    uint8_t * ref = read_file_exact(COMPRESSED_A8_RAW, &ref_size);
    uint32_t size;
    uint8_t * img = read_file_exact(image_path, &size);
    write_tmp_file(img, size);

    /*Exact sized heap copy of the path*/
    const char * path = TMP_FILE_NAME;
    char * short_path = lv_malloc(lv_strlen(path) + 1);
    lv_memcpy(short_path, path, lv_strlen(path) + 1);

    /*Skip the header of the uncompressed image, it has the same pixels.*/
    TEST_ASSERT_EQUAL(LV_RESULT_OK, open_and_check_a8(short_path, ref + sizeof(lv_image_header_t),
                                                      ref_size - sizeof(lv_image_header_t)));
    lv_free(short_path);
    lv_free(img);
    lv_free(ref);
}

#if BIN_DECODER_COMPRESSED_TEST
static lv_image_dsc_t * create_variable_dsc(uint8_t * file_data, uint32_t file_size, uint32_t data_size)
{
    lv_image_dsc_t * dsc = lv_malloc_zeroed(sizeof(lv_image_dsc_t));
    lv_memcpy(&dsc->header, file_data, sizeof(lv_image_header_t));
    dsc->data_size = data_size;
    /*Exact sized copy of the payload*/
    uint8_t * data = lv_malloc(data_size);
    lv_memcpy(data, file_data + sizeof(lv_image_header_t), data_size);
    dsc->data = data;
    LV_UNUSED(file_size);
    return dsc;
}

static void free_variable_dsc(lv_image_dsc_t * dsc)
{
    lv_free((void *)dsc->data);
    lv_free(dsc);
}

#endif /*BIN_DECODER_COMPRESSED_TEST*/
#endif /*BIN_DECODER_COMPRESSED_TEST || BIN_DECODER_COMPRESSED_RLE_TEST*/

void test_bin_decoder_compressed_file_short_path_lz4(void)
{
#if BIN_DECODER_COMPRESSED_TEST
    test_short_path(COMPRESSED_A8_LZ4);
#else
    TEST_IGNORE_MESSAGE(BIN_DECODER_COMPRESSED_SKIP_MSG);
#endif
}

void test_bin_decoder_compressed_file_short_path_rle(void)
{
#if BIN_DECODER_COMPRESSED_RLE_TEST
    test_short_path(COMPRESSED_A8_RLE);
#else
    TEST_IGNORE_MESSAGE("Needs LV_USE_RLE and LV_BIN_DECODER_RAM_LOAD");
#endif
}

/*Compressed file shorter than the header + compress header.*/
void test_bin_decoder_compressed_file_too_small(void)
{
#if BIN_DECODER_COMPRESSED_TEST
    uint32_t size;
    uint8_t * img = read_file_exact(COMPRESSED_A8_LZ4, &size);
    const uint32_t lens[] = {sizeof(lv_image_header_t), sizeof(lv_image_header_t) + 1, sizeof(lv_image_header_t) + 11,
                             sizeof(lv_image_header_t) + 12
                            };
    for(uint32_t i = 0; i < sizeof(lens) / sizeof(lens[0]); i++) {
        write_tmp_file(img, lens[i]);
        TEST_ASSERT_EQUAL(LV_RESULT_INVALID, open_and_check_a8(TMP_FILE_NAME, NULL, 0));
    }
    lv_free(img);
#else
    TEST_IGNORE_MESSAGE(BIN_DECODER_COMPRESSED_SKIP_MSG);
#endif
}

/*Variable image with less data than the compress header.*/
void test_bin_decoder_compressed_variable_too_small(void)
{
#if BIN_DECODER_COMPRESSED_TEST
    uint32_t size;
    uint8_t * img = read_file_exact(COMPRESSED_A8_LZ4, &size);
    for(uint32_t n = 0; n < 12; n++) {
        lv_image_dsc_t * dsc = create_variable_dsc(img, size, n);
        TEST_ASSERT_EQUAL(LV_RESULT_INVALID, open_and_check_a8(dsc, NULL, 0));
        free_variable_dsc(dsc);
    }
    lv_free(img);
#else
    TEST_IGNORE_MESSAGE(BIN_DECODER_COMPRESSED_SKIP_MSG);
#endif
}

/*Variable image whose decompressed_size is larger than the draw buffer.*/
void test_bin_decoder_compressed_variable_decompressed_size_overflow(void)
{
#if BIN_DECODER_COMPRESSED_TEST
    uint32_t size;
    uint8_t * img = read_file_exact(COMPRESSED_A8_LZ4, &size);
    lv_image_dsc_t * dsc = create_variable_dsc(img, size, size - sizeof(lv_image_header_t));

    uint32_t * decompressed_size = (uint32_t *)((uint8_t *)dsc->data + 8);
    *decompressed_size += 1024;
    TEST_ASSERT_EQUAL(LV_RESULT_INVALID, open_and_check_a8(dsc, NULL, 0));

    free_variable_dsc(dsc);
    lv_free(img);
#else
    TEST_IGNORE_MESSAGE(BIN_DECODER_COMPRESSED_SKIP_MSG);
#endif
}

/*Variable image whose compressed_size does not match the data size.*/
void test_bin_decoder_compressed_variable_compressed_size_mismatch(void)
{
#if BIN_DECODER_COMPRESSED_TEST
    uint32_t size;
    uint8_t * img = read_file_exact(COMPRESSED_A8_LZ4, &size);
    lv_image_dsc_t * dsc = create_variable_dsc(img, size, size - sizeof(lv_image_header_t));

    uint32_t * compressed_size = (uint32_t *)((uint8_t *)dsc->data + 4);
    *compressed_size += 1;
    TEST_ASSERT_EQUAL(LV_RESULT_INVALID, open_and_check_a8(dsc, NULL, 0));

    free_variable_dsc(dsc);
    lv_free(img);
#else
    TEST_IGNORE_MESSAGE(BIN_DECODER_COMPRESSED_SKIP_MSG);
#endif
}

/*A valid variable image still decodes to the same pixels as the uncompressed one.*/
void test_bin_decoder_compressed_variable_ok(void)
{
#if BIN_DECODER_COMPRESSED_TEST
    uint32_t ref_size;
    uint8_t * ref = read_file_exact(COMPRESSED_A8_RAW, &ref_size);
    uint32_t size;
    uint8_t * img = read_file_exact(COMPRESSED_A8_LZ4, &size);
    lv_image_dsc_t * dsc = create_variable_dsc(img, size, size - sizeof(lv_image_header_t));

    TEST_ASSERT_EQUAL(LV_RESULT_OK, open_and_check_a8(dsc, ref + sizeof(lv_image_header_t),
                                                      ref_size - sizeof(lv_image_header_t)));

    free_variable_dsc(dsc);
    lv_free(img);
    lv_free(ref);
#else
    TEST_IGNORE_MESSAGE(BIN_DECODER_COMPRESSED_SKIP_MSG);
#endif
}



/*---------------------------------------------------------------------------------------------
 * Images on a drive that can map files.
 * Drive 'R' serves one file from memory, at a chosen alignment, and records what passes through
 * it. Everything it holds is released in tearDown so a failing assert doesn't leak it.
 *-------------------------------------------------------------------------------------------*/

#define MEMDRV_LETTER 'R'

typedef struct {
    uint32_t pos;
    int32_t live_maps;
    bool mapped;
    uint32_t read_bytes;
} memdrv_file_t;

static struct {
    lv_fs_drv_t drv;
    bool registered;
    uint8_t * storage;
    const uint8_t * data;   /*The file, somewhere inside `storage`*/
    uint8_t * pristine;     /*A copy of the file to check it's never written through the mapping*/
    uint32_t size;
    bool can_map;           /*map_cb answers LV_FS_RES_NOT_IMP when false*/
    uint32_t mapped_handle_read_bytes;  /*Read through handles that were also mapped*/
    uint32_t maps;
    uint32_t unmaps;
    uint32_t bad_unmaps;    /*Unmaps of a pointer or length map_cb didn't give*/
    uint32_t closes_with_live_maps;
    uint32_t path_id;
} memdrv;

static uint8_t * snapshot_ref;
static uint8_t * snapshot_cmp;

static lv_image_decoder_dsc_t map_dsc;  /*An image on 'R' opened by a test, closed in tearDown*/
static bool map_dsc_open;

static void memdrv_cleanup(void)
{
    if(map_dsc_open) lv_image_decoder_close(&map_dsc);
    map_dsc_open = false;
    if(memdrv.registered) lv_fs_remove_drive(MEMDRV_LETTER);
    if(memdrv.storage) lv_free(memdrv.storage);
    if(memdrv.pristine) lv_free(memdrv.pristine);
    uint32_t path_id = memdrv.path_id;
    lv_memzero(&memdrv, sizeof(memdrv));
    memdrv.path_id = path_id;   /*Keep paths unique across tests so no cache hands back an old image*/

    if(snapshot_ref) lv_free(snapshot_ref);
    if(snapshot_cmp) lv_free(snapshot_cmp);
    snapshot_ref = NULL;
    snapshot_cmp = NULL;
}

static void * memdrv_open(lv_fs_drv_t * drv, const char * path, lv_fs_mode_t mode)
{
    LV_UNUSED(drv);
    LV_UNUSED(path);
    if(mode != LV_FS_MODE_RD) return NULL;
    return lv_malloc_zeroed(sizeof(memdrv_file_t));
}

static lv_fs_res_t memdrv_close(lv_fs_drv_t * drv, void * file_p)
{
    LV_UNUSED(drv);
    memdrv_file_t * f = file_p;
    if(f->live_maps != 0) memdrv.closes_with_live_maps++;
    if(f->mapped) memdrv.mapped_handle_read_bytes += f->read_bytes;
    lv_free(f);
    return LV_FS_RES_OK;
}

static lv_fs_res_t memdrv_read(lv_fs_drv_t * drv, void * file_p, void * buf, uint32_t btr, uint32_t * br)
{
    LV_UNUSED(drv);
    memdrv_file_t * f = file_p;
    uint32_t n = f->pos < memdrv.size ? LV_MIN(btr, memdrv.size - f->pos) : 0;
    lv_memcpy(buf, memdrv.data + f->pos, n);
    f->pos += n;
    f->read_bytes += n;
    if(br) *br = n;
    return LV_FS_RES_OK;
}

static lv_fs_res_t memdrv_seek(lv_fs_drv_t * drv, void * file_p, uint32_t pos, lv_fs_whence_t whence)
{
    LV_UNUSED(drv);
    memdrv_file_t * f = file_p;
    if(whence == LV_FS_SEEK_SET) f->pos = pos;
    else if(whence == LV_FS_SEEK_CUR) f->pos += pos;
    else f->pos = memdrv.size + pos;
    return LV_FS_RES_OK;
}

static lv_fs_res_t memdrv_tell(lv_fs_drv_t * drv, void * file_p, uint32_t * pos_p)
{
    LV_UNUSED(drv);
    *pos_p = ((memdrv_file_t *)file_p)->pos;
    return LV_FS_RES_OK;
}

static lv_fs_res_t memdrv_map(lv_fs_drv_t * drv, void * file_p, uint32_t offset, uint32_t len, const void ** ptr)
{
    LV_UNUSED(drv);
    LV_UNUSED(len);
    if(!memdrv.can_map) return LV_FS_RES_NOT_IMP;
    ((memdrv_file_t *)file_p)->live_maps++;
    ((memdrv_file_t *)file_p)->mapped = true;
    memdrv.maps++;
    *ptr = memdrv.data + offset;
    return LV_FS_RES_OK;
}

static lv_fs_res_t memdrv_unmap(lv_fs_drv_t * drv, void * file_p, const void * ptr, uint32_t len)
{
    LV_UNUSED(drv);
    const uint8_t * p = ptr;
    if(p < memdrv.data || p + len > memdrv.data + memdrv.size) memdrv.bad_unmaps++;
    ((memdrv_file_t *)file_p)->live_maps--;
    memdrv.unmaps++;
    return LV_FS_RES_OK;
}

/**
 * Serve `path` on drive 'R'. The pixel data (right after the image header) lands at an address
 * that is a multiple of LV_DRAW_BUF_ALIGN plus `misalign` bytes.
 */
static void memdrv_load(const char * path, bool can_map, uint32_t misalign)
{
    uint32_t size = 0;
    TEST_ASSERT_EQUAL(LV_FS_RES_OK, lv_fs_path_get_size(path, &size));

    memdrv.storage = lv_malloc(size + 2 * LV_DRAW_BUF_ALIGN + misalign);
    TEST_ASSERT_NOT_NULL(memdrv.storage);
    lv_uintptr_t pixels = (lv_uintptr_t)memdrv.storage + sizeof(lv_image_header_t);
    lv_uintptr_t aligned = (pixels + LV_DRAW_BUF_ALIGN - 1) / LV_DRAW_BUF_ALIGN * LV_DRAW_BUF_ALIGN;
    uint8_t * data = memdrv.storage + (aligned - pixels) + misalign;
    TEST_ASSERT_EQUAL(LV_FS_RES_OK, lv_fs_load_to_buf(data, size, path));

    memdrv.pristine = lv_malloc(size);
    TEST_ASSERT_NOT_NULL(memdrv.pristine);
    lv_memcpy(memdrv.pristine, data, size);

    memdrv.data = data;
    memdrv.size = size;
    memdrv.can_map = can_map;
    memdrv_register();
}

static void memdrv_register(void)
{
    if(!memdrv.registered) {
        lv_fs_drv_init(&memdrv.drv);
        memdrv.drv.letter = MEMDRV_LETTER;
        memdrv.drv.open_cb = memdrv_open;
        memdrv.drv.close_cb = memdrv_close;
        memdrv.drv.read_cb = memdrv_read;
        memdrv.drv.seek_cb = memdrv_seek;
        memdrv.drv.tell_cb = memdrv_tell;
        memdrv.drv.map_cb = memdrv_map;
        memdrv.drv.unmap_cb = memdrv_unmap;
        lv_fs_drv_register(&memdrv.drv);
        memdrv.registered = true;
    }
}

/*Replace the served file, keeping the drive and resetting the counters*/
static void memdrv_reload(const char * path, bool can_map, uint32_t misalign)
{
    memdrv_reset();
    memdrv_load(path, can_map, misalign);
}

/*Drop the served file and reset the counters, keeping the drive*/
static void memdrv_reset(void)
{
    lv_free(memdrv.storage);
    lv_free(memdrv.pristine);
    memdrv.storage = NULL;
    memdrv.pristine = NULL;
    memdrv.mapped_handle_read_bytes = 0;
    memdrv.maps = 0;
    memdrv.unmaps = 0;
    memdrv.bad_unmaps = 0;
    memdrv.closes_with_live_maps = 0;
}

/*Serve `path` cut short by `cut` bytes, from a buffer of exactly that size so a read past it is caught*/
static void memdrv_load_truncated(const char * path, uint32_t cut)
{
    memdrv_reload(path, true, 0);
    TEST_ASSERT_GREATER_THAN_UINT32(cut, memdrv.size);
    uint32_t size = memdrv.size - cut;
    uint8_t * exact = lv_malloc(size);
    TEST_ASSERT_NOT_NULL(exact);
    lv_memcpy(exact, memdrv.data, size);
    lv_free(memdrv.storage);
    memdrv.storage = exact;
    memdrv.data = exact;
    memdrv.size = size;
}

/*Serve `size` bytes from a buffer of exactly that size so a read past it is caught*/
static void memdrv_load_bytes(const void * bytes, uint32_t size)
{
    memdrv_reset();
    memdrv.storage = lv_malloc(size);
    memdrv.pristine = lv_malloc(size);
    TEST_ASSERT_NOT_NULL(memdrv.storage);
    TEST_ASSERT_NOT_NULL(memdrv.pristine);
    lv_memcpy(memdrv.storage, bytes, size);
    lv_memcpy(memdrv.pristine, bytes, size);
    memdrv.data = memdrv.storage;
    memdrv.size = size;
    memdrv.can_map = true;
    memdrv_register();
}

/*The bytes of the frame that hold pixels*/
static uint32_t frame_size(void)
{
    lv_draw_buf_t * fb = lv_display_get_buf_active(lv_display_get_default());
    return fb->header.stride * fb->header.h;
}

/**
 * Draw `src` centered on a cleared screen and copy the frame into `*snapshot`.
 * The image is deleted and dropped from the cache afterwards, so the decoder has closed it.
 */
static void render_to(const char * src, uint8_t ** snapshot)
{
    lv_obj_clean(lv_screen_active());
    lv_obj_t * img = lv_image_create(lv_screen_active());
    lv_image_set_src(img, src);
    lv_obj_center(img);
    lv_obj_invalidate(lv_screen_active());
    lv_refr_now(NULL);

    lv_draw_buf_t * fb = lv_display_get_buf_active(lv_display_get_default());
    if(*snapshot == NULL) *snapshot = lv_malloc(frame_size());
    TEST_ASSERT_NOT_NULL(*snapshot);
    lv_draw_buf_mapping_t mapping;
    TEST_ASSERT_EQUAL(LV_RESULT_OK, lv_draw_buf_map(fb, NULL, LV_DRAW_BUF_ACCESS_READ, &mapping));
    lv_memcpy(*snapshot, mapping.data, frame_size());
    lv_draw_buf_unmap(&mapping);

    lv_obj_clean(lv_screen_active());
    lv_image_cache_drop(src);
    lv_refr_now(NULL);
}

/*A path on 'R' no cache has seen yet*/
static const char * memdrv_path(void)
{
    static char path[32];
    lv_snprintf(path, sizeof(path), "%c:img%" LV_PRIu32 ".bin", MEMDRV_LETTER, memdrv.path_id++);
    return path;
}

static void assert_same_frame(const char * what)
{
    TEST_ASSERT_EQUAL_MEMORY_MESSAGE(snapshot_ref, snapshot_cmp, frame_size(), what);
}

/**
 * Every mapping was released, each before its file was closed, with what map_cb gave,
 * and nothing was written through a mapping (it's read-only)
 */
static void assert_mappings_released(const char * what)
{
    TEST_ASSERT_EQUAL_UINT32_MESSAGE(memdrv.maps, memdrv.unmaps, what);
    TEST_ASSERT_EQUAL_UINT32_MESSAGE(0, memdrv.bad_unmaps, what);
    TEST_ASSERT_EQUAL_UINT32_MESSAGE(0, memdrv.closes_with_live_maps, what);
    TEST_ASSERT_EQUAL_MEMORY_MESSAGE(memdrv.pristine, memdrv.data, memdrv.size, what);
}

static const char * const true_color_files[] = {
    "A:src/test_files/binimages/cogwheel.ARGB8888.bin",
    "A:src/test_files/binimages/cogwheel.XRGB8888.bin",
    "A:src/test_files/binimages/cogwheel.RGB888.bin",
    "A:src/test_files/binimages/cogwheel.RGB565.bin",
#if !LV_USE_DRAW_VG_LITE    /*The VG-Lite decoder converts RGB565A8 itself, reading the file*/
    "A:src/test_files/binimages/cogwheel.RGB565A8.bin",
#endif
};

void test_bin_decoder_map_true_color(void)
{
    for(size_t i = 0; i < sizeof(true_color_files) / sizeof(true_color_files[0]); i++) {
        const char * file = true_color_files[i];

        /*The reference: the same file through a drive that can't map*/
        render_to(file, &snapshot_ref);

        /*The pixels are taken from the mapping: the decoder's file only reads the header.
         *Other decoders probing the file (e.g. FFmpeg) read through handles they don't map.*/
        memdrv_reload(file, true, 0);
        render_to(memdrv_path(), &snapshot_cmp);
        assert_same_frame(file);
        TEST_ASSERT_TRUE_MESSAGE(memdrv.maps > 0, file);
        TEST_ASSERT_LESS_OR_EQUAL_UINT32_MESSAGE(2 * sizeof(lv_image_header_t), memdrv.mapped_handle_read_bytes, file);
        assert_mappings_released(file);
    }
}

void test_bin_decoder_map_draws_something(void)
{
    /*Guards the comparisons above: an empty screen differs from the drawn image*/
    render_to(true_color_files[0], &snapshot_ref);
    lv_obj_clean(lv_screen_active());
    lv_obj_invalidate(lv_screen_active());
    lv_refr_now(NULL);
    lv_draw_buf_t * fb = lv_display_get_buf_active(lv_display_get_default());
    lv_draw_buf_mapping_t mapping;
    TEST_ASSERT_EQUAL(LV_RESULT_OK, lv_draw_buf_map(fb, NULL, LV_DRAW_BUF_ACCESS_READ, &mapping));
    int diff = lv_memcmp(snapshot_ref, mapping.data, frame_size());
    lv_draw_buf_unmap(&mapping);
    TEST_ASSERT_NOT_EQUAL(0, diff);
}

void test_bin_decoder_map_unaligned(void)
{
    /*A mapping that doesn't meet LV_DRAW_BUF_ALIGN still draws the same image*/
    for(size_t i = 0; i < sizeof(true_color_files) / sizeof(true_color_files[0]); i++) {
        const char * file = true_color_files[i];
        render_to(file, &snapshot_ref);

        for(uint32_t misalign = 1; misalign <= 3; misalign++) {
            memdrv_reload(file, true, misalign);
            render_to(memdrv_path(), &snapshot_cmp);
            assert_same_frame(file);
            assert_mappings_released(file);
        }
    }
}

void test_bin_decoder_map_not_implemented(void)
{
    /*A drive whose map_cb declines the file falls back to reading it*/
    for(size_t i = 0; i < sizeof(true_color_files) / sizeof(true_color_files[0]); i++) {
        const char * file = true_color_files[i];
        render_to(file, &snapshot_ref);

        memdrv_reload(file, false, 0);
        render_to(memdrv_path(), &snapshot_cmp);
        assert_same_frame(file);
        TEST_ASSERT_EQUAL_UINT32_MESSAGE(0, memdrv.maps, file);
    }
}

void test_bin_decoder_map_other_formats(void)
{
    /*Indexed, alpha-only and compressed images draw the same from a drive that can map*/
    static const char * const files[] = {
        "A:src/test_files/binimages/cogwheel.I1.bin",
        "A:src/test_files/binimages/cogwheel.I2.bin",
        "A:src/test_files/binimages/cogwheel.I4.bin",
        "A:src/test_files/binimages/cogwheel.I8.bin",
        "A:src/test_files/binimages/cogwheel.A8.bin",
        /*Not L8: unmapped L8 files don't open with LV_BIN_DECODER_RAM_LOAD, mapped ones draw like a variable*/
        "A:src/test_files/lz4_compressed/cogwheel.ARGB8888.bin",
        "A:src/test_files/lz4_compressed/cogwheel.RGB565A8.bin",
        "A:src/test_files/lz4_compressed/cogwheel.I4.bin",
        "A:src/test_files/rle_compressed/cogwheel.A8.bin",
    };
    for(size_t i = 0; i < sizeof(files) / sizeof(files[0]); i++) {
        render_to(files[i], &snapshot_ref);

        memdrv_reload(files[i], true, 0);
        render_to(memdrv_path(), &snapshot_cmp);
        assert_same_frame(files[i]);
        assert_mappings_released(files[i]);
    }
}

void test_bin_decoder_map_no_leak(void)
{
    /*Drawing a mapped image again and again keeps the memory and the mappings balanced*/
    memdrv_load("A:src/test_files/binimages/cogwheel.RGB565A8.bin", true, 0);
    const char * path = memdrv_path();
    render_to(path, &snapshot_ref);
    render_to(path, &snapshot_cmp); /*Allocates the snapshot outside the measured window*/

    size_t mem_before = lv_test_get_free_mem();
    for(uint32_t i = 0; i < 20; i++) {
        render_to(path, &snapshot_cmp);
    }
    TEST_ASSERT_MEM_LEAK_LESS_THAN(mem_before, 0);
    assert_mappings_released("repeated draws");
}
void test_bin_decoder_map_premultiply(void)
{
    /*A mapping is read-only: premultiplying a mapped image works on a copy*/
    static const struct {
        const char * file;
        bool use_indexed;
    } cases[] = {
        { "A:src/test_files/binimages/cogwheel.ARGB8888.bin", false },
#if !LV_USE_DRAW_VG_LITE
        { "A:src/test_files/binimages/cogwheel.RGB565A8.bin", false },
#endif
#if LV_BIN_DECODER_RAM_LOAD
        { "A:src/test_files/binimages/cogwheel.I8.bin", true },     /*The palette (use_indexed needs RAM_LOAD)*/
#endif
    };
    for(size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); i++) {
        const char * file = cases[i].file;
        memdrv_reload(file, true, 0);

        const lv_image_decoder_args_t args = {
            .no_cache = true,
            .premultiply = true,
            .use_indexed = cases[i].use_indexed,
        };
        TEST_ASSERT_EQUAL_MESSAGE(LV_RESULT_OK, lv_image_decoder_open(&map_dsc, memdrv_path(), display_ifc(), &args),
                                  file);
        map_dsc_open = true;
        TEST_ASSERT_TRUE_MESSAGE(memdrv.maps > 0, file);
        TEST_ASSERT_NOT_NULL_MESSAGE(map_dsc.decoded, file);
        TEST_ASSERT_TRUE_MESSAGE(lv_draw_buf_has_flag(map_dsc.decoded, LV_IMAGE_FLAGS_PREMULTIPLIED), file);

        lv_image_decoder_close(&map_dsc);
        map_dsc_open = false;
        assert_mappings_released(file);
    }
}

void test_bin_decoder_map_truncated(void)
{
    /*A mapped file shorter than its header says doesn't open, and nothing is read past its end*/
    static const struct {
        const char * file;
        uint32_t keep;  /*Bytes after the image header, 0: the whole file but its last byte*/
    } cases[] = {
        { "A:src/test_files/binimages/cogwheel.ARGB8888.bin", 0 },
        { "A:src/test_files/binimages/cogwheel.XRGB8888.bin", 0 },
        { "A:src/test_files/binimages/cogwheel.RGB888.bin", 0 },
        { "A:src/test_files/binimages/cogwheel.RGB565.bin", 0 },
        { "A:src/test_files/binimages/cogwheel.RGB565A8.bin", 0 },  /*Short in the alpha plane*/
        { "A:src/test_files/binimages/cogwheel.L8.bin", 0 },
        { "A:src/test_files/binimages/cogwheel.A8.bin", 0 },
        { "A:src/test_files/binimages/cogwheel.I1.bin", 0 },
        { "A:src/test_files/binimages/cogwheel.I2.bin", 0 },
        { "A:src/test_files/binimages/cogwheel.I4.bin", 0 },
        { "A:src/test_files/binimages/cogwheel.I8.bin", 0 },
        { "A:src/test_files/binimages/cogwheel.I8.bin", 2 },        /*Short in the palette*/
        { "A:src/test_files/lz4_compressed/cogwheel.ARGB8888.bin", 0 },
        { "A:src/test_files/lz4_compressed/cogwheel.ARGB8888.bin", 2 },    /*Short in the compression header*/
        { "A:src/test_files/rle_compressed/cogwheel.A8.bin", 2 },
    };
    for(size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); i++) {
        const char * file = cases[i].file;
        for(uint32_t use_indexed = 0; use_indexed <= 1; use_indexed++) {
            uint32_t size = 0;
            TEST_ASSERT_EQUAL(LV_FS_RES_OK, lv_fs_path_get_size(file, &size));
            uint32_t cut = cases[i].keep ? size - sizeof(lv_image_header_t) - cases[i].keep : 1;
            memdrv_load_truncated(file, cut);

            const lv_image_decoder_args_t args = { .no_cache = true, .use_indexed = use_indexed };
            lv_result_t res = lv_image_decoder_open(&map_dsc, memdrv_path(), display_ifc(), &args);
            map_dsc_open = res == LV_RESULT_OK;
            TEST_ASSERT_NOT_EQUAL_MESSAGE(LV_RESULT_OK, res, file);
            assert_mappings_released(file);
        }
    }
}

void test_bin_decoder_map_size_overflow(void)
{
    /*An RGB565A8 header whose data size wraps past 32 bits doesn't open on a few bytes of data*/
#if LV_USE_DRAW_VG_LITE
    TEST_IGNORE_MESSAGE("the VG-Lite decoder converts RGB565A8 itself");
#endif
    lv_image_header_t header = {
        .magic = LV_IMAGE_HEADER_MAGIC,
        .cf = LV_COLOR_FORMAT_RGB565A8,
        .w = 23307,
        .h = 61426,
        .stride = 46614,    /*stride * h * 3 / 2 is 2^32 + 50*/
    };
    uint8_t file[sizeof(header) + 50] = {0};
    lv_memcpy(file, &header, sizeof(header));
    memdrv_load_bytes(file, sizeof(file));

    const lv_image_decoder_args_t args = { .no_cache = true };
    lv_result_t res = lv_image_decoder_open(&map_dsc, memdrv_path(), display_ifc(), &args);
    map_dsc_open = res == LV_RESULT_OK;
    TEST_ASSERT_NOT_EQUAL(LV_RESULT_OK, res);
    assert_mappings_released("size overflow");
}

/*---------------------------------------------------------------------------------------------
 * Decoding by area.
 * Without LV_BIN_DECODER_RAM_LOAD the draw path decodes indexed images line by line, whatever
 * holds them: a variable, a mapped file or a file read through lv_fs. Each line must equal the
 * same line of the image expanded by hand. The VG-Lite decoder opens indexed images itself, so
 * these test the bin decoder only without it.
 *-------------------------------------------------------------------------------------------*/
#define BY_AREA_TESTABLE (!LV_USE_DRAW_VG_LITE)
#if BY_AREA_TESTABLE

static lv_image_decoder_dsc_t by_area_dsc;
static bool by_area_dsc_open;
static uint8_t * by_area_whole;     /*The reference image, ARGB8888, `w * 4` bytes a line*/
static uint8_t * by_area_file_buf;  /*The bytes of the image file*/
static uint32_t by_area_file_size;

static void by_area_cleanup(void)
{
    if(by_area_dsc_open) lv_image_decoder_close(&by_area_dsc);
    by_area_dsc_open = false;
    if(by_area_whole) lv_free(by_area_whole);
    by_area_whole = NULL;
    if(by_area_file_buf) lv_free(by_area_file_buf);
    by_area_file_buf = NULL;
}

/*Expand an I4 image (palette then indices, `stride` bytes a line) into ARGB8888 by hand, so the
 *reference doesn't depend on the decoder or on LV_BIN_DECODER_RAM_LOAD*/
static void by_area_expand_i4(const uint8_t * data, uint32_t w, uint32_t h, uint32_t stride)
{
    const lv_color32_t * palette = (const lv_color32_t *)data;
    const uint8_t * indices = data + 16 * sizeof(lv_color32_t);
    by_area_whole = lv_malloc(w * h * 4);
    TEST_ASSERT_NOT_NULL(by_area_whole);
    lv_color32_t * px = (lv_color32_t *)by_area_whole;
    for(uint32_t y = 0; y < h; y++) {
        for(uint32_t x = 0; x < w; x++) {
            uint8_t byte = indices[y * stride + x / 2];
            *px++ = palette[(x & 1) ? (byte & 0x0F) : (byte >> 4)];
        }
    }
}

/*Load an I4 file and expand it (the file leaves the stride 0: lines are packed)*/
static void by_area_load_file(const char * file)
{
    uint32_t size = 0;
    TEST_ASSERT_EQUAL(LV_FS_RES_OK, lv_fs_path_get_size(file, &size));
    by_area_file_buf = lv_malloc(size);
    TEST_ASSERT_NOT_NULL(by_area_file_buf);
    TEST_ASSERT_EQUAL(LV_FS_RES_OK, lv_fs_load_to_buf(by_area_file_buf, size, file));
    by_area_file_size = size;
    const lv_image_header_t * header = (const lv_image_header_t *)by_area_file_buf;
    by_area_expand_i4(by_area_file_buf + sizeof(lv_image_header_t), header->w, header->h, (header->w + 1) / 2);
}

/*Open `src` with the indexed image converted to ARGB8888*/
static void by_area_open(const void * src)
{
    lv_image_cache_drop(src);
    const lv_image_decoder_args_t args = { .no_cache = true, .use_indexed = false };
    TEST_ASSERT_EQUAL(LV_RESULT_OK, lv_image_decoder_open(&by_area_dsc, src, display_ifc(), &args));
    by_area_dsc_open = true;
}

/*Decode the open image line by line and compare every line with the reference*/
static void by_area_check_lines(void)
{
    int32_t w = by_area_dsc.header.w;
    int32_t h = by_area_dsc.header.h;
    const lv_area_t full = {0, 0, w - 1, h - 1};
    lv_area_t decoded_area = {LV_COORD_MIN, LV_COORD_MIN, LV_COORD_MIN, LV_COORD_MIN};

    int32_t lines = 0;
    while(lv_bin_decoder_get_area(by_area_dsc.decoder, &by_area_dsc, display_ifc(), &full,
                                  &decoded_area) == LV_RESULT_OK) {
        TEST_ASSERT_EQUAL_INT32(lines, decoded_area.y1);
        TEST_ASSERT_EQUAL_INT32(decoded_area.y1, decoded_area.y2);
        TEST_ASSERT_EQUAL_INT32(0, decoded_area.x1);
        TEST_ASSERT_EQUAL_INT32(w - 1, decoded_area.x2);
        lv_draw_buf_mapping_t mapping;
        TEST_ASSERT_EQUAL(LV_RESULT_OK, lv_draw_buf_map((lv_draw_buf_t *)by_area_dsc.decoded, NULL,
                                                        LV_DRAW_BUF_ACCESS_READ, &mapping));
        int diff = lv_memcmp(by_area_whole + decoded_area.y1 * w * 4, mapping.data, w * 4);
        lv_draw_buf_unmap(&mapping);
        TEST_ASSERT_EQUAL_INT(0, diff);
        lines++;
    }
    TEST_ASSERT_EQUAL_INT32(h, lines);
}

#else
static void by_area_cleanup(void)
{
}
#endif /*BY_AREA_TESTABLE*/

void test_bin_decoder_by_area_variable(void)
{
#if BY_AREA_TESTABLE
    LV_IMAGE_DECLARE(test_image_cogwheel_i4);
    by_area_expand_i4(test_image_cogwheel_i4.data, test_image_cogwheel_i4.header.w, test_image_cogwheel_i4.header.h,
                      test_image_cogwheel_i4.header.stride);
    by_area_open(&test_image_cogwheel_i4);
    by_area_check_lines();
#else
    TEST_IGNORE_MESSAGE("needs the bin decoder for indexed images, not LV_USE_DRAW_VG_LITE");
#endif
}

void test_bin_decoder_by_area_mapped_file(void)
{
#if BY_AREA_TESTABLE
    by_area_load_file("A:src/test_files/binimages/cogwheel.I4.bin");

    /*A buffer-backed file is always mapped*/
    static lv_fs_path_ex_t path;
    lv_fs_make_path_from_buffer(&path, LV_FS_MEMFS_LETTER, by_area_file_buf, by_area_file_size, "bin");
    by_area_open((const char *)&path);
    by_area_check_lines();
#else
    TEST_IGNORE_MESSAGE("needs the bin decoder for indexed images, not LV_USE_DRAW_VG_LITE");
#endif
}

void test_bin_decoder_by_area_file(void)
{
#if BY_AREA_TESTABLE
    const char * file = "A:src/test_files/binimages/cogwheel.I4.bin";
    by_area_load_file(file);
    by_area_open(file);
    by_area_check_lines();
#else
    TEST_IGNORE_MESSAGE("needs the bin decoder for indexed images, not LV_USE_DRAW_VG_LITE");
#endif
}
#endif
