#if LV_BUILD_TEST
#include "../../lvgl_private.h"

#if LV_USE_GLTF

#include "unity/unity.h"

#include <stdio.h>

#define ASSET(name) "A:src/test_assets/gltf/generated/" name
#define RAW_ASSET_PATH(name) "src/test_assets/gltf/generated/" name

static lv_gltf_model_loader_t * image_loader;
static lv_gltf_model_t * loaded_model;

/* The first pixel of checker() in gen_gltf_assets.py */
static const uint8_t checker_first_pixel[4] = { 64, 64, 255, 255 };

void setUp(void)
{
}

void tearDown(void)
{
    lv_gltf_model_delete(loaded_model);
    loaded_model = NULL;
    lv_gltf_model_loader_delete(image_loader);
    image_loader = NULL;
    lv_obj_clean(lv_screen_active());
}

static lv_gltf_model_t * load(const char * path)
{
    lv_gltf_model_t * model = lv_gltf_data_load_from_file(path, NULL);
    TEST_ASSERT_NOT_NULL(model);
    return model;
}

/* Reads a whole asset into memory so that the byte array loader can be tested */
static uint8_t * read_asset(const char * path, size_t * size_out)
{
    FILE * f = fopen(path, "rb");
    TEST_ASSERT_NOT_NULL(f);
    TEST_ASSERT_EQUAL(0, fseek(f, 0, SEEK_END));
    long size = ftell(f);
    TEST_ASSERT_GREATER_THAN(0, size);
    rewind(f);

    uint8_t * buf = lv_malloc((size_t)size);
    TEST_ASSERT_NOT_NULL(buf);
    TEST_ASSERT_EQUAL((size_t)size, fread(buf, 1, (size_t)size, f));
    fclose(f);

    *size_out = (size_t)size;
    return buf;
}

/* Reads the first pixel of an image of a model, which the loader finds by its file and index */
static void assert_first_pixel(const char * path, uint32_t image_index, const uint8_t expected[4])
{
    char name[256];
    lv_snprintf(name, sizeof(name), "%s_img_%" LV_PRIu32, path, image_index);
    GLuint texture = lv_gltf_model_loader_get_texture(image_loader, lv_opengl_shader_hash(name));
    TEST_ASSERT_NOT_EQUAL(GL_NONE, texture);

    uint8_t pixel[4] = { 0 };
    GLint prev_framebuffer = 0;
    GLuint framebuffer = 0;
    glGetIntegerv(GL_FRAMEBUFFER_BINDING, &prev_framebuffer);
    glGenFramebuffers(1, &framebuffer);
    glBindFramebuffer(GL_FRAMEBUFFER, framebuffer);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, texture, 0);
    GLenum status = glCheckFramebufferStatus(GL_FRAMEBUFFER);
    glReadPixels(0, 0, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, pixel);
    glBindFramebuffer(GL_FRAMEBUFFER, (GLuint)prev_framebuffer);
    glDeleteFramebuffers(1, &framebuffer);

    TEST_ASSERT_EQUAL_HEX32(GL_FRAMEBUFFER_COMPLETE, status);
    TEST_ASSERT_EQUAL_HEX8_ARRAY_MESSAGE(expected, pixel, 4, name);
}

/* Counts the textures that exist in the OpenGL context */
static uint32_t count_textures(void)
{
    uint32_t count = 0;
    for(GLuint id = 1; id < 1024; id++) {
        if(glIsTexture(id)) count++;
    }
    return count;
}

void test_gltf_model_load_from_file(void)
{
    lv_gltf_model_t * model = load(ASSET("minimal_triangle.gltf"));

    TEST_ASSERT_EQUAL(1, lv_gltf_model_get_mesh_count(model));
    TEST_ASSERT_EQUAL(1, lv_gltf_model_get_material_count(model));
    TEST_ASSERT_EQUAL(1, lv_gltf_model_get_node_count(model));
    TEST_ASSERT_EQUAL(1, lv_gltf_model_get_scene_count(model));
    TEST_ASSERT_EQUAL(0, lv_gltf_model_get_image_count(model));
    TEST_ASSERT_EQUAL(0, lv_gltf_model_get_texture_count(model));
    TEST_ASSERT_EQUAL(0, lv_gltf_model_get_camera_count(model));
    TEST_ASSERT_EQUAL(0, lv_gltf_model_get_animation_count(model));

    lv_gltf_model_delete(model);
}

/* The .glb holds the same model as the .gltf, only in the binary container */
void test_gltf_model_load_glb_matches_gltf(void)
{
    lv_gltf_model_t * gltf = load(ASSET("minimal_triangle.gltf"));
    lv_gltf_model_t * glb = load(ASSET("minimal_triangle.glb"));

    TEST_ASSERT_EQUAL(lv_gltf_model_get_mesh_count(gltf), lv_gltf_model_get_mesh_count(glb));
    TEST_ASSERT_EQUAL(lv_gltf_model_get_material_count(gltf), lv_gltf_model_get_material_count(glb));
    TEST_ASSERT_EQUAL(lv_gltf_model_get_node_count(gltf), lv_gltf_model_get_node_count(glb));
    TEST_ASSERT_EQUAL(lv_gltf_model_get_scene_count(gltf), lv_gltf_model_get_scene_count(glb));

    lv_gltf_model_delete(glb);
    lv_gltf_model_delete(gltf);
}

void test_gltf_model_load_from_bytes(void)
{
    size_t size = 0;
    uint8_t * bytes = read_asset(RAW_ASSET_PATH("minimal_triangle.glb"), &size);

    lv_gltf_model_t * model = lv_gltf_data_load_from_bytes(bytes, size, NULL);
    TEST_ASSERT_NOT_NULL(model);
    TEST_ASSERT_EQUAL(1, lv_gltf_model_get_mesh_count(model));
    TEST_ASSERT_EQUAL(1, lv_gltf_model_get_node_count(model));

    lv_gltf_model_delete(model);
    lv_free(bytes);
}

void test_gltf_model_load_json_from_bytes(void)
{
    size_t size = 0;
    uint8_t * bytes = read_asset(RAW_ASSET_PATH("minimal_triangle.gltf"), &size);

    lv_gltf_model_t * model = lv_gltf_data_load_from_bytes(bytes, size, NULL);
    TEST_ASSERT_NOT_NULL(model);
    TEST_ASSERT_EQUAL(1, lv_gltf_model_get_material_count(model));

    lv_gltf_model_delete(model);
    lv_free(bytes);
}

void test_gltf_model_load_missing_file_fails(void)
{
    TEST_ASSERT_NULL(lv_gltf_data_load_from_file(ASSET("this_file_does_not_exist.gltf"), NULL));
}

void test_gltf_model_load_invalid_content_fails(void)
{
    TEST_ASSERT_NULL(lv_gltf_data_load_from_file(ASSET("invalid.gltf"), NULL));

    const uint8_t garbage[] = { 'n', 'o', 't', ' ', 'g', 'l', 't', 'f' };
    TEST_ASSERT_NULL(lv_gltf_data_load_from_bytes(garbage, sizeof(garbage), NULL));
}

/* The documented texture set: one image and one texture per map */
void test_gltf_model_counts_pbr_textures(void)
{
    lv_gltf_model_t * model = load(ASSET("pbr_textures.gltf"));

    TEST_ASSERT_EQUAL(5, lv_gltf_model_get_image_count(model));
    TEST_ASSERT_EQUAL(5, lv_gltf_model_get_texture_count(model));
    TEST_ASSERT_EQUAL(1, lv_gltf_model_get_material_count(model));
    TEST_ASSERT_EQUAL(1, lv_gltf_model_get_mesh_count(model));

    lv_gltf_model_delete(model);
}

/* JPEG and WebP textures, the WebP one through EXT_texture_webp */
void test_gltf_model_counts_compressed_textures(void)
{
    lv_gltf_model_t * model = load(ASSET("compressed_textures.gltf"));

    TEST_ASSERT_EQUAL(2, lv_gltf_model_get_image_count(model));
    TEST_ASSERT_EQUAL(2, lv_gltf_model_get_texture_count(model));
    TEST_ASSERT_EQUAL(2, lv_gltf_model_get_material_count(model));

    lv_gltf_model_delete(model);
}

/* A WebP image embedded as a data URI has to be decoded like one in a buffer view */
void test_gltf_model_embedded_images_are_decoded(void)
{
    image_loader = lv_gltf_model_loader_create();
    loaded_model = lv_gltf_data_load_from_file(ASSET("compressed_textures.gltf"), image_loader);
    TEST_ASSERT_NOT_NULL(loaded_model);

    assert_first_pixel(ASSET("compressed_textures.gltf"), 1, checker_first_pixel);
}

/* An image that can't be decoded is replaced by a magenta pixel, the others still load */
void test_gltf_model_broken_images_are_replaced(void)
{
    const uint8_t magenta[4] = { 255, 0, 255, 255 };

    image_loader = lv_gltf_model_loader_create();
    loaded_model = lv_gltf_data_load_from_file(ASSET("broken_images.gltf"), image_loader);
    TEST_ASSERT_NOT_NULL(loaded_model);
    TEST_ASSERT_EQUAL(7, lv_gltf_model_get_image_count(loaded_model));

    for(uint32_t i = 0; i < 6; i++) {
        assert_first_pixel(ASSET("broken_images.gltf"), i, magenta);
    }
    assert_first_pixel(ASSET("broken_images.gltf"), 6, checker_first_pixel);
}

/* One material per documented material feature */
void test_gltf_model_counts_materials(void)
{
    lv_gltf_model_t * model = load(ASSET("materials.gltf"));

    TEST_ASSERT_EQUAL(8, lv_gltf_model_get_material_count(model));
    TEST_ASSERT_EQUAL(1, lv_gltf_model_get_mesh_count(model));
    TEST_ASSERT_EQUAL(0, lv_gltf_model_get_texture_count(model));

    lv_gltf_model_delete(model);
}

void test_gltf_model_counts_cameras(void)
{
    lv_gltf_model_t * model = load(ASSET("cameras.gltf"));

    TEST_ASSERT_EQUAL(2, lv_gltf_model_get_camera_count(model));
    TEST_ASSERT_EQUAL(3, lv_gltf_model_get_node_count(model));

    lv_gltf_model_delete(model);
}

void test_gltf_model_counts_scenes(void)
{
    lv_gltf_model_t * model = load(ASSET("multi_scene.gltf"));

    TEST_ASSERT_EQUAL(2, lv_gltf_model_get_scene_count(model));
    TEST_ASSERT_EQUAL(3, lv_gltf_model_get_node_count(model));

    lv_gltf_model_delete(model);
}

void test_gltf_model_counts_lights_asset(void)
{
    lv_gltf_model_t * model = load(ASSET("lights.gltf"));

    /* The cube plus the three light nodes */
    TEST_ASSERT_EQUAL(4, lv_gltf_model_get_node_count(model));
    TEST_ASSERT_EQUAL(1, lv_gltf_model_get_animation_count(model));

    lv_gltf_model_delete(model);
}

void test_gltf_model_counts_skin_asset(void)
{
    lv_gltf_model_t * model = load(ASSET("skin.gltf"));

    /* The skinned mesh node plus the two joints */
    TEST_ASSERT_EQUAL(3, lv_gltf_model_get_node_count(model));
    TEST_ASSERT_EQUAL(1, lv_gltf_model_get_animation_count(model));
    TEST_ASSERT_EQUAL(1, lv_gltf_model_get_mesh_count(model));

    lv_gltf_model_delete(model);
}

/* A loader can be reused for several models. Its texture cache is what makes shared
 * images load once, so models loaded through the same loader stay independent. */
void test_gltf_model_shared_loader(void)
{
    lv_gltf_model_loader_t * loader = lv_gltf_model_loader_create();
    TEST_ASSERT_NOT_NULL(loader);

    lv_gltf_model_t * first = lv_gltf_data_load_from_file(ASSET("pbr_textures.gltf"), loader);
    lv_gltf_model_t * second = lv_gltf_data_load_from_file(ASSET("pbr_textures.gltf"), loader);
    TEST_ASSERT_NOT_NULL(first);
    TEST_ASSERT_NOT_NULL(second);
    TEST_ASSERT_NOT_EQUAL(first, second);

    TEST_ASSERT_EQUAL(lv_gltf_model_get_texture_count(first), lv_gltf_model_get_texture_count(second));

    lv_gltf_model_delete(second);
    lv_gltf_model_delete(first);
    lv_gltf_model_loader_delete(loader);
}

/* Models loaded from bytes share the textures only if they have the same content */
void test_gltf_model_shared_loader_from_bytes(void)
{
    size_t pbr_size = 0;
    size_t compressed_size = 0;
    uint8_t * pbr = read_asset(RAW_ASSET_PATH("pbr_textures.gltf"), &pbr_size);
    uint8_t * compressed = read_asset(RAW_ASSET_PATH("compressed_textures.gltf"), &compressed_size);
    lv_gltf_model_loader_t * loader = lv_gltf_model_loader_create();
    const uint32_t count = count_textures();

    lv_gltf_model_t * first = lv_gltf_data_load_from_bytes(pbr, pbr_size, loader);
    const uint32_t first_count = count_textures() - count;
    lv_gltf_model_t * other = lv_gltf_data_load_from_bytes(compressed, compressed_size, loader);
    const uint32_t other_count = count_textures() - count;
    lv_gltf_model_t * same = lv_gltf_data_load_from_bytes(pbr, pbr_size, loader);
    const uint32_t same_count = count_textures() - count;

    lv_gltf_model_delete(same);
    lv_gltf_model_delete(other);
    lv_gltf_model_delete(first);
    lv_gltf_model_loader_delete(loader);
    lv_free(compressed);
    lv_free(pbr);

    TEST_ASSERT_EQUAL_UINT32(5, first_count);
    TEST_ASSERT_EQUAL_UINT32(7, other_count);
    TEST_ASSERT_EQUAL_UINT32(7, same_count);
    TEST_ASSERT_EQUAL_UINT32(count, count_textures());
}

/* Without a loader the textures belong to the model */
void test_gltf_model_without_loader_keeps_its_textures(void)
{
    const uint32_t count = count_textures();
    lv_gltf_model_t * model = load(ASSET("pbr_textures.gltf"));
    const uint32_t loaded_count = count_textures() - count;
    lv_gltf_model_delete(model);

    TEST_ASSERT_EQUAL_UINT32(5, loaded_count);
    TEST_ASSERT_EQUAL_UINT32(count, count_textures());
}

void test_gltf_model_loader_texture_store(void)
{
    lv_gltf_model_loader_t * loader = lv_gltf_model_loader_create();
    TEST_ASSERT_NOT_NULL(loader);

    /* An unknown hash reports "not found" as 0 */
    TEST_ASSERT_EQUAL(0, lv_gltf_model_loader_get_texture(loader, 0x1234u));

    lv_gltf_model_loader_store_texture(loader, 0x1234u, 42u);
    TEST_ASSERT_EQUAL(42u, lv_gltf_model_loader_get_texture(loader, 0x1234u));

    /* Storing another hash does not disturb the first one */
    lv_gltf_model_loader_store_texture(loader, 0x5678u, 43u);
    TEST_ASSERT_EQUAL(42u, lv_gltf_model_loader_get_texture(loader, 0x1234u));
    TEST_ASSERT_EQUAL(43u, lv_gltf_model_loader_get_texture(loader, 0x5678u));

    lv_gltf_model_loader_delete(loader);
}

/* Loading every asset in a row must leave nothing behind */
void test_gltf_model_load_and_delete_all_assets(void)
{
    const char * assets[] = {
        ASSET("minimal_triangle.gltf"),
        ASSET("minimal_triangle.glb"),
        ASSET("pbr_textures.gltf"),
        ASSET("compressed_textures.gltf"),
        ASSET("materials.gltf"),
        ASSET("cameras.gltf"),
        ASSET("animation.gltf"),
        ASSET("skin.gltf"),
        ASSET("lights.gltf"),
        ASSET("hierarchy.gltf"),
        ASSET("multi_scene.gltf"),
    };

    for(uint32_t i = 0; i < sizeof(assets) / sizeof(assets[0]); i++) {
        lv_gltf_model_t * model = lv_gltf_data_load_from_file(assets[i], NULL);
        TEST_ASSERT_NOT_NULL(model);
        lv_gltf_model_delete(model);
    }
}

#else /*LV_USE_GLTF*/

void setUp(void)
{
}

void tearDown(void)
{
}

void test_gltf_model_load_from_file(void)
{
}

void test_gltf_model_load_glb_matches_gltf(void)
{
}

void test_gltf_model_load_from_bytes(void)
{
}

void test_gltf_model_load_json_from_bytes(void)
{
}

void test_gltf_model_load_missing_file_fails(void)
{
}

void test_gltf_model_load_invalid_content_fails(void)
{
}

void test_gltf_model_counts_pbr_textures(void)
{
}

void test_gltf_model_counts_compressed_textures(void)
{
}

void test_gltf_model_embedded_images_are_decoded(void)
{
}

void test_gltf_model_broken_images_are_replaced(void)
{
}

void test_gltf_model_counts_materials(void)
{
}

void test_gltf_model_counts_cameras(void)
{
}

void test_gltf_model_counts_scenes(void)
{
}

void test_gltf_model_counts_lights_asset(void)
{
}

void test_gltf_model_counts_skin_asset(void)
{
}

void test_gltf_model_shared_loader(void)
{
}

void test_gltf_model_shared_loader_from_bytes(void)
{
}

void test_gltf_model_without_loader_keeps_its_textures(void)
{
}

void test_gltf_model_loader_texture_store(void)
{
}

void test_gltf_model_load_and_delete_all_assets(void)
{
}

#endif /*LV_USE_GLTF*/

#endif /*LV_BUILD_TEST*/
