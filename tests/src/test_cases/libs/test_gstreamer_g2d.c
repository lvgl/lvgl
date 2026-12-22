#if LV_BUILD_TEST
#include "../lvgl.h"
#include "../../lvgl_private.h"

#include "unity/unity.h"

#if LV_USE_GSTREAMER

#include <string.h>
#include <unistd.h>

/* The widget prefers NXP's `imxvideoconvert_g2d` over `videoconvert` when that element is
 * installed, which is only the case on an i.MX board. These tests register a stand-in under
 * the same name, so that the code path taken on the board also runs on a PC. The stand-in
 * mimics what the widget depends on:
 *   - it converts and scales by itself,
 *   - its buffers have a row stride padded to 16 pixels, advertised by a GstVideoMeta,
 *   - it can refuse the stream it is offered.
 * It says nothing about the real element beyond that, e.g. about its speed or about the
 * value of the padding byte of its BGRx output.*/

#define G2D_FACTORY         "imxvideoconvert_g2d"
#define G2D_STRIDE_ALIGN_PX 16
#define G2D_PADDING_BYTE    0x5a

/* videotestsrc produces 320x240. 472 is not a multiple of 16, so the stride gets padded */
#define FRAME_W             472
#define FRAME_H             240
#define FRAME_PADDED_STRIDE 1920

static uint32_t event_cnt[LV_GSTREAMER_STREAM_STATE_END + 1];
static lv_color_format_t original_color_format;
static bool real_g2d_installed;
static bool fake_g2d_registered;
static bool fake_g2d_refuses_stream;

/* Repack a frame the way a hardware converter delivers it: every row is followed by
 * padding, and only the GstVideoMeta tells where the rows really are */
static GstPadProbeReturn fake_g2d_pad_stride(GstPad * pad, GstPadProbeInfo * info, gpointer user_data)
{
    LV_UNUSED(user_data);

    GstCaps * caps = gst_pad_get_current_caps(pad);
    GstVideoInfo video_info;
    const bool has_info = caps && gst_video_info_from_caps(&video_info, caps);
    if(caps) gst_caps_unref(caps);
    if(!has_info) return GST_PAD_PROBE_OK;

    GstBuffer * in = GST_PAD_PROBE_INFO_BUFFER(info);
    GstVideoFrame frame;
    if(!gst_video_frame_map(&frame, &video_info, in, GST_MAP_READ)) return GST_PAD_PROBE_OK;

    const guint w = GST_VIDEO_FRAME_WIDTH(&frame);
    const guint h = GST_VIDEO_FRAME_HEIGHT(&frame);
    const guint px_size = GST_VIDEO_FRAME_COMP_PSTRIDE(&frame, 0);
    const guint in_stride = GST_VIDEO_FRAME_PLANE_STRIDE(&frame, 0);
    const guint out_stride = (w + G2D_STRIDE_ALIGN_PX - 1) / G2D_STRIDE_ALIGN_PX * G2D_STRIDE_ALIGN_PX * px_size;
    const guint8 * in_data = GST_VIDEO_FRAME_PLANE_DATA(&frame, 0);

    GstAllocationParams params;
    gst_allocation_params_init(&params);
    params.align = 63;
    GstBuffer * out = gst_buffer_new_allocate(NULL, (gsize)out_stride * h, &params);
    GstMapInfo map;
    gst_buffer_map(out, &map, GST_MAP_WRITE);
    memset(map.data, G2D_PADDING_BYTE, map.size);
    for(guint y = 0; y < h; y++) {
        memcpy(map.data + (gsize)y * out_stride, in_data + (gsize)y * in_stride, (gsize)w * px_size);
    }
    gst_buffer_unmap(out, &map);

    gsize offset[GST_VIDEO_MAX_PLANES] = {0};
    gint stride[GST_VIDEO_MAX_PLANES] = {0};
    stride[0] = (gint)out_stride;
    gst_buffer_add_video_meta_full(out, GST_VIDEO_FRAME_FLAG_NONE, GST_VIDEO_INFO_FORMAT(&video_info), w, h, 1, offset,
                                   stride);
    gst_buffer_copy_into(out, in, GST_BUFFER_COPY_FLAGS | GST_BUFFER_COPY_TIMESTAMPS, 0, G_MAXSIZE);

    gst_video_frame_unmap(&frame);
    gst_buffer_unref(in);
    GST_PAD_PROBE_INFO_DATA(info) = out;
    return GST_PAD_PROBE_OK;
}

static void fake_g2d_class_init(gpointer g_class, gpointer class_data)
{
    LV_UNUSED(class_data);
    gst_element_class_set_static_metadata(GST_ELEMENT_CLASS(g_class), "Stand-in for imxvideoconvert_g2d",
                                          "Filter/Converter/Video/Scaler", "Converts, scales and pads the row stride",
                                          "LVGL tests");
}

static void fake_g2d_instance_init(GTypeInstance * instance, gpointer g_class)
{
    LV_UNUSED(g_class);
    GstBin * bin = GST_BIN(instance);

    GstElement * convert = gst_element_factory_make("videoconvert", NULL);
    GstElement * scale = gst_element_factory_make("videoscale", NULL);
    gst_bin_add_many(bin, convert, scale, NULL);
    gst_element_link(convert, scale);

    GstElement * first = convert;
    if(fake_g2d_refuses_stream) {
        /* Accept nothing a decoder produces, the way the real element does with a stream
         * the G2D hardware cannot handle */
        first = gst_element_factory_make("capsfilter", NULL);
        GstCaps * caps = gst_caps_new_empty_simple("application/x-lv-test-refused");
        g_object_set(G_OBJECT(first), "caps", caps, NULL);
        gst_caps_unref(caps);
        gst_bin_add(bin, first);
    }

    GstPad * sink = gst_element_get_static_pad(first, "sink");
    GstPad * src = gst_element_get_static_pad(scale, "src");
    gst_pad_add_probe(src, GST_PAD_PROBE_TYPE_BUFFER, fake_g2d_pad_stride, NULL, NULL);
    gst_element_add_pad(GST_ELEMENT(bin), gst_ghost_pad_new("sink", sink));
    gst_element_add_pad(GST_ELEMENT(bin), gst_ghost_pad_new("src", src));
    gst_object_unref(sink);
    gst_object_unref(src);
}

static void fake_g2d_register(void)
{
    if(fake_g2d_registered || real_g2d_installed) return;

    gst_init(NULL, NULL);

    GstElementFactory * real = gst_element_factory_find(G2D_FACTORY);
    if(real) {
        gst_object_unref(real);
        real_g2d_installed = true;
        return;
    }

    const GType type = g_type_register_static_simple(GST_TYPE_BIN, "LvTestFakeG2dConvert", sizeof(GstBinClass),
                                                     fake_g2d_class_init, sizeof(GstBin), fake_g2d_instance_init, 0);
    TEST_ASSERT_TRUE(gst_element_register(NULL, G2D_FACTORY, GST_RANK_NONE, type));
    fake_g2d_registered = true;
}

void setUp(void)
{
    lv_memzero(event_cnt, sizeof(event_cnt));
    original_color_format = lv_display_get_color_format(lv_display_get_default());
    fake_g2d_refuses_stream = false;
    fake_g2d_register();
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

/* GStreamer decodes on the real clock in its own threads, so real time has to pass while
 * LVGL's simulated tick and its timers keep running */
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

static void skip_with_real_g2d(void)
{
    if(real_g2d_installed) {
        TEST_IGNORE_MESSAGE("The real imxvideoconvert_g2d is installed, its stand-in cannot be registered");
    }
}

static lv_obj_t * play_test_video(int32_t w, int32_t h)
{
    lv_obj_t * player = lv_gstreamer_create(lv_screen_active());
    lv_obj_add_event_cb(player, stream_event_cb, LV_EVENT_STATE_CHANGED, NULL);
    if(w > 0 && h > 0) lv_obj_set_size(player, w, h);

    TEST_ASSERT_EQUAL(LV_RESULT_OK, lv_gstreamer_set_src(player, LV_GSTREAMER_FACTORY_TEST_VIDEO, NULL, NULL));
    lv_gstreamer_play(player);
    TEST_ASSERT_TRUE(pump_until(&event_cnt[LV_GSTREAMER_STREAM_STATE_START], 1, 3000));
    return player;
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

/* Blue, green and red of a pixel of a 32 bit image */
static const uint8_t * pixel_at(const lv_draw_buf_mapping_t * mapping, uint32_t x, uint32_t y)
{
    return mapping->data + (size_t)y * mapping->stride + (size_t)x * 4;
}

static bool same_color(const uint8_t * a, const uint8_t * b)
{
    return LV_ABS(a[0] - b[0]) <= 2 && LV_ABS(a[1] - b[1]) <= 2 && LV_ABS(a[2] - b[2]) <= 2;
}

/* The upper two thirds of the default videotestsrc pattern are 7 vertical color bars.
 * Reading a padded frame with the wrong stride shifts every row a bit further than the
 * one above it, which slants the bars: a column then changes color on the way down.
 * It reports instead of asserting, so a failure leaves no mapping open */
static bool color_bars_are_vertical(const lv_draw_buf_mapping_t * mapping, char * msg, size_t msg_size)
{
    const uint32_t top = 8;
    const uint32_t bottom = FRAME_H * 2 / 3 - 10;
    uint8_t previous_bar[3] = {0};

    for(uint32_t bar = 0; bar < 7; bar++) {
        const uint32_t x = FRAME_W * (2 * bar + 1) / 14;
        const uint8_t * px_top = pixel_at(mapping, x, top);
        const uint8_t * px_bottom = pixel_at(mapping, x, bottom);

        if(!same_color(px_top, px_bottom) || (bar > 0 && same_color(px_top, previous_bar))) {
            lv_snprintf(msg, msg_size, "bar %" LV_PRIu32 " at x = %" LV_PRIu32, bar, x);
            return false;
        }
        lv_memcpy(previous_bar, px_top, sizeof(previous_bar));
    }
    return true;
}

void test_gstreamer_g2d_converter_is_preferred(void)
{
    skip_with_real_g2d();
    lv_obj_t * player = play_test_video(FRAME_W, FRAME_H);

    /* The G2D converter scales by itself: no videoscale next to it */
    assert_element_factory(player, "lv_gstreamer_video_convert", G2D_FACTORY);
    TEST_ASSERT_FALSE(pipeline_has_element(player, "lv_gstreamer_video_scale"));

    const lv_image_dsc_t * frame = lv_image_get_src(player);
    TEST_ASSERT_NOT_NULL(frame);
    TEST_ASSERT_EQUAL(FRAME_W, frame->header.w);
    TEST_ASSERT_EQUAL(FRAME_H, frame->header.h);
}

void test_gstreamer_g2d_padded_stride(void)
{
    skip_with_real_g2d();
    lv_obj_t * player = play_test_video(FRAME_W, FRAME_H);
    const lv_gstreamer_t * streamer = (const lv_gstreamer_t *)player;

    lv_draw_buf_t * frame = (lv_draw_buf_t *)lv_image_get_src(player);
    TEST_ASSERT_NOT_NULL(frame);
    TEST_ASSERT_EQUAL(FRAME_W, frame->header.w);
    TEST_ASSERT_EQUAL(FRAME_H, frame->header.h);

    const lv_draw_buf_interface_t * ifc = lv_display_get_draw_buf_interface(lv_display_get_default());
    const uint32_t lv_stride = lv_draw_buf_get_stride(ifc, FRAME_W, frame->header.cf);
    const bool importable = lv_draw_buf_get_align(ifc) <= 64 && FRAME_PADDED_STRIDE >= lv_stride;

    lv_draw_buf_mapping_t mapping;
    TEST_ASSERT_EQUAL(LV_RESULT_OK, lv_draw_buf_map(frame, NULL, LV_DRAW_BUF_ACCESS_READ, &mapping));
    const uint8_t padding_byte = mapping.data[FRAME_W * 4];
    char msg[64] = "";
    /* Either way the rows are found where the GstVideoMeta says they are */
    const bool vertical = color_bars_are_vertical(&mapping, msg, sizeof(msg));
    lv_draw_buf_unmap(&mapping);

    /* The pipeline aligns its buffers to 64 bytes. A larger alignment is only met when a buffer
     * happens to land on it */
    const bool imported = streamer->last_buffer != NULL;
    if(importable) TEST_ASSERT_TRUE(imported);
    if(imported) {
        /* The display reads the buffer of the pipeline as it is, padding included, without a copy */
        TEST_ASSERT_EQUAL(FRAME_PADDED_STRIDE, frame->header.stride);
        TEST_ASSERT_NOT_NULL(streamer->last_buffer);
        TEST_ASSERT_NULL(streamer->aligned_frame);
        TEST_ASSERT_EQUAL(G2D_PADDING_BYTE, padding_byte);
    }
    else {
        /* The display can't take the buffer of the pipeline, so the rows are repacked into one of the widget */
        TEST_ASSERT_EQUAL(lv_stride, frame->header.stride);
        TEST_ASSERT_NULL(streamer->last_buffer);
        TEST_ASSERT_NOT_NULL(streamer->aligned_frame);
    }
    TEST_ASSERT_TRUE_MESSAGE(vertical, msg);

#if LV_USE_SNAPSHOT
    /* And they are drawn from there: the widget looks like its frame */
    lv_draw_buf_t * snapshot = lv_snapshot_take(player, LV_COLOR_FORMAT_XRGB8888);
    TEST_ASSERT_NOT_NULL(snapshot);
    const bool same_size = snapshot->header.w == FRAME_W && snapshot->header.h == FRAME_H;
    bool same_content = same_size;
    bool snapshot_vertical = false;
    if(same_size) {
        lv_draw_buf_mapping_t drawn_mapping;
        lv_draw_buf_mapping_t frame_mapping;
        TEST_ASSERT_EQUAL(LV_RESULT_OK, lv_draw_buf_map(snapshot, NULL, LV_DRAW_BUF_ACCESS_READ, &drawn_mapping));
        TEST_ASSERT_EQUAL(LV_RESULT_OK, lv_draw_buf_map(frame, NULL, LV_DRAW_BUF_ACCESS_READ, &frame_mapping));
        for(uint32_t y = 0; same_content && y < FRAME_H; y++) {
            for(uint32_t x = 0; x < FRAME_W; x++) {
                if(!same_color(pixel_at(&drawn_mapping, x, y), pixel_at(&frame_mapping, x, y))) {
                    same_content = false;
                    break;
                }
            }
        }
        snapshot_vertical = color_bars_are_vertical(&drawn_mapping, msg, sizeof(msg));
        lv_draw_buf_unmap(&frame_mapping);
        lv_draw_buf_unmap(&drawn_mapping);
    }
    lv_draw_buf_destroy(snapshot);
    TEST_ASSERT_TRUE(same_size);
    TEST_ASSERT_TRUE(same_content);
    TEST_ASSERT_TRUE_MESSAGE(snapshot_vertical, msg);
#endif
}

void test_gstreamer_g2d_keeps_display_color_format(void)
{
    skip_with_real_g2d();
    /* Restored by tearDown() */
    lv_display_set_color_format(lv_display_get_default(), LV_COLOR_FORMAT_ARGB8888);

    lv_obj_t * player = play_test_video(FRAME_W, FRAME_H);
    assert_element_factory(player, "lv_gstreamer_video_convert", G2D_FACTORY);

    /* Unlike videoconvert, this converter is not asked for opaque XRGB8888 frames: what
     * it writes to their padding byte, which would end up in the alpha channel of the
     * display, is not known */
    const lv_image_dsc_t * frame = lv_image_get_src(player);
    TEST_ASSERT_NOT_NULL(frame);
    TEST_ASSERT_EQUAL(LV_COLOR_FORMAT_ARGB8888, frame->header.cf);
}

void test_gstreamer_g2d_falls_back_to_software(void)
{
    skip_with_real_g2d();
    fake_g2d_refuses_stream = true;

    /* The plugin is installed but does not take the stream. The video still plays */
    lv_obj_t * player = play_test_video(0, 0);
    assert_element_factory(player, "lv_gstreamer_video_convert", "videoconvert");

    const lv_image_dsc_t * frame = lv_image_get_src(player);
    TEST_ASSERT_NOT_NULL(frame);
    TEST_ASSERT_EQUAL(320, frame->header.w);
    TEST_ASSERT_EQUAL(240, frame->header.h);

    /* Nothing of the refused branch is left behind:
     * videotestsrc ! decodebin ! videoconvert ! queue ! appsink */
    const lv_gstreamer_t * streamer = (const lv_gstreamer_t *)player;
    TEST_ASSERT_EQUAL(5, GST_BIN_NUMCHILDREN(streamer->pipeline));
}

void test_gstreamer_g2d_falls_back_to_software_with_scaling(void)
{
    skip_with_real_g2d();
    fake_g2d_refuses_stream = true;

    lv_obj_t * player = play_test_video(160, 120);
    assert_element_factory(player, "lv_gstreamer_video_convert", "videoconvert");
    assert_element_factory(player, "lv_gstreamer_video_scale", "videoscale");

    const lv_image_dsc_t * frame = lv_image_get_src(player);
    TEST_ASSERT_NOT_NULL(frame);
    TEST_ASSERT_EQUAL(160, frame->header.w);
    TEST_ASSERT_EQUAL(120, frame->header.h);
}

#else

void setUp(void) { }
void tearDown(void) { }
void test_gstreamer_g2d_converter_is_preferred(void) { }
void test_gstreamer_g2d_padded_stride(void) { }
void test_gstreamer_g2d_keeps_display_color_format(void) { }
void test_gstreamer_g2d_falls_back_to_software(void) { }
void test_gstreamer_g2d_falls_back_to_software_with_scaling(void) { }

#endif /* LV_USE_GSTREAMER */
#endif /* LV_BUILD_TEST */
