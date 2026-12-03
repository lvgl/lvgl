/**
 * @file lv_fs_memfs.c
 */

/*********************
 *      INCLUDES
 *********************/
#include "lv_fs_private.h"
#if LV_USE_FS_MEMFS

/*********************
 *      DEFINES
 *********************/

#if !LV_FS_IS_VALID_LETTER(LV_FS_MEMFS_LETTER)
    #error "Invalid drive letter"
#endif

/**********************
 *      TYPEDEFS
 **********************/

typedef struct {
    const uint8_t * buf;
    uint32_t size;
    uint32_t pos;
} memfs_file_t;

/**********************
*  STATIC PROTOTYPES
**********************/

static void * fs_open(lv_fs_drv_t * drv, const char * path, lv_fs_mode_t mode);
static lv_fs_res_t fs_close(lv_fs_drv_t * drv, void * file_p);
static lv_fs_res_t fs_read(lv_fs_drv_t * drv, void * file_p, void * buf, uint32_t btr, uint32_t * br);
static lv_fs_res_t fs_seek(lv_fs_drv_t * drv, void * file_p, uint32_t pos, lv_fs_whence_t whence);
static lv_fs_res_t fs_tell(lv_fs_drv_t * drv, void * file_p, uint32_t * pos_p);
static lv_fs_res_t fs_map(lv_fs_drv_t * drv, void * file_p, uint32_t offset, uint32_t len, const void ** ptr);

/**********************
 *  STATIC VARIABLES
 **********************/

static lv_fs_drv_t fs_drv; /*A driver descriptor*/

/**********************
 *      MACROS
 **********************/

/**********************
 *   GLOBAL FUNCTIONS
 **********************/

/**
 * Register a driver for the File system interface
 */
void lv_fs_memfs_init(void)
{
    /*---------------------------------------------------
     * Register the file system interface in LVGL
     *--------------------------------------------------*/

    lv_fs_drv_init(&fs_drv);

    /*Set up fields...*/
    fs_drv.letter = LV_FS_MEMFS_LETTER;
    fs_drv.cache_size = 0;

    fs_drv.open_cb = fs_open;
    fs_drv.close_cb = fs_close;
    fs_drv.read_cb = fs_read;
    fs_drv.write_cb = NULL;
    fs_drv.seek_cb = fs_seek;
    fs_drv.tell_cb = fs_tell;
    fs_drv.map_cb = fs_map;

    fs_drv.dir_close_cb = NULL;
    fs_drv.dir_open_cb = NULL;
    fs_drv.dir_read_cb = NULL;

    lv_fs_drv_register(&fs_drv);
}

/**********************
 *   STATIC FUNCTIONS
 **********************/

/**
 * Open a file
 * @param drv   pointer to a driver where this function belongs
 * @param path  pointer to an extended path object containing the memory buffer address and size
 * @param mode  read: FS_MODE_RD (currently only reading from the buffer is supported)
 * @return pointer to FIL struct or NULL in case of fail
 */
static void * fs_open(lv_fs_drv_t * drv, const char * path, lv_fs_mode_t mode)
{
    LV_ASSERT(path != NULL);
    LV_UNUSED(drv);

    /*The buffer is read-only, there is nothing to truncate. Fail instead of silently keeping the content.*/
    if(mode & LV_FS_MODE_TRUNC) {
        LV_LOG_WARN("LV_FS_MODE_TRUNC is not supported for memory-mapped files");
        return NULL;
    }

    memfs_file_t * f = lv_malloc(sizeof(*f));
    if(!f) {
        return NULL;
    }
    void * buffer;
    if(lv_fs_parse_buffer_path(path, &buffer, &f->size) != LV_RESULT_OK) {
        lv_free(f);
        return NULL;
    }
    f->pos = 0;
    f->buf = buffer;
    return (void *)f;
}

/**
 * Close an opened file
 * @param drv       pointer to a driver where this function belongs
 * @param file_p    pointer to a FILE variable. (opened with fs_open)
 * @return LV_FS_RES_OK: no error, the file is read
 *         any error from lv_fs_res_t enum
 */
static lv_fs_res_t fs_close(lv_fs_drv_t * drv, void * file_p)
{
    LV_UNUSED(drv);
    lv_free(file_p);
    return LV_FS_RES_OK;
}

/**
 * Read data from an opened file
 * @param drv       pointer to a driver where this function belongs
 * @param file_p    pointer to a FILE variable.
 * @param buf       pointer to a memory block where to store the read data
 * @param btr       number of Bytes To Read
 * @param br        the real number of read bytes (Byte Read)
 * @return LV_FS_RES_OK: no error, the file is read
 *         any error from lv_fs_res_t enum
 */
static lv_fs_res_t fs_read(lv_fs_drv_t * drv, void * file_p, void * buf, uint32_t btr, uint32_t * br)
{
    LV_UNUSED(drv);
    LV_ASSERT(br != NULL);
    LV_ASSERT(file_p != NULL);

    memfs_file_t * f = (memfs_file_t *)file_p;
    if(f->pos >= f->size) {
        *br = 0;
        return LV_FS_RES_OK;
    }

    uint32_t n = LV_MIN(btr, f->size - f->pos);
    lv_memcpy(buf, f->buf + f->pos, n);
    f->pos += n;
    *br = n;
    return LV_FS_RES_OK;
}

static lv_fs_res_t fs_map(lv_fs_drv_t * drv, void * file_p, uint32_t offset, uint32_t len, const void ** ptr)
{
    LV_UNUSED(drv);
    LV_UNUSED(len);
    LV_ASSERT(ptr != NULL);
    LV_ASSERT(file_p != NULL);
    memfs_file_t * f = (memfs_file_t *)file_p;
    *ptr = f->buf + offset;
    return LV_FS_RES_OK;
}

static lv_fs_res_t fs_seek(lv_fs_drv_t * drv, void * file_p, uint32_t pos, lv_fs_whence_t whence)
{
    LV_ASSERT(file_p != NULL);
    LV_UNUSED(drv);
    memfs_file_t * f = (memfs_file_t *)file_p;
    switch(whence) {
        case LV_FS_SEEK_SET:
            f->pos = pos;
            break;
        case LV_FS_SEEK_CUR:
            f->pos += pos;
            break;
        case LV_FS_SEEK_END:
            f->pos = f->size + pos;
            break;
    }
    return LV_FS_RES_OK;
}

/**
 * Give the position of the read write pointer
 * @param drv       pointer to a driver where this function belongs
 * @param file_p    pointer to a FILE variable
 * @param pos_p     pointer to store the result
 * @return LV_FS_RES_OK: no error, the file is read
 *         any error from lv_fs_res_t enum
 */
static lv_fs_res_t fs_tell(lv_fs_drv_t * drv, void * file_p, uint32_t * pos_p)
{
    LV_ASSERT(file_p != NULL);
    LV_ASSERT(pos_p != NULL);
    LV_UNUSED(drv);
    memfs_file_t * f = (memfs_file_t *)file_p;
    *pos_p = f->pos;
    return LV_FS_RES_OK;
}

#else /*LV_USE_FS_MEMFS == 0*/

#if defined(LV_FS_MEMFS_LETTER) && LV_FS_MEMFS_LETTER != '\0'
    #warning "LV_USE_FS_MEMFS is not enabled but LV_FS_MEMFS_LETTER is set"
#endif

#endif /*LV_USE_FS_MEMFS*/
