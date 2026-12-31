#if LV_BUILD_TEST
#include "../lvgl.h"
#include "unity/unity.h"

#include <linux/input.h>
#include <string.h>
#include <unistd.h>

static int write_fd;
static lv_indev_t * indev;

void setUp(void)
{
    int fds[2];
    TEST_ASSERT_EQUAL_INT(0, pipe(fds));
    write_fd = fds[1];

    /* The driver takes ownership of the read end and closes it on indev delete. */
    indev = lv_evdev_create_fd(LV_INDEV_TYPE_POINTER, fds[0]);
    TEST_ASSERT_NOT_NULL(indev);
}

void tearDown(void)
{
    lv_indev_delete(indev);
    close(write_fd);
}

/* Writes of up to PIPE_BUF bytes to a pipe are atomic, so there are no partial writes to handle. */
static void write_input_event(uint16_t type, uint16_t code, int32_t value)
{
    struct input_event ev;
    memset(&ev, 0, sizeof(ev));
    ev.type = type;
    ev.code = code;
    ev.value = value;
    TEST_ASSERT_EQUAL_INT(sizeof(ev), write(write_fd, &ev, sizeof(ev)));
}

static void write_slot(int32_t slot, int32_t tracking_id)
{
    write_input_event(EV_ABS, ABS_MT_SLOT, slot);
    write_input_event(EV_ABS, ABS_MT_TRACKING_ID, tracking_id);
    write_input_event(EV_SYN, SYN_REPORT, 0);
}

static lv_indev_data_t read_indev(void)
{
    lv_indev_data_t data;
    lv_memzero(&data, sizeof(data));
    lv_indev_get_read_cb(indev)(indev, &data);
    return data;
}

/* A press and release that are both buffered before the driver reads must be
 * reported one after the other. */
void test_evdev_fast_tap_press_must_not_be_dropped(void)
{
    write_input_event(EV_KEY, BTN_TOUCH, 1);
    write_input_event(EV_SYN, SYN_REPORT, 0);
    write_input_event(EV_KEY, BTN_TOUCH, 0);
    write_input_event(EV_SYN, SYN_REPORT, 0);

    lv_indev_data_t data = read_indev();
    TEST_ASSERT_EQUAL_INT(LV_INDEV_STATE_PRESSED, data.state);
    TEST_ASSERT_TRUE(data.continue_reading);

    data = read_indev();
    TEST_ASSERT_EQUAL_INT(LV_INDEV_STATE_RELEASED, data.state);
}

/* With gesture recognition only the first slot drives the pointer, so lifting a
 * second finger must not hide the next release of the first one. */
void test_evdev_fast_release_after_second_finger_must_not_be_dropped(void)
{
    write_slot(0, 1);
    write_slot(1, 2);
    write_slot(1, -1);

    lv_indev_data_t data;
    do {
        data = read_indev();
        TEST_ASSERT_EQUAL_INT(LV_INDEV_STATE_PRESSED, data.state);
    } while(data.continue_reading);

    write_slot(0, -1);
    write_slot(0, 3);

    data = read_indev();
    TEST_ASSERT_EQUAL_INT(LV_INDEV_STATE_RELEASED, data.state);
    TEST_ASSERT_TRUE(data.continue_reading);

    data = read_indev();
    TEST_ASSERT_EQUAL_INT(LV_INDEV_STATE_PRESSED, data.state);
}

#endif
