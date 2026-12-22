#if LV_BUILD_TEST
#include "../lvgl.h"
#include "../../lvgl_private.h"

#include "unity/unity.h"

#if LV_USE_GSTREAMER

#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

/*The interface of the buffers that the default display draws*/
static inline const lv_draw_buf_interface_t * display_ifc(void)
{
    return lv_display_get_draw_buf_interface(lv_display_get_default());
}

/* Generated with:
 * gst-launch-1.0 videotestsrc num-buffers=45 pattern=solid-color \
 *     foreground-color=0xff20a040 ! video/x-raw,width=64,height=64,framerate=15/1 \
 *   ! theoraenc quality=63 keyframe-force=1 keyframe-freq=1 ! oggmux \
 *   ! filesink location=src/test_assets/test_video_solid.ogv
 */
#define TEST_VIDEO_PATH     "src/test_assets/test_video_solid.ogv"
#define TEST_VIDEO_SIZE     64
#define TEST_VIDEO_DURATION 3000
#define TEST_VIDEO_R        0x20
#define TEST_VIDEO_G        0xa0
#define TEST_VIDEO_B        0x40
#define TEST_VIDEO_COLOR_TOLERANCE 8

static uint32_t event_cnt[LV_GSTREAMER_STREAM_STATE_END + 1];
static lv_color_format_t original_color_format;
static char dump_dot_dir[PATH_MAX];

static void dump_dot_dir_cleanup(void)
{
    rmdir(dump_dot_dir);
}

/* GStreamer only reads GST_DEBUG_DUMP_DOT_DIR once, the first time gst_init()
 * runs (triggered by the first lv_gstreamer_create() call), so the variable
 * has to be in place before that, i.e. before main()/any test even starts.
 * A constructor is the only reliable hook for that. */
__attribute__((constructor))
static void dump_dot_dir_init(void)
{
    lv_snprintf(dump_dot_dir, sizeof(dump_dot_dir), "/tmp/lv_gstreamer_dump_XXXXXX");
    if(mkdtemp(dump_dot_dir) == NULL) {
        fprintf(stderr, "Could not create a temporary GST_DEBUG_DUMP_DOT_DIR directory\n");
        exit(1);
    }
    setenv("GST_DEBUG_DUMP_DOT_DIR", dump_dot_dir, 1);
    atexit(dump_dot_dir_cleanup);
}

void setUp(void)
{
    lv_memzero(event_cnt, sizeof(event_cnt));
    original_color_format = lv_display_get_color_format(lv_display_get_default());
}

void tearDown(void)
{
    lv_obj_clean(lv_screen_active());
    lv_display_set_color_format(lv_display_get_default(), original_color_format);
}

static void stream_event_cb(lv_event_t * e)
{
    lv_gstreamer_stream_state_t state = lv_gstreamer_get_stream_state(e);
    TEST_ASSERT(state >= LV_GSTREAMER_STREAM_STATE_START && state <= LV_GSTREAMER_STREAM_STATE_END);
    event_cnt[state]++;
}

/* GStreamer decodes on the real clock in its own threads, so unlike
 * lv_test_wait() these have to burn real time while LVGL's simulated tick and
 * its timers keep running. */
static void pump(uint32_t ms)
{
    while(ms--) {
        usleep(1000);
        lv_tick_inc(1);
        lv_timer_handler();
    }
    lv_refr_now(NULL);
}

static bool pump_until(const uint32_t * counter, uint32_t target, uint32_t timeout_ms)
{
    for(uint32_t i = 0; i < timeout_ms; i++) {
        if(*counter >= target) break;
        usleep(1000);
        lv_tick_inc(1);
        lv_timer_handler();
    }
    lv_refr_now(NULL);
    return *counter >= target;
}

static void assert_frame_is_video_color(const lv_image_dsc_t * frame)
{
    /*Copy the center pixel out first, so a failed assertion leaves no mapping open*/
    uint8_t px[4] = {0};
    const uint32_t px_size = lv_color_format_get_size(frame->header.cf);
    TEST_ASSERT_LESS_OR_EQUAL_UINT32(sizeof(px), px_size);
    if(frame->header.magic == LV_DRAW_BUF_HEADER_MAGIC) {
        lv_draw_buf_t * buf = (lv_draw_buf_t *)frame;
        const lv_area_t center = {TEST_VIDEO_SIZE / 2, TEST_VIDEO_SIZE / 2, TEST_VIDEO_SIZE / 2, TEST_VIDEO_SIZE / 2};
        lv_draw_buf_mapping_t mapping;
        TEST_ASSERT_EQUAL(LV_RESULT_OK, lv_draw_buf_map(buf, &center, LV_DRAW_BUF_ACCESS_READ, &mapping));
        lv_memcpy(px, mapping.data, px_size);
        lv_draw_buf_unmap(&mapping);
    }
    else {
        lv_memcpy(px, frame->data + frame->header.stride * (TEST_VIDEO_SIZE / 2) + (TEST_VIDEO_SIZE / 2) * px_size,
                  px_size);
    }

    switch(frame->header.cf) {
        case LV_COLOR_FORMAT_ARGB8888:
        case LV_COLOR_FORMAT_XRGB8888:
            TEST_ASSERT_INT_WITHIN(TEST_VIDEO_COLOR_TOLERANCE, TEST_VIDEO_B, px[0]);
            TEST_ASSERT_INT_WITHIN(TEST_VIDEO_COLOR_TOLERANCE, TEST_VIDEO_G, px[1]);
            TEST_ASSERT_INT_WITHIN(TEST_VIDEO_COLOR_TOLERANCE, TEST_VIDEO_R, px[2]);
            break;
        case LV_COLOR_FORMAT_RGB565: {
                uint16_t color;
                lv_memcpy(&color, px, sizeof(color));
                TEST_ASSERT_INT_WITHIN(1, TEST_VIDEO_R >> 3, (color >> 11) & 0x1f);
                TEST_ASSERT_INT_WITHIN(1, TEST_VIDEO_G >> 2, (color >> 5) & 0x3f);
                TEST_ASSERT_INT_WITHIN(1, TEST_VIDEO_B >> 3, color & 0x1f);
                break;
            }
        default:
            TEST_FAIL_MESSAGE("frame decoded into an unexpected color format");
    }
}

static lv_obj_t * create_player(void)
{
    lv_obj_t * player = lv_gstreamer_create(lv_screen_active());
    lv_obj_center(player);
    lv_obj_add_event_cb(player, stream_event_cb, LV_EVENT_STATE_CHANGED, NULL);
    return player;
}

/* GStreamer has to be initialized, i.e. a player has to exist, before this is called */
static bool has_factory(const char * factory_name)
{
    GstElementFactory * factory = gst_element_factory_find(factory_name);
    if(!factory) return false;
    gst_object_unref(factory);
    return true;
}

static bool pipeline_has_element(lv_obj_t * player, const char * element_name)
{
    const lv_gstreamer_t * streamer = (const lv_gstreamer_t *)player;
    GstElement * element = gst_bin_get_by_name(GST_BIN(streamer->pipeline), element_name);
    if(!element) return false;
    gst_object_unref(element);
    return true;
}

static void assert_element_factory(lv_obj_t * player, const char * element_name, const char * factory_name)
{
    const lv_gstreamer_t * streamer = (const lv_gstreamer_t *)player;
    GstElement * element = gst_bin_get_by_name(GST_BIN(streamer->pipeline), element_name);
    TEST_ASSERT_NOT_NULL_MESSAGE(element, element_name);

    char actual[64];
    lv_snprintf(actual, sizeof(actual), "%s", GST_OBJECT_NAME(gst_element_get_factory(element)));
    gst_object_unref(element);
    TEST_ASSERT_EQUAL_STRING(factory_name, actual);
}

void test_gstreamer_without_source(void)
{
    lv_obj_t * player = create_player();

    TEST_ASSERT_EQUAL(LV_GSTREAMER_STATE_NULL, lv_gstreamer_get_state(player));
    TEST_ASSERT_EQUAL(0, lv_gstreamer_get_duration(player));
    TEST_ASSERT_EQUAL(0, lv_gstreamer_get_position(player));
    TEST_ASSERT_EQUAL(0, lv_gstreamer_get_volume(player));

    /* None of these may crash without a pipeline */
    lv_gstreamer_play(player);
    lv_gstreamer_pause(player);
    lv_gstreamer_stop(player);
    lv_gstreamer_set_position(player, 100);
    lv_gstreamer_set_rate(player, 512);
    lv_gstreamer_set_volume(player, 50);
    lv_gstreamer_dump(player, "test_gstreamer_dump_no_pipeline");
    pump(50);

    TEST_ASSERT_EQUAL(LV_GSTREAMER_STATE_NULL, lv_gstreamer_get_state(player));
    TEST_ASSERT_NULL(lv_image_get_src(player));
}

void test_gstreamer_invalid_source(void)
{
    lv_obj_t * player = create_player();

    TEST_ASSERT_EQUAL(LV_RESULT_INVALID, lv_gstreamer_set_src(player, "no_such_factory", NULL, NULL));

    TEST_ASSERT_EQUAL(LV_RESULT_OK, lv_gstreamer_set_src(player, LV_GSTREAMER_FACTORY_TEST_VIDEO, NULL, NULL));
    /* The source cannot be replaced once set */
    TEST_ASSERT_EQUAL(LV_RESULT_INVALID, lv_gstreamer_set_src(player, LV_GSTREAMER_FACTORY_TEST_VIDEO, NULL, NULL));
}

void test_gstreamer_missing_file(void)
{
    lv_obj_t * player = create_player();
    TEST_ASSERT_EQUAL(LV_RESULT_OK,
                      lv_gstreamer_set_src(player, LV_GSTREAMER_FACTORY_FILE, LV_GSTREAMER_PROPERTY_FILE, "no_such_file.ogv"));

    lv_gstreamer_play(player);
    pump(200);

    /* The pipeline reports the error on its bus, no frame is ever produced */
    TEST_ASSERT_EQUAL(0, event_cnt[LV_GSTREAMER_STREAM_STATE_START]);
    TEST_ASSERT_NULL(lv_image_get_src(player));
}

void test_gstreamer_videotestsrc(void)
{
    lv_obj_t * player = create_player();
    TEST_ASSERT_EQUAL(LV_RESULT_OK, lv_gstreamer_set_src(player, LV_GSTREAMER_FACTORY_TEST_VIDEO, NULL, NULL));

    lv_gstreamer_play(player);
    TEST_ASSERT_TRUE(pump_until(&event_cnt[LV_GSTREAMER_STREAM_STATE_START], 1, 3000));

    /* The first frame can arrive before the pipeline reaches PLAYING */
    for(uint32_t i = 0; i < 3000 && lv_gstreamer_get_state(player) != LV_GSTREAMER_STATE_PLAYING; i++) {
        pump(1);
    }
    TEST_ASSERT_EQUAL(LV_GSTREAMER_STATE_PLAYING, lv_gstreamer_get_state(player));

    /* The widget adopts the size of the video */
    TEST_ASSERT_EQUAL(320, lv_obj_get_width(player));
    TEST_ASSERT_EQUAL(240, lv_obj_get_height(player));

    const lv_image_dsc_t * frame = lv_image_get_src(player);
    TEST_ASSERT_NOT_NULL(frame);
    TEST_ASSERT_EQUAL(320, frame->header.w);
    TEST_ASSERT_EQUAL(240, frame->header.h);

    lv_gstreamer_stop(player);
    pump(50);
    TEST_ASSERT_EQUAL(LV_GSTREAMER_STATE_READY, lv_gstreamer_get_state(player));
    TEST_ASSERT_EQUAL(1, event_cnt[LV_GSTREAMER_STREAM_STATE_STOP]);
}

void test_gstreamer_file_playback(void)
{
    lv_obj_t * player = create_player();
    TEST_ASSERT_EQUAL(LV_RESULT_OK,
                      lv_gstreamer_set_src(player, LV_GSTREAMER_FACTORY_FILE, LV_GSTREAMER_PROPERTY_FILE, TEST_VIDEO_PATH));

    lv_gstreamer_play(player);
    TEST_ASSERT_TRUE(pump_until(&event_cnt[LV_GSTREAMER_STREAM_STATE_START], 1, 3000));

    TEST_ASSERT_EQUAL(TEST_VIDEO_SIZE, lv_obj_get_width(player));
    TEST_ASSERT_EQUAL(TEST_VIDEO_SIZE, lv_obj_get_height(player));
    TEST_ASSERT_EQUAL(TEST_VIDEO_DURATION, lv_gstreamer_get_duration(player));

    const lv_image_dsc_t * frame = lv_image_get_src(player);
    TEST_ASSERT_NOT_NULL(frame);
    TEST_ASSERT_EQUAL(lv_display_get_color_format(lv_display_get_default()), frame->header.cf);
    assert_frame_is_video_color(frame);

    lv_gstreamer_pause(player);
    uint32_t paused_at = lv_gstreamer_get_position(player);
    pump(200);
    TEST_ASSERT_EQUAL(LV_GSTREAMER_STATE_PAUSED, lv_gstreamer_get_state(player));
    TEST_ASSERT_EQUAL(paused_at, lv_gstreamer_get_position(player));

    lv_gstreamer_set_position(player, 500);
    /* The flushing seek is asynchronous, the position is only up to date once
     * the pipeline has prerolled the frame it seeked to */
    pump(200);
    TEST_ASSERT_INT_WITHIN(100, 500, lv_gstreamer_get_position(player));

    lv_gstreamer_play(player);
    TEST_ASSERT_TRUE(pump_until(&event_cnt[LV_GSTREAMER_STREAM_STATE_END], 1, 5000));
}

void test_gstreamer_file_plays_on_clock(void)
{
    lv_obj_t * player = create_player();
    TEST_ASSERT_EQUAL(LV_RESULT_OK,
                      lv_gstreamer_set_src(player, LV_GSTREAMER_FACTORY_FILE, LV_GSTREAMER_PROPERTY_FILE, TEST_VIDEO_PATH));

    lv_gstreamer_play(player);
    TEST_ASSERT_TRUE(pump_until(&event_cnt[LV_GSTREAMER_STREAM_STATE_START], 1, 3000));

    /* Without sync the whole file would be decoded and shown in a few milliseconds */
    const lv_gstreamer_t * streamer = (const lv_gstreamer_t *)player;
    GstElement * sink = gst_bin_get_by_name(GST_BIN(streamer->pipeline), "lv_gstreamer_video_sink");
    TEST_ASSERT_NOT_NULL(sink);
    gboolean sync = FALSE;
    g_object_get(G_OBJECT(sink), "sync", &sync, NULL);
    gst_object_unref(sink);
    TEST_ASSERT_TRUE(sync);

    pump(500);
    TEST_ASSERT_EQUAL(0, event_cnt[LV_GSTREAMER_STREAM_STATE_END]);
    TEST_ASSERT_LESS_THAN(TEST_VIDEO_DURATION, lv_gstreamer_get_position(player));
}

void test_gstreamer_follows_display_color_format(void)
{
#if LV_USE_DRAW_NANOVG
    TEST_IGNORE_MESSAGE("The NanoVG headless test display only supports XRGB8888/ARGB8888");
#else
    /* Restored by tearDown() */
    lv_display_set_color_format(lv_display_get_default(), LV_COLOR_FORMAT_RGB565);

    lv_obj_t * player = create_player();
    TEST_ASSERT_EQUAL(LV_RESULT_OK,
                      lv_gstreamer_set_src(player, LV_GSTREAMER_FACTORY_FILE, LV_GSTREAMER_PROPERTY_FILE, TEST_VIDEO_PATH));

    lv_gstreamer_play(player);
    TEST_ASSERT_TRUE(pump_until(&event_cnt[LV_GSTREAMER_STREAM_STATE_START], 1, 3000));

    const lv_image_dsc_t * frame = lv_image_get_src(player);
    TEST_ASSERT_NOT_NULL(frame);
    TEST_ASSERT_EQUAL(LV_COLOR_FORMAT_RGB565, frame->header.cf);
    TEST_ASSERT_EQUAL(lv_draw_buf_get_stride(display_ifc(), TEST_VIDEO_SIZE,
                                             LV_COLOR_FORMAT_RGB565), frame->header.stride);
    /* The pipeline really produced RGB16, the frame is not just labelled as such */
    assert_frame_is_video_color(frame);
#endif
}

void test_gstreamer_software_converter(void)
{
    lv_obj_t * player = create_player();
    if(has_factory("imxvideoconvert_g2d")) {
        TEST_IGNORE_MESSAGE("imxvideoconvert_g2d is installed, the software converter is not used on this machine");
    }

    TEST_ASSERT_EQUAL(LV_RESULT_OK, lv_gstreamer_set_src(player, LV_GSTREAMER_FACTORY_TEST_VIDEO, NULL, NULL));
    lv_gstreamer_play(player);
    TEST_ASSERT_TRUE(pump_until(&event_cnt[LV_GSTREAMER_STREAM_STATE_START], 1, 3000));

    /* Without the i.MX plugin the widget converts in software, and it has nothing to
     * scale to as long as it has no size of its own */
    assert_element_factory(player, "lv_gstreamer_video_convert", "videoconvert");
    TEST_ASSERT_FALSE(pipeline_has_element(player, "lv_gstreamer_video_scale"));
}

void test_gstreamer_scales_to_widget_size(void)
{
    lv_obj_t * player = create_player();
    lv_obj_set_size(player, 160, 120);
    const bool has_g2d = has_factory("imxvideoconvert_g2d");

    TEST_ASSERT_EQUAL(LV_RESULT_OK, lv_gstreamer_set_src(player, LV_GSTREAMER_FACTORY_TEST_VIDEO, NULL, NULL));
    lv_gstreamer_play(player);
    TEST_ASSERT_TRUE(pump_until(&event_cnt[LV_GSTREAMER_STREAM_STATE_START], 1, 3000));

    /* The 320x240 test video is scaled by the pipeline, not by LVGL */
    const lv_image_dsc_t * frame = lv_image_get_src(player);
    TEST_ASSERT_NOT_NULL(frame);
    TEST_ASSERT_EQUAL(160, frame->header.w);
    TEST_ASSERT_EQUAL(120, frame->header.h);
    TEST_ASSERT_EQUAL(160, lv_obj_get_width(player));
    TEST_ASSERT_EQUAL(120, lv_obj_get_height(player));

    /* imxvideoconvert_g2d scales by itself, videoconvert needs a videoscale */
    TEST_ASSERT_EQUAL(!has_g2d, pipeline_has_element(player, "lv_gstreamer_video_scale"));
}

static void assert_opaque_frames_on_argb8888_display(const char * factory, const char * property, const char * source,
                                                     uint32_t w, uint32_t h)
{
    /* Restored by tearDown() */
    lv_display_set_color_format(lv_display_get_default(), LV_COLOR_FORMAT_ARGB8888);

    lv_obj_t * player = create_player();
    if(has_factory("imxvideoconvert_g2d")) {
        TEST_IGNORE_MESSAGE("imxvideoconvert_g2d is installed, it keeps the color format of the display");
    }

    TEST_ASSERT_EQUAL(LV_RESULT_OK, lv_gstreamer_set_src(player, factory, property, source));
    lv_gstreamer_play(player);
    TEST_ASSERT_TRUE(pump_until(&event_cnt[LV_GSTREAMER_STREAM_STATE_START], 1, 3000));

    /* Video has no alpha channel worth blending: the frame is opaque, so that it is
     * copied to the display instead of being blended pixel by pixel */
    const lv_image_dsc_t * frame = lv_image_get_src(player);
    TEST_ASSERT_NOT_NULL(frame);
    TEST_ASSERT_EQUAL(LV_COLOR_FORMAT_XRGB8888, frame->header.cf);
    TEST_ASSERT_EQUAL(w, frame->header.w);
    TEST_ASSERT_EQUAL(h, frame->header.h);

    /* That copy takes the padding byte along to the alpha channel of the display.
     * Find a wrong byte first, so a failed assertion leaves no mapping open */
    lv_draw_buf_mapping_t mapping;
    TEST_ASSERT_EQUAL(LV_RESULT_OK, lv_draw_buf_map((lv_draw_buf_t *)frame, NULL, LV_DRAW_BUF_ACCESS_READ, &mapping));
    char msg[96] = "";
    for(uint32_t y = 0; y < h && msg[0] == '\0'; y++) {
        const uint8_t * row = mapping.data + y * mapping.stride;
        for(uint32_t x = 0; x < w; x++) {
            if(row[x * 4 + 3] != 0xff) {
                lv_snprintf(msg, sizeof(msg), "padding byte 0x%02x at %" LV_PRIu32 ",%" LV_PRIu32,
                            row[x * 4 + 3], x, y);
                break;
            }
        }
    }
    lv_draw_buf_unmap(&mapping);
    if(msg[0] != '\0') TEST_FAIL_MESSAGE(msg);
}

void test_gstreamer_opaque_frames_on_argb8888_display(void)
{
    /* Decoded as I420, so videoconvert really converts */
    assert_opaque_frames_on_argb8888_display(LV_GSTREAMER_FACTORY_FILE, LV_GSTREAMER_PROPERTY_FILE, TEST_VIDEO_PATH,
                                             TEST_VIDEO_SIZE, TEST_VIDEO_SIZE);
    assert_frame_is_video_color(lv_image_get_src(lv_obj_get_child(lv_screen_active(), 0)));
}

void test_gstreamer_opaque_frames_from_raw_source(void)
{
    /* The source produces the requested format itself, videoconvert passes it through */
    assert_opaque_frames_on_argb8888_display(LV_GSTREAMER_FACTORY_TEST_VIDEO, NULL, NULL, 320, 240);
}

void test_gstreamer_webrtcsrc(void)
{
    lv_obj_t * player = create_player();
    if(!has_factory(LV_GSTREAMER_FACTORY_WEBRTCSRC)) {
        TEST_IGNORE_MESSAGE("webrtcsrc (gst-plugins-rs) is not installed");
    }

    /* Nothing listens there. The pipeline is only built, not started */
    TEST_ASSERT_EQUAL(LV_RESULT_OK, lv_gstreamer_set_src(player, LV_GSTREAMER_FACTORY_WEBRTCSRC,
                                                         LV_GSTREAMER_PROPERTY_WEBRTCSRC, "ws://127.0.0.1:8443"));

    /* webrtcsrc decodes by itself */
    assert_element_factory(player, "lv_gstreamer_source", LV_GSTREAMER_FACTORY_WEBRTCSRC);
    TEST_ASSERT_FALSE(pipeline_has_element(player, "lv_gstreamer_decodebin"));

    /* A live stream is shown as it arrives, not on the pipeline clock */
    TEST_ASSERT_TRUE(((const lv_gstreamer_t *)player)->is_live_source);
}

void test_gstreamer_queue_stays_bounded(void)
{
    lv_obj_t * player = create_player();
    TEST_ASSERT_EQUAL(LV_RESULT_OK, lv_gstreamer_set_src(player, LV_GSTREAMER_FACTORY_TEST_VIDEO, NULL, NULL));

    lv_gstreamer_play(player);
    TEST_ASSERT_TRUE(pump_until(&event_cnt[LV_GSTREAMER_STREAM_STATE_START], 1, 3000));

    /* Stall the UI thread. The pipeline keeps decoding on its own thread, and nothing
     * takes the frames it produces out of the queue */
    usleep(1000000);

    const lv_gstreamer_t * streamer = (const lv_gstreamer_t *)player;
    TEST_ASSERT_LESS_OR_EQUAL(LV_GSTREAMER_MAX_QUEUED_FRAMES, g_async_queue_length(streamer->frame_queue));

    /* The widget still displays what the pipeline produced after the stall */
    event_cnt[LV_GSTREAMER_STREAM_STATE_START] = 0;
    pump(100);
    TEST_ASSERT_EQUAL(LV_GSTREAMER_STATE_PLAYING, lv_gstreamer_get_state(player));
    TEST_ASSERT_NOT_NULL(lv_image_get_src(player));
}

void test_gstreamer_delete_while_playing(void)
{
    size_t mem_before = lv_test_get_free_mem();

    for(uint32_t i = 0; i < 5; i++) {
        lv_obj_t * player = create_player();
        TEST_ASSERT_EQUAL(LV_RESULT_OK, lv_gstreamer_set_src(player, LV_GSTREAMER_FACTORY_TEST_VIDEO, NULL, NULL));
        lv_gstreamer_play(player);
        TEST_ASSERT_TRUE(pump_until(&event_cnt[LV_GSTREAMER_STREAM_STATE_START], i + 1, 3000));
        lv_obj_delete(player);
        pump(20);
    }

    TEST_ASSERT_MEM_LEAK_LESS_THAN(mem_before, 64);
}

void test_gstreamer_dump(void)
{
    lv_obj_t * player = create_player();
    TEST_ASSERT_EQUAL(LV_RESULT_OK, lv_gstreamer_set_src(player, LV_GSTREAMER_FACTORY_TEST_VIDEO, NULL, NULL));

    lv_gstreamer_play(player);
    TEST_ASSERT_TRUE(pump_until(&event_cnt[LV_GSTREAMER_STREAM_STATE_START], 1, 3000));

    char dot_path[PATH_MAX];
    lv_snprintf(dot_path, sizeof(dot_path), "%s/test_gstreamer_dump.dot", dump_dot_dir);
    unlink(dot_path);

    /* GST_DEBUG_DUMP_DOT_DIR is set (by the constructor above) to dump_dot_dir,
     * so the pipeline graph is written there */
    lv_gstreamer_dump(player, "test_gstreamer_dump");
    TEST_ASSERT_EQUAL(0, access(dot_path, F_OK));
    unlink(dot_path);

    /* Without GST_DEBUG_DUMP_DOT_DIR, nothing is dumped anywhere. GStreamer only
     * reads the variable once, at gst_init() time, so lv_gstreamer_dump() has to
     * check it itself rather than relying on GStreamer to no-op */
    unsetenv("GST_DEBUG_DUMP_DOT_DIR");
    lv_gstreamer_dump(player, "test_gstreamer_dump_no_env");
    char no_env_dot_path[PATH_MAX];
    lv_snprintf(no_env_dot_path, sizeof(no_env_dot_path), "%s/test_gstreamer_dump_no_env.dot", dump_dot_dir);
    TEST_ASSERT_NOT_EQUAL(0, access(no_env_dot_path, F_OK));
    TEST_ASSERT_NOT_EQUAL(0, access("test_gstreamer_dump_no_env.dot", F_OK));

    /* Restore it for any test that may run after this one */
    setenv("GST_DEBUG_DUMP_DOT_DIR", dump_dot_dir, 1);
}

#else

void setUp(void) { }
void tearDown(void) { }
void test_gstreamer_without_source(void) { }
void test_gstreamer_invalid_source(void) { }
void test_gstreamer_missing_file(void) { }
void test_gstreamer_videotestsrc(void) { }
void test_gstreamer_file_playback(void) { }
void test_gstreamer_file_plays_on_clock(void) { }
void test_gstreamer_follows_display_color_format(void) { }
void test_gstreamer_software_converter(void) { }
void test_gstreamer_scales_to_widget_size(void) { }
void test_gstreamer_opaque_frames_on_argb8888_display(void) { }
void test_gstreamer_opaque_frames_from_raw_source(void) { }
void test_gstreamer_webrtcsrc(void) { }
void test_gstreamer_queue_stays_bounded(void) { }
void test_gstreamer_delete_while_playing(void) { }
void test_gstreamer_dump(void) { }

#endif /* LV_USE_GSTREAMER */
#endif /* LV_BUILD_TEST */
