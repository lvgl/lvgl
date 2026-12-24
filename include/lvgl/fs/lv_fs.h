/**
 * @file lv_fs.h
 *
 */

#ifndef LV_FS_H
#define LV_FS_H

#ifdef __cplusplus
extern "C" {
#endif

/*********************
 *      INCLUDES
 *********************/
#include "../config/lv_conf_internal.h"
#include "../lv_types.h"

/*********************
 *      DEFINES
 *********************/
#define LV_FS_MAX_FN_LENGTH 64
#define LV_FS_MAX_PATH_LENGTH 256

#define LV_FS_CACHE_FROM_BUFFER   UINT32_MAX

/**********************
 *      TYPEDEFS
 **********************/

/**
 * Errors in the file system module.
 */
typedef enum {
    LV_FS_RES_OK = 0,
    LV_FS_RES_HW_ERR,     /*Low level hardware error*/
    LV_FS_RES_FS_ERR,     /*Error in the file system structure*/
    LV_FS_RES_NOT_EX,     /*Driver, file or directory is not exists*/
    LV_FS_RES_FULL,       /*Disk full*/
    LV_FS_RES_LOCKED,     /*The file is already opened*/
    LV_FS_RES_DENIED,     /*Access denied. Check 'fs_open' modes and write protect*/
    LV_FS_RES_BUSY,       /*The file system now can't handle it, try later*/
    LV_FS_RES_TOUT,       /*Process time outed*/
    LV_FS_RES_NOT_IMP,    /*Requested function is not implemented*/
    LV_FS_RES_OUT_OF_MEM, /*Not enough memory for an internal operation*/
    LV_FS_RES_INV_PARAM,  /*Invalid parameter among arguments*/
    LV_FS_RES_DRIVE_LETTER_ALREADY_USED, /*A drive with this letter is already registered*/
    LV_FS_RES_UNKNOWN,    /*Other unknown error*/
} lv_fs_res_t;

/**
 * File open mode.
 * LV_FS_MODE_RD and LV_FS_MODE_WR can be combined with `|`.
 * LV_FS_MODE_CREATE and LV_FS_MODE_TRUNC are modifiers and must be combined with LV_FS_MODE_WR.
 */
typedef enum {
    LV_FS_MODE_WR = 0x01,
    LV_FS_MODE_RD = 0x02,
    /**
     * Open for writing and discard the content (set the length to 0) if the file exists.
     * Whether a missing file is created is not defined: add LV_FS_MODE_CREATE if it
     * must be. `LV_FS_MODE_WR | LV_FS_MODE_CREATE | LV_FS_MODE_TRUNC` is like `fopen(path, "w")`.
     * Use it as `LV_FS_MODE_WR | LV_FS_MODE_TRUNC`, or
     * `LV_FS_MODE_RD | LV_FS_MODE_WR | LV_FS_MODE_TRUNC` to read back too.
     * Without it, the behavior of LV_FS_MODE_WR is up to the driver.
     */
    LV_FS_MODE_TRUNC = 0x04,
    /**
     * Open for writing and create the file if it doesn't exist. The content of an existing
     * file is kept, unless LV_FS_MODE_TRUNC is also given. Like `open(path, O_WRONLY | O_CREAT)`.
     * Use it as `LV_FS_MODE_WR | LV_FS_MODE_CREATE`, or
     * `LV_FS_MODE_RD | LV_FS_MODE_WR | LV_FS_MODE_CREATE` to read back too.
     */
    LV_FS_MODE_CREATE = 0x08,
} lv_fs_mode_t;

/**
 * Seek modes.
 */
typedef enum {
    LV_FS_SEEK_SET = 0x00,      /**< Set the position from absolutely (from the start of file)*/
    LV_FS_SEEK_CUR = 0x01,      /**< Set the position from the current position*/
    LV_FS_SEEK_END = 0x02,      /**< Set the position from the end of the file*/
} lv_fs_whence_t;

/**
 * Size and type of a file or directory, see `lv_fs_stat`
 */
typedef struct {
    uint32_t size;  /**< Size in bytes, 0 for a directory */
    bool is_dir;    /**< true for a directory, false for a file */
} lv_fs_stat_t;

struct _lv_fs_drv_t;
typedef struct _lv_fs_drv_t lv_fs_drv_t;
struct _lv_fs_drv_t {
    char letter;
    uint32_t cache_size;
    bool (*ready_cb)(lv_fs_drv_t * drv);

    void(*remove_cb)(lv_fs_drv_t * drv); /*Optional*/

    /**
     * Optional. Fill `stat` with the size and type of the file or directory at `path` (after the driver letter),
     * without opening it. Return `LV_FS_RES_NOT_EX` if it doesn't exist.
     * Without it, `lv_fs_stat` still works through `open_cb` and `dir_open_cb`, just more slowly.
     */
    lv_fs_res_t (*stat_cb)(lv_fs_drv_t * drv, const char * path, lv_fs_stat_t * stat);

    /*If `cache_size` is `LV_FS_CACHE_FROM_BUFFER`, the returned pointer is not used (the file handle is the
     *`lv_fs_file_t`), so it must not need to be freed. `open_cb` only accepts the mode, NULL rejects it.*/
    void * (*open_cb)(lv_fs_drv_t * drv, const char * path, lv_fs_mode_t mode);
    lv_fs_res_t (*close_cb)(lv_fs_drv_t * drv, void * file_p);
    lv_fs_res_t (*read_cb)(lv_fs_drv_t * drv, void * file_p, void * buf, uint32_t btr, uint32_t * br);
    lv_fs_res_t (*write_cb)(lv_fs_drv_t * drv, void * file_p, const void * buf, uint32_t btw, uint32_t * bw);
    lv_fs_res_t (*seek_cb)(lv_fs_drv_t * drv, void * file_p, uint32_t pos, lv_fs_whence_t whence);
    lv_fs_res_t (*tell_cb)(lv_fs_drv_t * drv, void * file_p, uint32_t * pos_p);

    /**
     * Optional. Give a read-only pointer to `len` bytes of an open file, starting at `offset`.
     * Only called on drives that also have `seek_cb` and `tell_cb` (the range is checked against
     * the file size), with `len` not 0 and the range within the file.
     * The pointer must stay valid until `unmap_cb` is called with it, or until the file is closed
     * when there is no `unmap_cb`. Must not change the file position.
     * Return `LV_FS_RES_NOT_IMP` if this file can't be mapped.
     */
    lv_fs_res_t (*map_cb)(lv_fs_drv_t * drv, void * file_p, uint32_t offset, uint32_t len, const void ** ptr);

    /**
     * Optional. Release a mapping made by `map_cb`; `ptr` and `len` are the ones `map_cb` got and gave.
     */
    lv_fs_res_t (*unmap_cb)(lv_fs_drv_t * drv, void * file_p, const void * ptr, uint32_t len);

    void * (*dir_open_cb)(lv_fs_drv_t * drv, const char * path);
    lv_fs_res_t (*dir_read_cb)(lv_fs_drv_t * drv, void * rddir_p, char * fn, uint32_t fn_len);
    lv_fs_res_t (*dir_close_cb)(lv_fs_drv_t * drv, void * rddir_p);

    void * user_data; /**< Custom file user data*/
};

typedef struct {
    void * file_d;
    lv_fs_drv_t * drv;
    lv_fs_file_cache_t * cache;
} lv_fs_file_t;


typedef struct {
    void * dir_d;
    lv_fs_drv_t * drv;
} lv_fs_dir_t;


/** Extended path object to specify buffer for memory-mapped files */
typedef struct {
    char path[64];   /**<  Store the driver letter address and size*/
} lv_fs_path_ex_t;


/**********************
 * GLOBAL PROTOTYPES
 **********************/

/**
 * Initialize a file system driver with default values.
 * It is used to ensure all fields have known values and not memory junk.
 * After it you can set the fields.
 * @param drv     pointer to driver variable to initialize
 */
void lv_fs_drv_init(lv_fs_drv_t * drv);

/**
 * Add a new drive
 * @param drv       pointer to an lv_fs_drv_t structure which is inited with the
 *                  corresponding function pointers. Only pointer is saved, so the
 *                  driver should be static or dynamically allocated.
 */
void lv_fs_drv_register(lv_fs_drv_t * drv);

/**
 * Give a pointer to a driver from its letter
 * @param letter    the driver-identifier letter
 * @return          pointer to a driver or NULL if not found
 */
lv_fs_drv_t * lv_fs_get_drv(char letter);

/**
 * Remove a drive and call its remove function if available
 * @param letter letter identifier of the drive to remove
 */
void lv_fs_remove_drive(char letter);

/**
 * Test if a drive is ready or not. If the `ready` function was not initialized `true` will be
 * returned.
 * @param letter    letter of the drive
 * @return          true: drive is ready; false: drive is not ready
 */
bool lv_fs_is_ready(char letter);

/**
 * Get the size and type of a file or directory
 * @param path      path to the file or directory beginning with the driver letter (e.g. S:/folder/file.txt)
 * @param stat      pointer to a lv_fs_stat_t variable to fill
 * @return          LV_FS_RES_OK or any error from lv_fs_res_t enum
 *                  (LV_FS_RES_NOT_EX if the driver, file or directory doesn't exist)
 *                  (LV_FS_RES_NOT_IMP if the driver can't stat, open files or open directories)
 */
lv_fs_res_t lv_fs_stat(const char * path, lv_fs_stat_t * stat);

/**
 * Open a file
 * @param file_p    pointer to a lv_fs_file_t variable
 * @param path      path to the file beginning with the driver letter (e.g. S:/folder/file.txt)
 * @param mode      read: LV_FS_MODE_RD, write: LV_FS_MODE_WR, both: LV_FS_MODE_RD | LV_FS_MODE_WR.
 *                  Add LV_FS_MODE_TRUNC (only valid together with LV_FS_MODE_WR) to truncate the
 *                  file to 0 bytes if it exists, and/or LV_FS_MODE_CREATE (also only valid together
 *                  with LV_FS_MODE_WR) to create it if it is missing.
 * @return          LV_FS_RES_OK or any error from lv_fs_res_t enum
 *                  (LV_FS_RES_INV_PARAM if LV_FS_MODE_TRUNC or LV_FS_MODE_CREATE is used without LV_FS_MODE_WR)
 *                  (LV_FS_RES_UNKNOWN if LV_FS_MODE_TRUNC is used on a memory-mapped file, see `lv_fs_make_path_from_buffer`)
 */
lv_fs_res_t lv_fs_open(lv_fs_file_t * file_p, const char * path, lv_fs_mode_t mode);

/**
 * Create a special object from buffer/ memory address which looks like a file and can be passed
 * as path to `lv_fs_open` and other functions accepting a path.
 *
 * For example
 * @code
 *      //Create a PNG file from t a buffer and use it
 *      lv_fs_path_ex_t p;
 *      lv_fs_make_path_from_buffer(&p, 'A', my_buf, my_buf_size, "png");
 *      lv_image_set_src(image1, &p);
 *
 * @endcode
 * @param path      path to a lv_fs_path_ex object
 * @param letter    the identifier letter of the driver. E.g. `LV_FS_MEMFS_LETTER`
 * @param buf       address of the memory buffer
 * @param size      size of the memory buffer in bytes
 * @param ext       the extension, e.g. "png". @nullable When NULL no extension is added.
 */
void lv_fs_make_path_from_buffer(lv_fs_path_ex_t * path, char letter, const void * buf, uint32_t size,
                                 const char * ext);

/**
 * Get the buffer address and size from a path object
 * @param path      pointer to an initialized `lv_fs_path_ex` data
 * @param buffer    pointer to a `void *` variable to store the address
 * @param size      pointer to an `uint32_t` data to store the size
 * @return          LV_RESULT_OK: buffer and size are set; LV_RESULT_INVALID: an error happened.
 */
lv_result_t lv_fs_get_buffer_from_path(lv_fs_path_ex_t * path, void ** buffer, uint32_t * size);

/**
 * Close an already opened file
 * @param file_p    pointer to a lv_fs_file_t variable
 * @return          LV_FS_RES_OK or any error from lv_fs_res_t enum
 */
lv_fs_res_t lv_fs_close(lv_fs_file_t * file_p);

/**
 * Read from a file
 * @param file_p    pointer to a lv_fs_file_t variable
 * @param buf       pointer to a buffer where the read bytes are stored
 * @param btr       Bytes To Read
 * @param br        the number of real read bytes (Bytes Read). @nullable
 * @return          LV_FS_RES_OK or any error from lv_fs_res_t enum
 */
lv_fs_res_t lv_fs_read(lv_fs_file_t * file_p, void * buf, uint32_t btr, uint32_t * br);

/**
 * Write into a file
 * @param file_p    pointer to a lv_fs_file_t variable
 * @param buf       pointer to a buffer with the bytes to write
 * @param btw       Bytes To Write
 * @param bw        the number of real written bytes (Bytes Written). @nullable
 * @return          LV_FS_RES_OK or any error from lv_fs_res_t enum
 */
lv_fs_res_t lv_fs_write(lv_fs_file_t * file_p, const void * buf, uint32_t btw, uint32_t * bw);

/**
 * Set the position of the 'cursor' (read write pointer) in a file
 * @param file_p    pointer to a lv_fs_file_t variable
 * @param pos       the new position expressed in bytes index (0: start of file)
 * @param whence    tells from where to set position. See lv_fs_whence_t
 * @return          LV_FS_RES_OK or any error from lv_fs_res_t enum
 */
lv_fs_res_t lv_fs_seek(lv_fs_file_t * file_p, uint32_t pos, lv_fs_whence_t whence);

/**
 * Give the position of the read write pointer
 * @param file_p    pointer to a lv_fs_file_t variable
 * @param pos       pointer to store the position of the read write pointer
 * @return          LV_FS_RES_OK or any error from 'fs_res_t'
 */
lv_fs_res_t lv_fs_tell(lv_fs_file_t * file_p, uint32_t * pos);

/**
 * Get a read-only pointer to a range of an open file, without copying it.
 * The pointer stays valid until `lv_fs_unmap` is called with it which must be called
 * before `lv_fs_close`.
 *
 * A file can have several mappings at once, also overlapping ones.
 *
 * The mapped range must not change while it is mapped so on't write or truncate the file until
 * every mapping of it is released.
 *
 * @param file_p    pointer to an open `lv_fs_file_t`
 * @param offset    start of the range in the file, in bytes
 * @param len       length of the range in bytes, not 0
 * @param ptr       set to the start of the range on success, left unchanged on failure
 * @return          LV_FS_RES_OK on success;
 *                  LV_FS_RES_NOT_IMP if the drive can't map files: read the range with `lv_fs_read` instead;
 *                  LV_FS_RES_INV_PARAM if `len` is 0 or the range doesn't fit in the file;
 *                  another error code from the driver otherwise
 */
lv_fs_res_t lv_fs_map(lv_fs_file_t * file_p, uint32_t offset, uint32_t len, const void ** ptr);

/**
 * Release a mapping made by `lv_fs_map`. The pointer must not be used afterwards.
 * @param file_p    the file the mapping was made from
 * @param ptr       the pointer `lv_fs_map` gave @nullable
 * @param len       the `len` given to `lv_fs_map`
 * @return          LV_FS_RES_OK on success, or an error code
 */
lv_fs_res_t lv_fs_unmap(lv_fs_file_t * file_p, const void * ptr, uint32_t len);

/**
 * Get the size in bytes of an open file.
 * The file read/write position will not be affected.
 * @param file_p    pointer to a lv_fs_file_t variable
 * @param size_res  pointer to store the file size
 * @return          LV_FS_RES_OK or any error from `lv_fs_res_t`
 */
lv_fs_res_t lv_fs_get_size(lv_fs_file_t * file_p, uint32_t * size_res);

/**
 * Get the size in bytes of a file at the given path, 0 for a directory. See `lv_fs_stat`.
 * @param path      the path of the file
 * @param size_res  pointer to store the file size
 * @return          LV_FS_RES_OK or any error from `lv_fs_res_t`
 *                  (LV_FS_RES_NOT_EX if the driver, file or directory doesn't exist)
 */
lv_fs_res_t lv_fs_path_get_size(const char * path, uint32_t * size_res);

/**
 * Read the contents of a file at the given path into a buffer.
 * @param buf        a buffer to read the contents of the file into
 * @param buf_size   the size of the buffer and the amount to read from the file
 * @param path       the path of the file
 * @return           LV_FS_RES_OK on success, LV_FS_RES_UNKNOWN if fewer than
 *                   `buf_size` bytes could be read from the file,
 *                   or any error from `lv_fs_res_t`
 */
lv_fs_res_t lv_fs_load_to_buf(void * buf, uint32_t buf_size, const char * path);

/**
 * Load a file into a memory buffer.
 * @param path      the path of the file
 * @param size      pointer to store the size of the loaded file
 * @return          a pointer to the loaded file buffer, or NULL if an error occurred
 */
void * lv_fs_load_with_alloc(const char * path, uint32_t * size);

/**
 * Initialize a 'fs_dir_t' variable for directory reading
 * @param rddir_p   pointer to a 'lv_fs_dir_t' variable
 * @param path      path to a directory
 * @return          LV_FS_RES_OK or any error from lv_fs_res_t enum
 */
lv_fs_res_t lv_fs_dir_open(lv_fs_dir_t * rddir_p, const char * path);

/**
 * Read the next filename form a directory.
 * The name of the directories will begin with '/'
 * @param rddir_p   pointer to an initialized 'fs_dir_t' variable
 * @param fn        pointer to a buffer to store the filename
 * @param fn_len    length of the buffer to store the filename
 * @return          LV_FS_RES_OK or any error from lv_fs_res_t enum
 */
lv_fs_res_t lv_fs_dir_read(lv_fs_dir_t * rddir_p, char * fn, uint32_t fn_len);

/**
 * Close the directory reading
 * @param rddir_p   pointer to an initialized 'fs_dir_t' variable
 * @return          LV_FS_RES_OK or any error from lv_fs_res_t enum
 */
lv_fs_res_t lv_fs_dir_close(lv_fs_dir_t * rddir_p);

/**
 * Fill a buffer with the letters of existing drivers
 * @param buf       buffer to store the letters ('\0' added after the last letter)
 * @return          the buffer
 */
char * lv_fs_get_letters(char * buf);

/**
 * Return with the extension of the filename
 * @param fn        string with a filename
 * @return          pointer to the beginning extension or empty string if no extension
 */
const char * lv_fs_get_ext(const char * fn);

/**
 * Step up one level
 * @param path      pointer to a file name
 * @return          the truncated file name
 */
char * lv_fs_up(char * path);

/**
 * Get the last element of a path (e.g. U:/folder/file -> file)
 * @param path      pointer to a file name
 * @return          pointer to the beginning of the last element in the path
 */
const char * lv_fs_get_last(const char * path);

/**
 * Concatenate two path components and automatically add/remove a separator as needed.
 * buf, buf_sz, and the return value are analogous to lv_snprintf
 * @param buf     the buffer to place the result in
 * @param buf_sz  the size of buf. At most buf_sz - 1 characters will be written to buf,
 *                and a null terminator
 * @param base    the first path component
 * @param end     the second path component
 * @return        the number of characters (not including the null terminator)
 *                that would be written to buf, even if buf_sz-1 was smaller
 */
int lv_fs_path_join(char * buf, size_t buf_sz, const char * base, const char * end);

/**********************
 *      MACROS
 **********************/

#ifdef __cplusplus
} /*extern "C"*/
#endif

#endif /*LV_FS_H*/
