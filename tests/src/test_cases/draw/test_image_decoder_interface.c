#if LV_BUILD_TEST
#include "../lvgl.h"
#include "../../lvgl_private.h"

#include "unity/unity.h"

/* A fake decoder opens `fake_img` and creates the decoded buffer with the interface it gets.
 * Two fake draw units, each with its own interface (a copy of the CPU one), draw two displays. Their image callback
 * decodes the image like the built-in units do, so the decoder sees the interface the draw path asks for. */

#define CANVAS_SIZE     20
#define IMG_SIZE        4
#define MAX_OPEN        4

typedef struct {
    lv_draw_unit_t base;
} fake_unit_t;

static uint8_t fake_img_data[IMG_SIZE * IMG_SIZE * 4];
static const lv_image_dsc_t fake_img = {
    .header = {
        .magic = LV_IMAGE_HEADER_MAGIC,
        .cf = LV_COLOR_FORMAT_ARGB8888,
        .w = IMG_SIZE,
        .h = IMG_SIZE,
        .stride = IMG_SIZE * 4,
    },
    .data = fake_img_data,
    .data_size = sizeof(fake_img_data),
};

static lv_image_decoder_t * fake_decoder;
static uint32_t open_cnt;
static const lv_draw_buf_interface_t * last_ifc;
static const lv_draw_buf_interface_t * last_get_area_ifc;

static lv_draw_buf_interface_t ifc_a;
static lv_draw_buf_interface_t ifc_b;
static fake_unit_t * unit_a;
static fake_unit_t * unit_b;
static lv_display_t * disp_a;
static lv_display_t * disp_b;
static lv_display_t * disp_main;
static lv_draw_buf_t * canvas_a_buf;
static lv_draw_buf_t * canvas_b_buf;

static lv_image_decoder_dsc_t opened[MAX_OPEN];
static uint32_t opened_cnt;

static lv_result_t fake_info(lv_image_decoder_t * decoder, lv_image_decoder_dsc_t * dsc, lv_image_header_t * header)
{
    LV_UNUSED(decoder);
    if(dsc->src != &fake_img) return LV_RESULT_INVALID;
    *header = fake_img.header;
    return LV_RESULT_OK;
}

static lv_result_t fake_open(lv_image_decoder_t * decoder, lv_image_decoder_dsc_t * dsc,
                             const lv_draw_buf_interface_t * ifc)
{
    open_cnt++;
    last_ifc = ifc;

    lv_draw_buf_t * decoded = lv_draw_buf_create_image(ifc, IMG_SIZE, IMG_SIZE, LV_COLOR_FORMAT_ARGB8888);
    if(decoded == NULL) return LV_RESULT_INVALID;
    dsc->decoded = decoded;

    if(dsc->args.no_cache || !lv_image_cache_is_enabled()) return LV_RESULT_OK;

    lv_image_cache_data_t search_key;
    search_key.src_type = dsc->src_type;
    search_key.src = dsc->src;
    search_key.slot.size = lv_draw_buf_calculate_size(decoded->header.w, decoded->header.h, decoded->header.cf,
                                                      decoded->header.stride);
    dsc->cache_entry = lv_image_decoder_add_to_cache(decoder, &search_key, ifc, decoded, NULL);
    if(dsc->cache_entry == NULL) {
        lv_draw_buf_destroy(decoded);
        dsc->decoded = NULL;
        return LV_RESULT_INVALID;
    }
    return LV_RESULT_OK;
}

static lv_result_t fake_get_area(lv_image_decoder_t * decoder, lv_image_decoder_dsc_t * dsc,
                                 const lv_draw_buf_interface_t * ifc, const lv_area_t * full_area,
                                 lv_area_t * decoded_area)
{
    LV_UNUSED(decoder);
    LV_UNUSED(dsc);
    LV_UNUSED(full_area);
    LV_UNUSED(decoded_area);
    last_get_area_ifc = ifc;
    return LV_RESULT_INVALID;
}

static void fake_close(lv_image_decoder_t * decoder, lv_image_decoder_dsc_t * dsc)
{
    LV_UNUSED(decoder);
    /*The cache frees the buffers it holds*/
    if(dsc->cache_entry == NULL) lv_draw_buf_destroy((lv_draw_buf_t *)dsc->decoded);
}

static void draw_core_nop(lv_layer_t * layer, const lv_draw_image_dsc_t * draw_dsc,
                          const lv_image_decoder_dsc_t * decoder_dsc, lv_draw_image_sup_t * sup,
                          const lv_area_t * img_coords, const lv_area_t * clipped_img_area, void * user_data)
{
    LV_UNUSED(layer);
    LV_UNUSED(draw_dsc);
    LV_UNUSED(decoder_dsc);
    LV_UNUSED(sup);
    LV_UNUSED(img_coords);
    LV_UNUSED(clipped_img_area);
    LV_UNUSED(user_data);
}

static void fake_draw_image(lv_draw_unit_t * draw_unit, lv_layer_t * layer, const lv_area_t * clip_area,
                            const lv_draw_image_dsc_t * dsc, const lv_area_t * coords)
{
    LV_UNUSED(draw_unit);
    lv_draw_image_normal_helper(layer, clip_area, dsc, coords, draw_core_nop, NULL, NULL);
}

static const lv_draw_unit_draw_cbs_t fake_draw_cbs = {
    .draw_image_cb = fake_draw_image,
};

static fake_unit_t * fake_unit_create(const char * name, lv_draw_buf_interface_t * ifc)
{
    fake_unit_t * u = lv_draw_create_unit(sizeof(fake_unit_t));
    u->base.name = name;
    u->base.draw_cbs = &fake_draw_cbs;
    u->base.buf_ifc = ifc;
    return u;
}

static void fake_unit_delete(fake_unit_t * fake)
{
    if(fake == NULL) return;
    lv_draw_global_info_t * info = &LV_GLOBAL_DEFAULT()->draw_info;
    lv_draw_unit_t ** u = &info->unit_head;
    while(*u && *u != &fake->base) u = &(*u)->next;
    TEST_ASSERT_NOT_NULL(*u);
    *u = fake->base.next;
    info->unit_cnt--;
    lv_free(fake);
}

static void flush_cb(lv_display_t * disp, const lv_area_t * area, uint8_t * px_map)
{
    LV_UNUSED(area);
    LV_UNUSED(px_map);
    lv_display_flush_ready(disp);
}

static lv_display_t * display_create(fake_unit_t * unit)
{
    lv_display_t * disp = lv_display_create(CANVAS_SIZE, CANVAS_SIZE);
    lv_display_set_default(disp_main);
    TEST_ASSERT_EQUAL(LV_RESULT_OK, lv_display_set_draw_unit(disp, &unit->base));
    TEST_ASSERT_EQUAL(LV_RESULT_OK, lv_display_create_draw_buffers(disp, 1, 0, LV_DISPLAY_RENDER_MODE_PARTIAL));
    lv_display_set_flush_cb(disp, flush_cb);
    return disp;
}

static lv_image_decoder_dsc_t * open_image(const lv_draw_buf_interface_t * ifc)
{
    TEST_ASSERT_LESS_THAN_UINT32(MAX_OPEN, opened_cnt);
    lv_image_decoder_dsc_t * dsc = &opened[opened_cnt];
    TEST_ASSERT_EQUAL(LV_RESULT_OK, lv_image_decoder_open(dsc, &fake_img, ifc, NULL));
    opened_cnt++;
    return dsc;
}

static void draw_image_on(lv_display_t * disp, lv_draw_buf_t ** buf)
{
    *buf = lv_draw_buf_create_image(lv_draw_buf_get_cpu_interface(), CANVAS_SIZE, CANVAS_SIZE,
                                    LV_COLOR_FORMAT_ARGB8888);
    lv_obj_t * canvas = lv_canvas_create(lv_display_get_screen_active(disp));
    lv_canvas_set_draw_buf(canvas, *buf);

    lv_layer_t layer;
    lv_canvas_init_layer(canvas, &layer);
    lv_draw_image_dsc_t dsc;
    lv_draw_image_dsc_init(&dsc);
    dsc.src = &fake_img;
    const lv_area_t area = {0, 0, IMG_SIZE - 1, IMG_SIZE - 1};
    lv_draw_image(&layer, &dsc, &area);
    lv_canvas_finish_layer(canvas, &layer);
}

void setUp(void)
{
    disp_main = lv_display_get_default();

    fake_decoder = lv_image_decoder_create();
    lv_image_decoder_set_info_cb(fake_decoder, fake_info);
    lv_image_decoder_set_open_cb(fake_decoder, fake_open);
    lv_image_decoder_set_get_area_cb(fake_decoder, fake_get_area);
    lv_image_decoder_set_close_cb(fake_decoder, fake_close);
    fake_decoder->name = "FAKE";

    ifc_a = *lv_draw_buf_get_cpu_interface();
    ifc_b = *lv_draw_buf_get_cpu_interface();
    unit_a = fake_unit_create("FAKE_A", &ifc_a);
    unit_b = fake_unit_create("FAKE_B", &ifc_b);

    open_cnt = 0;
    last_ifc = NULL;
    last_get_area_ifc = NULL;
}

void tearDown(void)
{
    uint32_t i;
    for(i = 0; i < opened_cnt; i++) lv_image_decoder_close(&opened[i]);
    opened_cnt = 0;

    lv_display_delete(disp_a);
    disp_a = NULL;
    lv_display_delete(disp_b);
    disp_b = NULL;
    lv_draw_buf_destroy(canvas_a_buf);
    canvas_a_buf = NULL;
    lv_draw_buf_destroy(canvas_b_buf);
    canvas_b_buf = NULL;

    /*Drops the entries of all interfaces*/
    lv_image_cache_drop(&fake_img);
    lv_image_decoder_delete(fake_decoder);
    fake_decoder = NULL;

    fake_unit_delete(unit_b);
    unit_b = NULL;
    fake_unit_delete(unit_a);
    unit_a = NULL;
}

void test_image_decoder_interface_open_cb_gets_interface(void)
{
    lv_image_decoder_dsc_t * dsc = open_image(&ifc_a);

    TEST_ASSERT_EQUAL_UINT32(1, open_cnt);
    TEST_ASSERT_EQUAL_PTR(&ifc_a, last_ifc);
    TEST_ASSERT_EQUAL_PTR(&ifc_a, dsc->decoded->ifc);
}

void test_image_decoder_interface_get_area_cb_gets_interface(void)
{
    lv_image_decoder_dsc_t * dsc = open_image(&ifc_a);

    const lv_area_t full_area = {0, 0, IMG_SIZE - 1, IMG_SIZE - 1};
    lv_area_t decoded_area = {LV_COORD_MIN, LV_COORD_MIN, LV_COORD_MIN, LV_COORD_MIN};
    lv_image_decoder_get_area(dsc, &full_area, &decoded_area);

    TEST_ASSERT_EQUAL_PTR(&ifc_a, last_get_area_ifc);
}

void test_image_decoder_interface_cache_per_interface(void)
{
    if(!lv_image_cache_is_enabled()) TEST_IGNORE_MESSAGE("needs the image cache");

    lv_image_decoder_dsc_t * on_a = open_image(&ifc_a);
    lv_image_decoder_dsc_t * on_b = open_image(&ifc_b);

    /*Another interface decodes again, into its own buffer*/
    TEST_ASSERT_EQUAL_UINT32(2, open_cnt);
    TEST_ASSERT_EQUAL_PTR(&ifc_a, on_a->decoded->ifc);
    TEST_ASSERT_EQUAL_PTR(&ifc_b, on_b->decoded->ifc);

    /*Both entries stay: the first interface finds its own again*/
    lv_image_decoder_dsc_t * again_a = open_image(&ifc_a);
    TEST_ASSERT_EQUAL_UINT32(2, open_cnt);
    TEST_ASSERT_EQUAL_PTR(on_a->decoded, again_a->decoded);
}

void test_image_decoder_interface_drop_all_interfaces(void)
{
    if(!lv_image_cache_is_enabled()) TEST_IGNORE_MESSAGE("needs the image cache");

    open_image(&ifc_a);
    open_image(&ifc_b);
    uint32_t i;
    for(i = 0; i < opened_cnt; i++) lv_image_decoder_close(&opened[i]);
    opened_cnt = 0;

    lv_image_cache_drop(&fake_img);

    open_image(&ifc_a);
    open_image(&ifc_b);
    TEST_ASSERT_EQUAL_UINT32(4, open_cnt);
}

void test_image_decoder_interface_draw_uses_display_interface(void)
{
    disp_a = display_create(unit_a);
    disp_b = display_create(unit_b);

    draw_image_on(disp_a, &canvas_a_buf);
    TEST_ASSERT_EQUAL_PTR(&ifc_a, last_ifc);

    draw_image_on(disp_b, &canvas_b_buf);
    TEST_ASSERT_EQUAL_PTR(&ifc_b, last_ifc);
}

#endif
