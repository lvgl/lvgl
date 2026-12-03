/**
 * @file lv_fs_private.h
 *
 */

#ifndef LV_FS_PRIVATE_H
#define LV_FS_PRIVATE_H

#ifdef __cplusplus
extern "C" {
#endif

/*********************
 *      INCLUDES
 *********************/

#include "../lvgl_public.h"

/*********************
 *      DEFINES
 *********************/

/**********************
 *      TYPEDEFS
 **********************/

struct _lv_fs_file_cache_t {
    uint32_t start;
    uint32_t end;
    uint32_t file_position;
    void * buffer;
};

/**********************
 * GLOBAL PROTOTYPES
 **********************/

/**
 * Initialize the File system interface
 */
void lv_fs_init(void);

/**
 * Deinitialize the File system interface
 */
void lv_fs_deinit(void);

/**
 * Get the buffer address and size from the part of a buffer path after the driver letter and ':'
 * (what `lv_fs_make_path_from_buffer` writes there), e.g. what the memfs `open_cb` receives.
 * @param str       "<address>-<size>", optionally followed by ".<ext>"
 * @param buffer    set to the address, NULL on failure
 * @param size      set to the size, 0 on failure
 * @return          LV_RESULT_OK, or LV_RESULT_INVALID if there is no "-<size>" part
 */
lv_result_t lv_fs_parse_buffer_path(const char * str, void ** buffer, uint32_t * size);

/**********************
 *      MACROS
 **********************/

#ifdef __cplusplus
} /*extern "C"*/
#endif

#endif /*LV_FS_PRIVATE_H*/
