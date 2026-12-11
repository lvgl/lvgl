/**
 * `flush_cb` gets a READ mapping of the rendered draw buffer, so a display can use buffers whose pixels the CPU
 * only reaches through a mapping. The mapping is released on the LVGL thread once the flush is seen finished:
 * never inside `lv_display_flush_ready()`, and always before the buffer is drawn into again
 */
#if LV_BUILD_TEST

#include "refr/lv_test_refr.h"

#define DISP_W  16
#define DISP_H  8

/*A display buffer whose map is a copy of its memory, so px_map shows whether flush_cb got the mapping.
 *Its memory stays in `data`: the SW unit draws into `data` directly*/
typedef struct {
    lv_draw_buf_t base;
    uint8_t * store;
    uint8_t * read_block;   /*The block of the live READ mapping, NULL if there's none*/
    uint32_t write_while_read_mapped;
} copy_buf_t;

static lv_display_t * g_disp;
static lv_display_t * g_default_before;
static lv_draw_buf_t * g_bufs[2];
static void * g_cpu_mem;

static uint32_t g_flush_cnt;
static const uint8_t * g_flush_px_map;
static const lv_draw_buf_t * g_flush_buf;
static uint32_t g_flush_read_maps;          /*READ mappings of the flushed buffer live during flush_cb*/
static bool g_flush_px_map_is_read_block;
static uint32_t g_flush_px[2];              /*First and last pixel seen in flush_cb*/
static bool g_defer_flush_ready;
static uint32_t g_waits_since_flush;       /*A wait returning means the flush is finished*/

/**********************
 *  COPY INTERFACE
 **********************/

static lv_draw_buf_t * copy_alloc_cb(const lv_draw_buf_interface_t * ifc, uint32_t w, uint32_t h,
                                     lv_color_format_t cf)
{
    LV_UNUSED(ifc);
    copy_buf_t * buf = lv_malloc_zeroed(sizeof(copy_buf_t));
    TEST_ASSERT_NOT_NULL(buf);
    buf->base.header.magic = LV_IMAGE_HEADER_MAGIC;
    buf->base.header.w = w;
    buf->base.header.h = h;
    buf->base.header.cf = cf;
    buf->base.header.stride = w * lv_color_format_get_size(cf);
    buf->base.header.flags = LV_IMAGE_FLAGS_ALLOCATED | LV_IMAGE_FLAGS_MODIFIABLE;
    buf->base.handlers = lv_draw_buf_get_handlers();
    buf->store = lv_malloc_zeroed(buf->base.header.stride * h);
    TEST_ASSERT_NOT_NULL(buf->store);
    buf->base.data = buf->store;
    buf->base.data_size = buf->base.header.stride * h;
    return &buf->base;
}

static void copy_free_cb(const lv_draw_buf_interface_t * ifc, lv_draw_buf_t * draw_buf)
{
    LV_UNUSED(ifc);
    copy_buf_t * buf = (copy_buf_t *)draw_buf;
    lv_free(buf->store);
    lv_free(buf);
}

static lv_result_t copy_map_cb(const lv_draw_buf_interface_t * ifc, lv_draw_buf_t * draw_buf, const lv_area_t * area,
                               lv_draw_buf_access_t access, lv_draw_buf_mapping_t * mapping)
{
    LV_UNUSED(ifc);
    copy_buf_t * buf = (copy_buf_t *)draw_buf;
    if(access != LV_DRAW_BUF_ACCESS_READ && buf->read_block) buf->write_while_read_mapped++;

    const uint32_t px_size = lv_color_format_get_size(draw_buf->header.cf);
    const uint32_t stride = lv_area_get_width(area) * px_size;
    uint8_t * block = lv_malloc(stride * lv_area_get_height(area));
    TEST_ASSERT_NOT_NULL(block);
    if(access != LV_DRAW_BUF_ACCESS_WRITE) {
        for(int32_t y = 0; y < lv_area_get_height(area); y++) {
            lv_memcpy(block + y * stride,
                      buf->store + (area->y1 + y) * draw_buf->header.stride + area->x1 * px_size, stride);
        }
    }
    if(access == LV_DRAW_BUF_ACCESS_READ) buf->read_block = block;
    mapping->data = block;
    mapping->stride = stride;
    return LV_RESULT_OK;
}

static void copy_unmap_cb(const lv_draw_buf_interface_t * ifc, lv_draw_buf_mapping_t * mapping)
{
    LV_UNUSED(ifc);
    copy_buf_t * buf = (copy_buf_t *)mapping->buf;
    const lv_area_t * area = &mapping->area;
    const uint32_t px_size = lv_color_format_get_size(mapping->cf);
    if(mapping->access != LV_DRAW_BUF_ACCESS_READ) {
        for(int32_t y = 0; y < lv_area_get_height(area); y++) {
            lv_memcpy(buf->store + (area->y1 + y) * buf->base.header.stride + area->x1 * px_size,
                      mapping->data + y * mapping->stride, mapping->stride);
        }
    }
    if(mapping->data == buf->read_block) buf->read_block = NULL;
    lv_free(mapping->data);
}

static const lv_draw_buf_interface_t g_copy_ifc = {
    .alloc_display_cb = copy_alloc_cb,
    .free_cb = copy_free_cb,
    .map_cb = copy_map_cb,
    .unmap_cb = copy_unmap_cb,
};

/**********************
 *  DISPLAY
 **********************/

static uint32_t px_at(const uint8_t * px_map, int32_t x, int32_t y)
{
    const uint32_t * row = (const uint32_t *)(px_map + y * DISP_W * 4);
    return row[x] & 0x00ffffff;
}

static void flush_cb(lv_display_t * disp, const lv_area_t * area, uint8_t * px_map)
{
    LV_UNUSED(area);
    g_flush_cnt++;
    g_waits_since_flush = 0;
    g_flush_px_map = px_map;
    g_flush_buf = lv_display_get_buf_active(disp);
    g_flush_read_maps = g_flush_buf->map_count - g_flush_buf->write_map_count;
    g_flush_px_map_is_read_block = g_flush_buf->ifc == &g_copy_ifc &&
                                   ((const copy_buf_t *)g_flush_buf)->read_block == px_map;
    if(px_map) {
        g_flush_px[0] = px_at(px_map, 0, 0);
        g_flush_px[1] = px_at(px_map, DISP_W - 1, DISP_H - 1);
    }
    if(!g_defer_flush_ready) lv_display_flush_ready(disp);
}

/*Waiting can't block in a test: returning means the flush is finished*/
static void flush_wait_cb(lv_display_t * disp)
{
    LV_UNUSED(disp);
    g_waits_since_flush++;
}

static void disp_create(uint32_t buf_cnt)
{
    g_default_before = lv_display_get_default();
    g_disp = lv_display_create(DISP_W, DISP_H);
    lv_display_set_default(g_default_before);
    /*The performance monitor would cover the whole display*/
    refr_hide_sysmon(g_disp);
    lv_display_set_color_format(g_disp, LV_COLOR_FORMAT_XRGB8888);
    for(uint32_t i = 0; i < buf_cnt; i++) {
        g_bufs[i] = lv_draw_buf_create_display(&g_copy_ifc, DISP_W, DISP_H, LV_COLOR_FORMAT_XRGB8888);
        TEST_ASSERT_NOT_NULL(g_bufs[i]);
    }
    lv_display_set_draw_buffers(g_disp, g_bufs[0], g_bufs[1], NULL);
    lv_display_set_render_mode(g_disp, LV_DISPLAY_RENDER_MODE_FULL);
    lv_display_set_flush_cb(g_disp, flush_cb);
    lv_display_set_flush_wait_cb(g_disp, flush_wait_cb);
}

static void frame(lv_color_t color)
{
    lv_obj_t * scr = lv_display_get_screen_active(g_disp);
    /*Without the theme's styles the screen is only this color*/
    lv_obj_remove_style_all(scr);
    lv_obj_set_style_bg_color(scr, color, 0);
    lv_obj_set_style_bg_opa(scr, LV_OPA_COVER, 0);
    lv_obj_invalidate(scr);
    lv_refr_now(g_disp);
}

static uint32_t live_mappings(void)
{
    uint32_t n = 0;
    for(uint32_t i = 0; i < 2; i++) {
        if(g_bufs[i]) n += g_bufs[i]->map_count;
    }
    return n;
}

static uint32_t writes_while_read_mapped(void)
{
    uint32_t n = 0;
    for(uint32_t i = 0; i < 2; i++) {
        if(g_bufs[i]) n += ((copy_buf_t *)g_bufs[i])->write_while_read_mapped;
    }
    return n;
}

void setUp(void)
{
    g_flush_cnt = 0;
    g_flush_px_map = NULL;
    g_flush_buf = NULL;
    g_flush_read_maps = 0;
    g_flush_px_map_is_read_block = false;
    g_flush_px[0] = 0;
    g_flush_px[1] = 0;
    g_defer_flush_ready = false;
    g_waits_since_flush = 0;
}

void tearDown(void)
{
    if(g_disp) {
        lv_display_flush_ready(g_disp);
        lv_display_delete(g_disp);
        g_disp = NULL;
    }
    for(uint32_t i = 0; i < 2; i++) {
        lv_draw_buf_destroy(g_bufs[i]);
        g_bufs[i] = NULL;
    }
    lv_free(g_cpu_mem);
    g_cpu_mem = NULL;
}

/**********************
 *  TESTS
 **********************/

/*On a CPU buffer the mapping is the buffer itself: px_map is its memory, nothing is copied*/
void test_refr_flush_px_map_of_a_cpu_buffer_is_its_memory(void)
{
    const uint32_t stride = lv_draw_buf_get_import_stride(lv_draw_buf_get_default_interface(), DISP_W,
                                                          LV_COLOR_FORMAT_XRGB8888);
    const uint32_t size = stride * DISP_H + LV_DRAW_BUF_ALIGN;
    g_cpu_mem = lv_malloc(size);
    TEST_ASSERT_NOT_NULL(g_cpu_mem);

    g_default_before = lv_display_get_default();
    g_disp = lv_display_create(DISP_W, DISP_H);
    lv_display_set_default(g_default_before);
    /*The performance monitor would cover the whole display*/
    refr_hide_sysmon(g_disp);
    lv_display_set_color_format(g_disp, LV_COLOR_FORMAT_XRGB8888);
    TEST_ASSERT_EQUAL(LV_RESULT_OK, lv_display_set_buffers(g_disp, g_cpu_mem, NULL, size,
                                                           LV_DISPLAY_RENDER_MODE_FULL));
    lv_display_set_flush_cb(g_disp, flush_cb);

    frame(lv_color_hex(0xff0000));

    TEST_ASSERT_EQUAL_UINT32(1, g_flush_cnt);
    lv_draw_buf_t * buf = lv_display_get_buf_active(g_disp);
    lv_draw_buf_mapping_t mapping;
    TEST_ASSERT_EQUAL(LV_RESULT_OK, lv_draw_buf_map(buf, NULL, LV_DRAW_BUF_ACCESS_READ, &mapping));
    const uint8_t * memory = mapping.data;
    lv_draw_buf_unmap(&mapping);
    TEST_ASSERT_EQUAL_PTR(memory, g_flush_px_map);
}

/*flush_cb gets the mapping, not the buffer's memory, and sees the rendered pixels through it*/
void test_refr_flush_px_map_is_the_mapping_not_the_memory(void)
{
    disp_create(1);
    frame(lv_color_hex(0xff0000));

    TEST_ASSERT_EQUAL_UINT32(1, g_flush_cnt);
    TEST_ASSERT_NOT_NULL(g_flush_px_map);
    TEST_ASSERT_EQUAL_PTR(g_bufs[0], g_flush_buf);
    TEST_ASSERT_TRUE(g_flush_px_map != g_bufs[0]->data);
    ASSERT_PX_EQ(0xff0000, g_flush_px[0]);
    ASSERT_PX_EQ(0xff0000, g_flush_px[1]);
}

/*px_map is a READ mapping of the flushed buffer, live for the whole flush_cb*/
void test_refr_flush_px_map_is_a_read_mapping(void)
{
    disp_create(1);
    frame(lv_color_hex(0x00ff00));

    TEST_ASSERT_EQUAL_UINT32(1, g_flush_read_maps);
    TEST_ASSERT_TRUE(g_flush_px_map_is_read_block);
}

/*lv_display_flush_ready() can run in an interrupt: it never unmaps*/
void test_refr_flush_ready_does_not_unmap(void)
{
    disp_create(1);
    g_defer_flush_ready = true;
    frame(lv_color_hex(0x0000ff));
    TEST_ASSERT_EQUAL_UINT32(1, g_flush_cnt);
    /*Nothing has seen the flush finished yet, so the mapping is still live*/
    TEST_ASSERT_EQUAL_UINT32(0, g_waits_since_flush);
    TEST_ASSERT_EQUAL_UINT32(1, g_bufs[0]->map_count);

    lv_display_flush_ready(g_disp);
    TEST_ASSERT_EQUAL_UINT32(1, g_bufs[0]->map_count);
}

/*Once the flush is finished, the next refresh releases the mapping before it draws into the buffer again*/
void test_refr_flush_mapping_is_released_before_the_buffer_is_drawn_again(void)
{
    disp_create(1);
    for(uint32_t i = 0; i < 3; i++) {
        frame(lv_color_hex(i == 1 ? 0x00ff00 : 0xff0000));
    }

    TEST_ASSERT_EQUAL_UINT32(3, g_flush_cnt);
    TEST_ASSERT_EQUAL_UINT32(0, writes_while_read_mapped());
    TEST_ASSERT_LESS_OR_EQUAL_UINT32(1, live_mappings());
    ASSERT_PX_EQ(0xff0000, g_flush_px[0]);
}

/*With two buffers the flushed one stays mapped while the other is drawn, until its flush is finished*/
void test_refr_flush_mapping_of_double_buffers(void)
{
    disp_create(2);
    g_defer_flush_ready = true;

    frame(lv_color_hex(0xff0000));
    TEST_ASSERT_EQUAL_PTR(g_bufs[0], g_flush_buf);
    lv_display_flush_ready(g_disp);

    frame(lv_color_hex(0x00ff00));
    TEST_ASSERT_EQUAL_PTR(g_bufs[1], g_flush_buf);
    ASSERT_PX_EQ(0x00ff00, g_flush_px[0]);
    lv_display_flush_ready(g_disp);

    frame(lv_color_hex(0x0000ff));
    TEST_ASSERT_EQUAL_PTR(g_bufs[0], g_flush_buf);
    ASSERT_PX_EQ(0x0000ff, g_flush_px[0]);
    lv_display_flush_ready(g_disp);

    TEST_ASSERT_EQUAL_UINT32(3, g_flush_cnt);
    TEST_ASSERT_EQUAL_UINT32(0, writes_while_read_mapped());
    TEST_ASSERT_LESS_OR_EQUAL_UINT32(1, live_mappings());
}

/*Deleting a display while a flush is pending releases the mapping, so its buffers can be freed*/
void test_refr_delete_display_mid_flush_releases_the_mapping(void)
{
    disp_create(1);
    g_defer_flush_ready = true;
    frame(lv_color_hex(0xff0000));

    lv_display_delete(g_disp);
    g_disp = NULL;
    TEST_ASSERT_EQUAL_UINT32(0, live_mappings());
}

/*Deleting a display after its last flush finished leaves no mapping either*/
void test_refr_delete_display_after_the_flush_releases_the_mapping(void)
{
    disp_create(2);
    frame(lv_color_hex(0xff0000));
    frame(lv_color_hex(0x00ff00));

    lv_display_delete(g_disp);
    g_disp = NULL;
    TEST_ASSERT_EQUAL_UINT32(0, live_mappings());
}

#endif
