/**
 * @file lv_fs_posix.c
 *
 */

/*********************
 *      INCLUDES
 *********************/
#include "lv_fs_private.h"
#include "../core/lv_global.h"

#if LV_USE_FS_POSIX

#ifdef _WIN32
    #error "Win32 does not support the full POSIX API"
#endif

#include <fcntl.h>
#include <stdio.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <sys/mman.h>
#include <dirent.h>
#include <unistd.h>
#include <errno.h>

/*********************
 *      DEFINES
 *********************/

#if !LV_FS_IS_VALID_LETTER(LV_FS_POSIX_LETTER)
    #error "Invalid drive letter"
#endif

/** The reason for 'fd + 1' is because open() may return a legal fd with a value of 0,
  * preventing it from being judged as NULL when converted to a pointer type.
  */
#define FILEP2FD(file_p) ((lv_uintptr_t)(file_p) - 1)
#define FD2FILEP(fd) ((void *)(lv_uintptr_t)((fd) + 1))

/**********************
 *      TYPEDEFS
 **********************/

/**********************
 *  STATIC PROTOTYPES
 **********************/
static lv_fs_res_t fs_stat(lv_fs_drv_t * drv, const char * path, lv_fs_stat_t * st);
static void * fs_open(lv_fs_drv_t * drv, const char * path, lv_fs_mode_t mode);
static lv_fs_res_t fs_close(lv_fs_drv_t * drv, void * file_p);
static lv_fs_res_t fs_read(lv_fs_drv_t * drv, void * file_p, void * buf, uint32_t btr, uint32_t * br);
static lv_fs_res_t fs_write(lv_fs_drv_t * drv, void * file_p, const void * buf, uint32_t btw, uint32_t * bw);
static lv_fs_res_t fs_seek(lv_fs_drv_t * drv, void * file_p, uint32_t pos, lv_fs_whence_t whence);
static lv_fs_res_t fs_tell(lv_fs_drv_t * drv, void * file_p, uint32_t * pos_p);
static lv_fs_res_t fs_map(lv_fs_drv_t * drv, void * file_p, uint32_t offset, uint32_t len, const void ** ptr);
static lv_fs_res_t fs_unmap(lv_fs_drv_t * drv, void * file_p, const void * ptr, uint32_t len);
static void * fs_dir_open(lv_fs_drv_t * drv, const char * path);
static lv_fs_res_t fs_dir_read(lv_fs_drv_t * drv, void * dir_p, char * fn, uint32_t fn_len);
static lv_fs_res_t fs_dir_close(lv_fs_drv_t * drv, void * dir_p);
static lv_fs_res_t fs_errno_to_res(int errno_val);

/**********************
 *  STATIC VARIABLES
 **********************/

/**********************
 *      MACROS
 **********************/

/**********************
 *   GLOBAL FUNCTIONS
 **********************/

/**
 * Register a driver for the File system interface
 */
void lv_fs_posix_init(void)
{
    /*---------------------------------------------------
     * Register the file system interface in LVGL
     *--------------------------------------------------*/

    lv_fs_drv_t * fs_drv_p = &(LV_GLOBAL_DEFAULT()->posix_fs_drv);
    lv_fs_drv_init(fs_drv_p);

    /*Set up fields...*/
    fs_drv_p->letter = LV_FS_POSIX_LETTER;
    fs_drv_p->cache_size = LV_FS_POSIX_CACHE_SIZE;

    fs_drv_p->stat_cb = fs_stat;
    fs_drv_p->open_cb = fs_open;
    fs_drv_p->close_cb = fs_close;
    fs_drv_p->read_cb = fs_read;
    fs_drv_p->write_cb = fs_write;
    fs_drv_p->seek_cb = fs_seek;
    fs_drv_p->tell_cb = fs_tell;
    fs_drv_p->map_cb = fs_map;
    fs_drv_p->unmap_cb = fs_unmap;

    fs_drv_p->dir_close_cb = fs_dir_close;
    fs_drv_p->dir_open_cb = fs_dir_open;
    fs_drv_p->dir_read_cb = fs_dir_read;

    lv_fs_drv_register(fs_drv_p);
}

/**********************
 *   STATIC FUNCTIONS
 **********************/

static lv_fs_res_t fs_stat(lv_fs_drv_t * drv, const char * path, lv_fs_stat_t * st)
{
    LV_UNUSED(drv);
    LV_ASSERT(path != NULL);
    char buf[LV_FS_MAX_PATH_LEN];
    lv_snprintf(buf, sizeof(buf), LV_FS_POSIX_PATH "%s", path);
    struct stat sst;
    if(stat(buf, &sst) < 0) {
        return fs_errno_to_res(errno);
    }
    st->is_dir = S_ISDIR(sst.st_mode);
    if(st->is_dir) {
        st->size = 0;
    }
    else {
        st->size = (uint64_t)sst.st_size > UINT32_MAX ? UINT32_MAX : (uint32_t)sst.st_size;
    }
    return LV_FS_RES_OK;
}

/**
 * Open a file
 * @param drv   pointer to a driver where this function belongs
 * @param path  path to the file beginning with the driver letter (e.g. S:/folder/file.txt)
 * @param mode  read: FS_MODE_RD, write: FS_MODE_WR, both: FS_MODE_RD | FS_MODE_WR,
 *              FS_MODE_CREATE or FS_MODE_TRUNC can be added to FS_MODE_WR to create/truncate the file
 * @return a file handle or -1 in case of fail
 */
static void * fs_open(lv_fs_drv_t * drv, const char * path, lv_fs_mode_t mode)
{
    LV_ASSERT(path != NULL);
    LV_UNUSED(drv);

    const bool trunc = (mode & LV_FS_MODE_TRUNC) != 0;
    const bool create = (mode & LV_FS_MODE_CREATE) != 0;
    const lv_fs_mode_t rw_mode = (lv_fs_mode_t)(mode & ~(LV_FS_MODE_TRUNC | LV_FS_MODE_CREATE));

    int flags = 0;
    if(rw_mode == LV_FS_MODE_WR) flags = O_WRONLY | O_CREAT;
    else if(rw_mode == LV_FS_MODE_RD) flags = O_RDONLY;
    else if(rw_mode == (LV_FS_MODE_WR | LV_FS_MODE_RD)) flags = O_RDWR | O_CREAT;

    if(create && (rw_mode & LV_FS_MODE_WR)) flags |= O_CREAT;
    if(trunc && (rw_mode & LV_FS_MODE_WR)) flags |= O_TRUNC;

    /*Make the path relative to the current directory (the projects root folder)*/
    char buf[LV_FS_MAX_PATH_LEN];
    lv_snprintf(buf, sizeof(buf), LV_FS_POSIX_PATH "%s", path);

    int fd = open(buf, flags, 0666);
    if(fd < 0) {
        return NULL;
    }

    return FD2FILEP(fd);
}

/**
 * Close an opened file
 * @param drv       pointer to a driver where this function belongs
 * @param file_p    a file handle. (opened with fs_open)
 * @return LV_FS_RES_OK: no error, the file is read
 *         any error from lv_fs_res_t enum
 */
static lv_fs_res_t fs_close(lv_fs_drv_t * drv, void * file_p)
{
    LV_ASSERT(file_p != NULL);
    LV_UNUSED(drv);

    int fd = FILEP2FD(file_p);
    int ret = close(fd);
    if(ret < 0) {
        LV_LOG_WARN("Could not close file: %d, errno: %d", fd, errno);
        return fs_errno_to_res(errno);
    }

    return LV_FS_RES_OK;
}

/**
 * Read data from an opened file
 * @param drv       pointer to a driver where this function belongs
 * @param file_p    a file handle variable.
 * @param buf       pointer to a memory block where to store the read data
 * @param btr       number of Bytes To Read
 * @param br        the real number of read bytes (Byte Read)
 * @return LV_FS_RES_OK: no error, the file is read
 *         any error from lv_fs_res_t enum
 */
static lv_fs_res_t fs_read(lv_fs_drv_t * drv, void * file_p, void * buf, uint32_t btr, uint32_t * br)
{
    LV_ASSERT(file_p != NULL);
    LV_ASSERT(buf != NULL || btr == 0);
    LV_ASSERT(br != NULL);
    LV_UNUSED(drv);

    int fd = FILEP2FD(file_p);
    ssize_t ret = read(fd, buf, btr);
    if(ret < 0) {
        LV_LOG_WARN("Could not read file: %d, errno: %d", fd, errno);
        return fs_errno_to_res(errno);
    }

    *br = (uint32_t)ret;
    return LV_FS_RES_OK;
}

/**
 * Write into a file
 * @param drv       pointer to a driver where this function belongs
 * @param file_p    a file handle variable
 * @param buf       pointer to a buffer with the bytes to write
 * @param btw       Bytes To Write
 * @param bw        the number of real written bytes (Bytes Written). NULL if unused.
 * @return LV_FS_RES_OK or any error from lv_fs_res_t enum
 */
static lv_fs_res_t fs_write(lv_fs_drv_t * drv, void * file_p, const void * buf, uint32_t btw, uint32_t * bw)
{
    LV_UNUSED(drv);
    LV_ASSERT(file_p != NULL);
    LV_ASSERT(buf != NULL || btw == 0);
    LV_ASSERT(bw != NULL);

    int fd = FILEP2FD(file_p);
    ssize_t ret = write(fd, buf, btw);
    if(ret < 0) {
        LV_LOG_WARN("Could not write file: %d, errno: %d", fd, errno);
        return fs_errno_to_res(errno);
    }

    *bw = (uint32_t)ret;
    return LV_FS_RES_OK;
}

/**
 * Set the read write pointer. Also expand the file size if necessary.
 * @param drv       pointer to a driver where this function belongs
 * @param file_p    a file handle variable. (opened with fs_open )
 * @param pos       the new position of read write pointer
 * @return LV_FS_RES_OK: no error, the file is read
 *         any error from lv_fs_res_t enum
 */
static lv_fs_res_t fs_seek(lv_fs_drv_t * drv, void * file_p, uint32_t pos, lv_fs_whence_t whence)
{
    LV_ASSERT(file_p != NULL);
    LV_UNUSED(drv);
    int w;
    switch(whence) {
        case LV_FS_SEEK_SET:
            w = SEEK_SET;
            break;
        case LV_FS_SEEK_CUR:
            w = SEEK_CUR;
            break;
        case LV_FS_SEEK_END:
            w = SEEK_END;
            break;
        default:
            return LV_FS_RES_INV_PARAM;
    }

    int fd = FILEP2FD(file_p);
    off_t offset = lseek(fd, pos, w);
    if(offset < 0) {
        LV_LOG_WARN("Could not seek file: %d, errno: %d", fd, errno);
        return fs_errno_to_res(errno);
    }

    return LV_FS_RES_OK;
}

/**
 * Give the position of the read write pointer
 * @param drv       pointer to a driver where this function belongs
 * @param file_p    a file handle variable
 * @param pos_p     pointer to store the result
 * @return LV_FS_RES_OK: no error, the file is read
 *         any error from lv_fs_res_t enum
 */
static lv_fs_res_t fs_tell(lv_fs_drv_t * drv, void * file_p, uint32_t * pos_p)
{
    LV_ASSERT(file_p != NULL);
    LV_ASSERT(pos_p != NULL);
    LV_UNUSED(drv);

    int fd = FILEP2FD(file_p);
    off_t offset = lseek(fd, 0, SEEK_CUR);
    if(offset < 0) {
        LV_LOG_WARN("Could not get position of file: %d, errno: %d", fd, errno);
        return fs_errno_to_res(errno);
    }

    *pos_p = (uint32_t)offset;
    return LV_FS_RES_OK;
}

static lv_fs_res_t fs_map(lv_fs_drv_t * drv, void * file_p, uint32_t offset, uint32_t len, const void ** ptr)
{
    LV_ASSERT(file_p != NULL);
    LV_UNUSED(drv);

    int fd = FILEP2FD(file_p);
    /*mmap needs a page-aligned offset*/
    uint32_t delta = offset % (uint32_t)sysconf(_SC_PAGESIZE);
    void * base = mmap(NULL, len + delta, PROT_READ, MAP_SHARED, fd, offset - delta);
    if(base == MAP_FAILED) {
        /*special case for mmap where ENODEV means the filesystem can't map files*/
        if(errno == ENODEV) {
            return LV_FS_RES_NOT_IMP;
        }
        return fs_errno_to_res(errno);
    }
    *ptr = (const uint8_t *)base + delta;
    return LV_FS_RES_OK;
}

static lv_fs_res_t fs_unmap(lv_fs_drv_t * drv, void * file_p, const void * ptr, uint32_t len)
{
    LV_UNUSED(drv);
    LV_UNUSED(file_p);

    uintptr_t delta = (uintptr_t)ptr % (uintptr_t)sysconf(_SC_PAGESIZE);
    void * base = (void *)((const uint8_t *)ptr - delta);
    if(munmap(base, len + delta) < 0) {
        return fs_errno_to_res(errno);
    }
    return LV_FS_RES_OK;
}

/**
 * Initialize a 'fs_read_dir_t' variable for directory reading
 * @param drv   pointer to a driver where this function belongs
 * @param path  path to a directory
 * @return pointer to an initialized 'DIR' or 'HANDLE' variable
 */
static void * fs_dir_open(lv_fs_drv_t * drv, const char * path)
{
    LV_ASSERT(path != NULL);
    LV_UNUSED(drv);

    /*Make the path relative to the current directory (the projects root folder)*/
    char buf[256];
    lv_snprintf(buf, sizeof(buf), LV_FS_POSIX_PATH "%s", path);

    void * dir = opendir(buf);
    if(!dir) {
        return NULL;
    }

    return dir;
}

/**
 * Read the next filename from a directory.
 * The name of the directories will begin with '/'
 * @param drv       pointer to a driver where this function belongs
 * @param dir_p     pointer to an initialized 'DIR' or 'HANDLE' variable
 * @param fn        pointer to a buffer to store the filename
 * @param fn_len    length of the buffer to store the filename
 * @return LV_FS_RES_OK or any error from lv_fs_res_t enum
 */
static lv_fs_res_t fs_dir_read(lv_fs_drv_t * drv, void * dir_p, char * fn, uint32_t fn_len)
{
    LV_ASSERT(dir_p != NULL);
    LV_ASSERT(fn != NULL);
    LV_UNUSED(drv);
    LV_ASSERT(fn_len > 0);

    struct dirent * entry;
    do {
        entry = readdir(dir_p);
        if(entry) {
            if(entry->d_type == DT_DIR) lv_snprintf(fn, fn_len, "/%s", entry->d_name);
            else lv_strlcpy(fn, entry->d_name, fn_len);
        }
        else {
            lv_strlcpy(fn, "", fn_len);
        }
    } while(lv_strcmp(fn, "/.") == 0 || lv_strcmp(fn, "/..") == 0);

    return LV_FS_RES_OK;
}

/**
 * Close the directory reading
 * @param drv   pointer to a driver where this function belongs
 * @param dir_p pointer to an initialized 'DIR' or 'HANDLE' variable
 * @return LV_FS_RES_OK or any error from lv_fs_res_t enum
 */
static lv_fs_res_t fs_dir_close(lv_fs_drv_t * drv, void * dir_p)
{
    LV_ASSERT(dir_p != NULL);
    LV_UNUSED(drv);

    int ret = closedir(dir_p);
    if(ret < 0) {
        LV_LOG_WARN("Could not close directory: errno: %d", errno);
        return fs_errno_to_res(errno);
    }

    return LV_FS_RES_OK;
}

/**
 * Convert an errno value to a lv_fs_res_t value
 * @param errno_val an errno value
 * @return a corresponding lv_fs_res_t value
 */
static lv_fs_res_t fs_errno_to_res(int errno_val)
{
    switch(errno_val) {
        case 0:
            return LV_FS_RES_OK;

        case EIO: /* I/O error */
            return LV_FS_RES_HW_ERR;

        case EFAULT: /* Bad address */
            return LV_FS_RES_FS_ERR;

        case ENOTDIR:
        case ENOENT: /* No such file or directory */
            return LV_FS_RES_NOT_EX;

        case ENOSPC: /* No space left on device */
            return LV_FS_RES_FULL;

        case EALREADY: /* Operation already in progress */
            return LV_FS_RES_LOCKED;

        case EACCES: /* Permission denied */
            return LV_FS_RES_DENIED;

        case EBUSY: /* Device or resource busy */
            return LV_FS_RES_BUSY;

        case ETIMEDOUT: /* Connection timed out */
            return LV_FS_RES_TOUT;

        case ENOSYS: /* Invalid system call number */
            return LV_FS_RES_NOT_IMP;

        case ENOMEM: /* Out of memory */
            return LV_FS_RES_OUT_OF_MEM;

        case EINVAL: /* "Invalid argument" */
            return LV_FS_RES_INV_PARAM;

        default:
            break;
    }

    return LV_FS_RES_UNKNOWN;
}

#else /*LV_USE_FS_POSIX == 0*/

#if defined(LV_FS_POSIX_LETTER) && LV_FS_POSIX_LETTER != '\0'
    #warning "LV_USE_FS_POSIX is not enabled but LV_FS_POSIX_LETTER is set"
#endif

#endif /*LV_USE_FS_POSIX*/
