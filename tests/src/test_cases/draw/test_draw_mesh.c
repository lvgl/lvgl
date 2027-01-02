#if LV_BUILD_TEST
#include "../lvgl.h"
#include "unity/unity.h"

#if LV_USE_DRAW_SW_MESH
#define WIDTH 72
#define HEIGHT 8

static lv_obj_t * canvas;
static lv_draw_buf_t * pixels;
static lv_draw_mesh_dsc_t mesh;
static lv_mesh_vertex_t vertices[4];
static uint16_t indices[6];
static const lv_area_t grid = {0, 0, WIDTH - 1, HEIGHT - 1};

static void draw(void)
{
#if LV_USE_DRAW_NANOVG
    /*NanoVG has no software fallback. Prepare the pixels before uploading them. */
    TEST_ASSERT_EQUAL(LV_RESULT_OK, lv_draw_mesh_to_buf(pixels, &mesh, NULL));
#else
    lv_layer_t layer;
    lv_canvas_init_layer(canvas, &layer);
    lv_draw_mesh(&layer, &mesh);
    lv_canvas_finish_layer(canvas, &layer);
#endif
}

static void set_color(lv_color32_t color, lv_value_precise_t depth)
{
    for(uint32_t i = 0; i < 4; i++) {
        vertices[i].color = color;
        vertices[i].z = depth;
    }
}
#endif

void setUp(void)
{
#if LV_USE_DRAW_SW_MESH
    canvas = lv_canvas_create(lv_screen_active());
    pixels = lv_draw_buf_create(WIDTH, HEIGHT, LV_COLOR_FORMAT_XRGB8888, 0);
    TEST_ASSERT_NOT_NULL(pixels);
    lv_canvas_set_draw_buf(canvas, pixels);
    lv_canvas_fill_bg(canvas, lv_color_black(), LV_OPA_COVER);
    lv_draw_mesh_dsc_init(&mesh);
    TEST_ASSERT_EQUAL(LV_RESULT_OK, lv_mesh_init_grid(&mesh, vertices, 4, indices, 6, 1, 1, &grid));
#endif
}

void tearDown(void)
{
#if LV_USE_DRAW_SW_MESH
    lv_obj_delete(canvas);
    lv_draw_buf_destroy(pixels);
#endif
}

void test_mesh_offscreen_clip_and_storage(void)
{
#if LV_USE_DRAW_SW_MESH
    lv_area_t clip = {-1, 1, 2, 3};
    TEST_ASSERT_EQUAL(LV_RESULT_OK, lv_draw_mesh_to_buf(pixels, &mesh, &clip));
    TEST_ASSERT_EQUAL(255, lv_canvas_get_px(canvas, 0, 1).red);
    TEST_ASSERT_EQUAL(255, lv_canvas_get_px(canvas, 2, 3).red);
    TEST_ASSERT_EQUAL(0, lv_canvas_get_px(canvas, 0, 0).red);
    TEST_ASSERT_EQUAL(0, lv_canvas_get_px(canvas, 3, 3).red);

    lv_draw_buf_t short_buf = *pixels;
    short_buf.data_size = short_buf.header.stride * HEIGHT - 1;
    TEST_ASSERT_EQUAL(LV_RESULT_INVALID, lv_draw_mesh_to_buf(&short_buf, &mesh, NULL));
    mesh.texture = pixels;
    TEST_ASSERT_EQUAL(LV_RESULT_INVALID, lv_draw_mesh_to_buf(pixels, &mesh, NULL));
    TEST_ASSERT_EQUAL(0, lv_canvas_get_px(canvas, 0, 0).red);
#endif
}

void test_mesh_shared_edge_has_one_owner(void)
{
#if LV_USE_DRAW_SW_MESH
    /*The diagonal passes through pixel centers. A crack reads zero and
     *double blending reads about 191 instead of 128.*/
    mesh.opa = 128;
    draw();
    for(int32_t y = 0; y < HEIGHT; y++) {
        for(int32_t x = 0; x < WIDTH; x++) {
            TEST_ASSERT_UINT8_WITHIN(2, 128, lv_canvas_get_px(canvas, x, y).red);
        }
    }
#endif
}

void test_mesh_flat_and_interpolated_colors_on_adjacent_faces(void)
{
#if LV_USE_DRAW_SW_MESH
    /*Only the second triangle includes the tinted lower left vertex.
     *Its multiplier must be interpolated even after a flat white face. */
    vertices[2].color = lv_color32_make(0, 255, 255, 255);
    draw();
    TEST_ASSERT_EQUAL(255, lv_canvas_get_px(canvas, WIDTH - 1, 0).red);
    TEST_ASSERT_UINT8_WITHIN(1, 18, lv_canvas_get_px(canvas, 0, HEIGHT - 1).red);

    uint8_t data[] = {144, 0, 0, 0};
    lv_draw_buf_t texture;
    TEST_ASSERT_EQUAL(LV_RESULT_OK, lv_draw_buf_init(&texture, 1, 1, LV_COLOR_FORMAT_L8, 4, data, sizeof(data)));
    mesh.texture = &texture;
    draw();
    TEST_ASSERT_EQUAL(144, lv_canvas_get_px(canvas, WIDTH - 1, 0).red);
    TEST_ASSERT_UINT8_WITHIN(1, 10, lv_canvas_get_px(canvas, 0, HEIGHT - 1).red);
    TEST_ASSERT_EQUAL(144, lv_canvas_get_px(canvas, 0, HEIGHT - 1).green);
#endif
}

void test_mesh_translation_culling_and_pick(void)
{
#if LV_USE_DRAW_SW_MESH
    mesh.offset.x = -4;
    mesh.offset.y = 2;
    uint16_t reversed[] = {0, 3, 1, 0, 3, 2};
    mesh.indices = reversed;
    mesh.cull_back = true;
    draw();

    lv_area_t bounds;
    TEST_ASSERT_TRUE(lv_draw_mesh_get_bounds(&mesh, &bounds));
    TEST_ASSERT_EQUAL(-4, bounds.x1);
    TEST_ASSERT_EQUAL(WIDTH - 5, bounds.x2);
    TEST_ASSERT_EQUAL(0, lv_canvas_get_px(canvas, 0, 1).red);
    TEST_ASSERT_EQUAL(255, lv_canvas_get_px(canvas, 0, 6).red);
    TEST_ASSERT_EQUAL(0, lv_canvas_get_px(canvas, 50, 3).red);

    lv_point_t point = {50, 3};
    lv_mesh_hit_t hit;
    TEST_ASSERT_FALSE(lv_draw_mesh_hit_test(&mesh, &point, &hit));
    mesh.cull_back = false;
    TEST_ASSERT_TRUE(lv_draw_mesh_hit_test(&mesh, &point, &hit));
    TEST_ASSERT_EQUAL(0, hit.triangle);
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 54.5f / WIDTH, hit.u);
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 1.5f / HEIGHT, hit.v);
    draw();
    TEST_ASSERT_EQUAL(255, lv_canvas_get_px(canvas, point.x, point.y).red);
#endif
}

void test_mesh_wraps_negative_uv_with_padded_rows(void)
{
#if LV_USE_DRAW_SW_MESH
    uint8_t data[] = {1, 2, 3, 4, 0, 0, 0, 0, 21, 82, 153, 234, 0, 0, 0, 0};
    lv_draw_buf_t texture;
    TEST_ASSERT_EQUAL(LV_RESULT_OK, lv_draw_buf_init(&texture, 4, 2, LV_COLOR_FORMAT_L8, 8, data, sizeof(data)));
    mesh.texture = &texture;
    for(int32_t i = 0; i < 4; i++) {
        vertices[i].u = -0.375f;
        vertices[i].v = 1.25f;
    }

    draw();
    TEST_ASSERT_EQUAL(21, lv_canvas_get_px(canvas, 0, 0).red);
    mesh.wrap_u = LV_MESH_WRAP_REPEAT;
    draw();
    TEST_ASSERT_EQUAL(153, lv_canvas_get_px(canvas, 0, 0).red);
    mesh.wrap_u = LV_MESH_WRAP_MIRROR;
    mesh.wrap_v = LV_MESH_WRAP_REPEAT;
    draw();
    TEST_ASSERT_EQUAL(2, lv_canvas_get_px(canvas, 0, 0).red);
#endif
}

void test_mesh_bilinear_filter_ignores_hidden_rgb(void)
{
#if LV_USE_DRAW_SW_MESH
    lv_color32_t data[] = {lv_color32_make(255, 0, 0, 255), lv_color32_make(0, 0, 255, 0)};
    lv_draw_buf_t texture;
    TEST_ASSERT_EQUAL(LV_RESULT_OK, lv_draw_buf_init(&texture, 2, 1, LV_COLOR_FORMAT_ARGB8888, 8, data, sizeof(data)));
    mesh.texture = &texture;
    mesh.bilinear = true;
    for(int i = 0; i < 4; i++) vertices[i].u = 0.5f;
    draw();
    lv_color32_t c = lv_canvas_get_px(canvas, 2, 5);
    TEST_ASSERT_UINT8_WITHIN(2, 128, c.red);
    TEST_ASSERT_EQUAL(0, c.blue);
    data[1] = lv_color32_make(0, 0, 0, 0);
    texture.header.flags |= LV_IMAGE_FLAGS_PREMULTIPLIED;
    lv_canvas_fill_bg(canvas, lv_color_black(), LV_OPA_COVER);
    draw();
    TEST_ASSERT_EQUAL(c.red, lv_canvas_get_px(canvas, 2, 5).red);
#endif
}

void test_mesh_projected_uv_matches_texture_sample(void)
{
#if LV_USE_DRAW_SW_MESH
    uint8_t data[] = {0, 255, 0, 0};
    lv_draw_buf_t texture;
    TEST_ASSERT_EQUAL(LV_RESULT_OK, lv_draw_buf_init(&texture, 2, 1, LV_COLOR_FORMAT_L8, 4, data, sizeof(data)));
    mesh.texture = &texture;
    vertices[1].inv_w = vertices[3].inv_w = 0.5f;
    lv_point_t point = {40, 2};
    lv_mesh_hit_t hit;
    TEST_ASSERT_TRUE(lv_draw_mesh_hit_test(&mesh, &point, &hit));
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 40.5f / (2 * WIDTH - 40.5f), hit.u);
    draw();
    TEST_ASSERT_EQUAL(0, lv_canvas_get_px(canvas, point.x, point.y).red);
    TEST_ASSERT_EQUAL(255, lv_canvas_get_px(canvas, 50, 2).red);
#endif
}

void test_mesh_depth_clips_orders_and_preserves_padding(void)
{
#if LV_USE_DRAW_SW_MESH
    uint16_t storage[16] = {0};
    lv_mesh_depth_t depth;
    lv_area_t area = {2, 1, 7, 2};
    TEST_ASSERT_EQUAL(LV_RESULT_OK, lv_mesh_depth_init(&depth, storage, 16, 8, &area));
    mesh.depth = &depth;
    TEST_ASSERT_EQUAL(0, storage[6]);
    TEST_ASSERT_EQUAL(LV_MESH_DEPTH_CLEAR, storage[8]);
    set_color(lv_color32_make(255, 0, 0, 0), 0);
    draw();
    TEST_ASSERT_EQUAL(LV_MESH_DEPTH_CLEAR, storage[0]);
    set_color(lv_color32_make(255, 0, 0, 255), 1);
    draw();
    TEST_ASSERT_EQUAL(255, lv_canvas_get_px(canvas, 2, 1).red);
    TEST_ASSERT_EQUAL(0, lv_canvas_get_px(canvas, 8, 1).red);
    set_color(lv_color32_make(0, 255, 0, 255), 0.25f);
    draw();
    set_color(lv_color32_make(0, 0, 255, 255), 0.75f);
    draw();
    TEST_ASSERT_EQUAL(255, lv_canvas_get_px(canvas, 2, 1).green);

    lv_area_t clear = {-1, 1, 3, 1};
    lv_mesh_depth_clear(&depth, &clear);
    mesh.depth_read_only = true;
    draw();
    TEST_ASSERT_EQUAL(255, lv_canvas_get_px(canvas, 2, 1).blue);
    TEST_ASSERT_EQUAL(255, lv_canvas_get_px(canvas, 4, 1).green);
    TEST_ASSERT_EQUAL(255, lv_canvas_get_px(canvas, 2, 2).green);
    TEST_ASSERT_EQUAL(LV_MESH_DEPTH_CLEAR, storage[0]);
    TEST_ASSERT_EQUAL(0, storage[14]);
#endif
}

#endif
