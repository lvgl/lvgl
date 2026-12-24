#include "lv_fs_private.h"
#if LV_USE_FS_ARDUINO_ESP_LITTLEFS

#include "../core/lv_global.h"
#include <LittleFS.h>
#include <new>

#if !LV_FS_IS_VALID_LETTER(LV_FS_ARDUINO_ESP_LITTLEFS_LETTER)
    #error "Invalid drive letter"
#endif

typedef struct ArduinoEspLittleFile {
    File file;
} ArduinoEspLittleFile;

/**********************
 *  STATIC PROTOTYPES
 **********************/
static void fs_init(void);
static void * fs_open(lv_fs_drv_t * drv, const char * path, lv_fs_mode_t mode);
static lv_fs_res_t fs_close(lv_fs_drv_t * drv, void * file_p);
static lv_fs_res_t fs_read(lv_fs_drv_t * drv, void * file_p, void * buf, uint32_t btr, uint32_t * br);
static lv_fs_res_t fs_write(lv_fs_drv_t * drv, void * file_p, const void * buf, uint32_t btw, uint32_t * bw);
static lv_fs_res_t fs_seek(lv_fs_drv_t * drv, void * file_p, uint32_t pos, lv_fs_whence_t whence);
static lv_fs_res_t fs_tell(lv_fs_drv_t * drv, void * file_p, uint32_t * pos_p);
static void * fs_dir_open(lv_fs_drv_t * drv, const char * path);
static lv_fs_res_t fs_dir_read(lv_fs_drv_t * drv, void * dir_p, char * fn, uint32_t fn_len);

/**
 * Register a driver for the LittleFS File System interface
 */
extern "C" void lv_fs_arduino_esp_littlefs_init(void)
{
    fs_init();

    lv_fs_drv_t * fs_drv = &(LV_GLOBAL_DEFAULT()->arduino_esp_littlefs_fs_drv);
    lv_fs_drv_init(fs_drv);

    fs_drv->letter = LV_FS_ARDUINO_ESP_LITTLEFS_LETTER;
    fs_drv->open_cb = fs_open;
    fs_drv->close_cb = fs_close;
    fs_drv->read_cb = fs_read;
    fs_drv->write_cb = fs_write;
    fs_drv->seek_cb = fs_seek;
    fs_drv->tell_cb = fs_tell;

    fs_drv->dir_close_cb = fs_close;
    fs_drv->dir_open_cb = fs_dir_open;
    fs_drv->dir_read_cb = fs_dir_read;

    lv_fs_drv_register(fs_drv);
}

/**********************
 *   STATIC FUNCTIONS
 **********************/

/*Initialize your Storage device and File system.*/
static void fs_init(void)
{
    LittleFS.begin();
}

/**
 * Open a file
 * @param drv       pointer to a driver where this function belongs
 * @param path      path to the file beginning with the driver letter (e.g. S:/folder/file.txt)
 * @param mode      read: FS_MODE_RD, write: FS_MODE_WR, both: FS_MODE_RD | FS_MODE_WR,
 *                  FS_MODE_CREATE or FS_MODE_TRUNC can be added to FS_MODE_WR to create/truncate the file
 * @return          a file descriptor or NULL on error
 */
static void * fs_open(lv_fs_drv_t * drv, const char * path, lv_fs_mode_t mode)
{
    LV_ASSERT(path != NULL);
    LV_UNUSED(drv);

    const bool trunc = (mode & LV_FS_MODE_TRUNC) != 0;
    const bool create = (mode & LV_FS_MODE_CREATE) != 0;
    const lv_fs_mode_t rw_mode = (lv_fs_mode_t)(mode & ~(LV_FS_MODE_TRUNC | LV_FS_MODE_CREATE));

    const char * flags;
    if(rw_mode == LV_FS_MODE_WR)
        flags = FILE_WRITE; /*"w" always creates and truncates*/
    else if(rw_mode == LV_FS_MODE_RD)
        flags = FILE_READ;
    else if(rw_mode == (LV_FS_MODE_WR | LV_FS_MODE_RD))
        flags = trunc ? "w+" : FILE_WRITE;
    else {
        LV_LOG_WARN("Unsupported mode: 0x%x", (unsigned)mode);
        return NULL;
    }

    char buf[LV_FS_MAX_PATH_LEN];
    lv_snprintf(buf, sizeof(buf), LV_FS_ARDUINO_ESP_LITTLEFS_PATH "%s", path);

    /*Create the file if it doesn't exist, keeping its content if it does.
     *"w" would truncate it, so open an existing file with "r+".*/
    if(create && !trunc && (rw_mode & LV_FS_MODE_WR)) {
        flags = LittleFS.exists(buf) ? "r+" : "w+";
    }

    File file = LittleFS.open(buf, flags);
    if(!file) {
        return NULL;
    }

    ArduinoEspLittleFile * lf = new ArduinoEspLittleFile{file};

    return (void *)lf;
}

/**
 * Close an opened file
 * @param drv       pointer to a driver where this function belongs
 * @param file_p    pointer to a file_t variable. (opened with fs_open)
 * @return          LV_FS_RES_OK: no error or  any error from @lv_fs_res_t enum
 */
static lv_fs_res_t fs_close(lv_fs_drv_t * drv, void * file_p)
{
    LV_ASSERT(file_p != NULL);
    LV_UNUSED(drv);
    ArduinoEspLittleFile * lf = (ArduinoEspLittleFile *)file_p;
    lf->file.close();
    delete lf;

    return LV_FS_RES_OK;
}

/**
 * Read data from an opened file
 * @param drv       pointer to a driver where this function belongs
 * @param file_p    pointer to a file_t variable.
 * @param buf       pointer to a memory block where to store the read data
 * @param btr       number of Bytes To Read
 * @param br        the real number of read bytes (Byte Read)
 * @return          LV_FS_RES_OK: no error or any error from @lv_fs_res_t enum
 */
static lv_fs_res_t fs_read(lv_fs_drv_t * drv, void * file_p, void * buf, uint32_t btr, uint32_t * br)
{
    LV_ASSERT(file_p != NULL);
    LV_ASSERT(br != NULL);
    LV_ASSERT(buf != NULL || btr == 0);
    LV_UNUSED(drv);
    ArduinoEspLittleFile * lf = (ArduinoEspLittleFile *)file_p;
    *br = lf->file.read((uint8_t *)buf, btr);

    return (int32_t)(*br) < 0 ? LV_FS_RES_UNKNOWN : LV_FS_RES_OK;
}

/**
 * Write into a file
 * @param drv       pointer to a driver where this function belongs
 * @param file_p    pointer to a file_t variable
 * @param buf       pointer to a buffer with the bytes to write
 * @param btw       Bytes To Write
 * @param bw        the number of real written bytes (Bytes Written)
 * @return          LV_FS_RES_OK: no error or  any error from @lv_fs_res_t enum
 */
static lv_fs_res_t fs_write(lv_fs_drv_t * drv, void * file_p, const void * buf, uint32_t btw, uint32_t * bw)
{
    LV_UNUSED(drv);
    LV_ASSERT(file_p != NULL);
    LV_ASSERT(buf != NULL || btw == 0);
    LV_ASSERT(bw != NULL);
    ArduinoEspLittleFile * lf = (ArduinoEspLittleFile *)file_p;
    *bw = lf->file.write((uint8_t *)buf, btw);

    return (int32_t)(*bw) < 0 ? LV_FS_RES_UNKNOWN : LV_FS_RES_OK;
}

/**
 * Set the read write pointer. Also expand the file size if necessary.
 * @param drv       pointer to a driver where this function belongs
 * @param file_p    pointer to a file_t variable. (opened with fs_open )
 * @param pos       the new position of read write pointer
 * @param whence    tells from where to interpret the `pos`. See @lv_fs_whence_t
 * @return          LV_FS_RES_OK: no error or any error from @lv_fs_res_t enum
 */
static lv_fs_res_t fs_seek(lv_fs_drv_t * drv, void * file_p, uint32_t pos, lv_fs_whence_t whence)
{
    LV_ASSERT(file_p != NULL);
    LV_UNUSED(drv);
    SeekMode mode;
    if(whence == LV_FS_SEEK_SET)
        mode = SeekSet;
    else if(whence == LV_FS_SEEK_CUR)
        mode = SeekCur;
    else if(whence == LV_FS_SEEK_END)
        mode = SeekEnd;

    ArduinoEspLittleFile * lf = (ArduinoEspLittleFile *)file_p;

    int rc = lf->file.seek(pos, mode);

    return rc < 0 ? LV_FS_RES_UNKNOWN : LV_FS_RES_OK;
}

/**
 * Give the position of the read write pointer
 * @param drv       pointer to a driver where this function belongs
 * @param file_p    pointer to a file_p variable
 * @param pos_p     pointer to store the result
 * @return          LV_FS_RES_OK: no error or any error from @lv_fs_res_t enum
 */
static lv_fs_res_t fs_tell(lv_fs_drv_t * drv, void * file_p, uint32_t * pos_p)
{
    LV_ASSERT(file_p != NULL);
    LV_ASSERT(pos_p != NULL);
    LV_UNUSED(drv);
    ArduinoEspLittleFile * lf = (ArduinoEspLittleFile *)file_p;

    *pos_p = lf->file.position();

    return (int32_t)(*pos_p) < 0 ? LV_FS_RES_UNKNOWN : LV_FS_RES_OK;
}

/**
 * Open a directory
 * @param drv       pointer to a driver where this function belongs
 * @param path      path to the directory with the driver letter removed
 * @return          a directory descriptor or NULL on error
 */
static void * fs_dir_open(lv_fs_drv_t * drv, const char * path)
{
    LV_UNUSED(drv);
    LV_ASSERT(path != NULL);

    char buf[LV_FS_MAX_PATH_LEN];
    int len = lv_snprintf(buf, sizeof(buf), LV_FS_ARDUINO_ESP_LITTLEFS_PATH "%s", path);
    if(len < 0 || (size_t)len >= sizeof(buf)) return NULL;

    File dir = LittleFS.open(buf[0] == '\0' ? "/" : buf, "r");
    if(!dir || !dir.isDirectory()) return NULL;

    return new(std::nothrow) ArduinoEspLittleFile{dir};
}

/**
 * Read data from an opened directory
 * @param drv      pointer to a driver where this function belongs
 * @param dir_p    directory descriptor returned by fs_dir_open
 * @param fn       pointer to a buffer to store the filename
 * @param fn_len   length of the buffer to store the filename
 * @return         LV_FS_RES_OK: no error or any error from @lv_fs_res_t enum
 */
static lv_fs_res_t fs_dir_read(lv_fs_drv_t * drv, void * dir_p, char * fn, uint32_t fn_len)
{
    LV_UNUSED(drv);
    LV_ASSERT(dir_p != NULL);
    LV_ASSERT(fn != NULL);
    LV_ASSERT(fn_len > 0);

    ArduinoEspLittleFile * dir = static_cast<ArduinoEspLittleFile *>(dir_p);

    fn[0] = '\0';
    for(File entry = dir->file.openNextFile(); entry; entry = dir->file.openNextFile()) {
        const char * name = entry.name();
        if(lv_strcmp(name, ".") == 0 || lv_strcmp(name, "..") == 0) continue;

        if(entry.isDirectory()) lv_snprintf(fn, fn_len, "/%s", name);
        else lv_strlcpy(fn, name, fn_len);
        break;
    }

    return LV_FS_RES_OK;
}

#else /*LV_USE_FS_ARDUINO_ESP_LITTLEFS == 0*/

#if defined(LV_FS_ARDUINO_ESP_LITTLEFS_LETTER) && LV_FS_ARDUINO_ESP_LITTLEFS_LETTER != '\0'
    #warning "LV_USE_FS_ARDUINO_ESP_LITTLEFS is not enabled but LV_FS_ARDUINO_ESP_LITTLEFS_LETTER is set"
#endif

#endif /*LV_USE_FS_ARDUINO_ESP_LITTLEFS*/
