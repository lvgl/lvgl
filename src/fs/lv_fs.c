/**
 * @file lv_fs.c
 *
 */

/*********************
 *      INCLUDES
 *********************/

#include "lv_fs_private.h"
#include "../core/lv_global.h"

/*********************
 *      DEFINES
 *********************/

#if LV_FS_DEFAULT_DRIVER_LETTER != '\0' && (LV_FS_DEFAULT_DRIVER_LETTER < 'A' || 'Z' < LV_FS_DEFAULT_DRIVER_LETTER)
    #error "When enabled, LV_FS_DEFAULT_DRIVER_LETTER needs to be a capital ASCII letter (A-Z)"
#endif

#define fsdrv_ll_p &(LV_GLOBAL_DEFAULT()->fsdrv_ll)

/**********************
 *      TYPEDEFS
 **********************/
typedef struct {
    char driver_letter;
    const char * real_path;
} resolved_path_t;

/**********************
 *  STATIC PROTOTYPES
 **********************/
static resolved_path_t lv_fs_resolve_path(const char * path);
static lv_fs_res_t lv_fs_read_cached(lv_fs_file_t * file_p, void * buf, uint32_t btr, uint32_t * br);
static lv_fs_res_t lv_fs_write_cached(lv_fs_file_t * file_p, const void * buf, uint32_t btw, uint32_t * bw);
static lv_fs_res_t lv_fs_seek_cached(lv_fs_file_t * file_p, uint32_t pos, lv_fs_whence_t whence);
static lv_fs_res_t fs_open(lv_fs_file_t * file_p, const char * path, lv_fs_mode_t mode);
static lv_fs_res_t fs_dir_open(lv_fs_dir_t * rddir_p, const char * path);

#if LV_USE_LOG
    static const char * error_to_string(lv_fs_res_t res);
#endif

/**********************
 *  STATIC VARIABLES
 **********************/

/**********************
 *      MACROS
 **********************/

/**********************
 *   GLOBAL FUNCTIONS
 **********************/

void lv_fs_init(void)
{
    lv_ll_init(fsdrv_ll_p, sizeof(lv_fs_drv_t *));
}

void lv_fs_deinit(void)
{
    lv_ll_clear(fsdrv_ll_p);
}

bool lv_fs_is_ready(char letter)
{
    lv_fs_drv_t * drv = lv_fs_get_drv(letter);

    if(drv == NULL) return false; /*An unknown driver in not ready*/

    if(drv->ready_cb == NULL) return true; /*Assume the driver is always ready if no handler provided*/

    return drv->ready_cb(drv);
}

lv_fs_res_t lv_fs_stat(const char * path, lv_fs_stat_t * stat)
{
    LV_CHECK_ARG(path != NULL, return LV_FS_RES_INV_PARAM);
    LV_CHECK_ARG(stat != NULL, return LV_FS_RES_INV_PARAM);

    resolved_path_t resolved_path = lv_fs_resolve_path(path);
    lv_fs_drv_t * drv = lv_fs_get_drv(resolved_path.driver_letter);
    if(drv == NULL) {
        LV_LOG_WARN("Can't stat file (%s): unknown driver letter", path);
        return LV_FS_RES_NOT_EX;
    }
    if(drv->ready_cb && !drv->ready_cb(drv)) {
        LV_LOG_WARN("Can't stat file (%s): driver not ready", path);
        return LV_FS_RES_HW_ERR;
    }

    /* driver already implements stat so we rely on it*/
    if(drv->stat_cb) {
        return drv->stat_cb(drv, resolved_path.real_path, stat);
    }

    if(drv->dir_open_cb == NULL && drv->open_cb == NULL) {
        return LV_FS_RES_NOT_IMP;
    }

    /*Else fallback to trying to open the directory/file*/
    lv_fs_dir_t dir;
    lv_fs_res_t res = fs_dir_open(&dir, path);
    if(res == LV_FS_RES_OK) {
        stat->is_dir = true;
        stat->size = 0;
        lv_fs_dir_close(&dir);
        return res;
    }

    lv_fs_file_t file;
    res = fs_open(&file, path, LV_FS_MODE_RD);
    if(res == LV_FS_RES_OK) {
        stat->is_dir = false;
        res = lv_fs_get_size(&file, &stat->size);
        lv_fs_close(&file);
        return res;
    }
    return res == LV_FS_RES_UNKNOWN ? LV_FS_RES_NOT_EX : res;
}

lv_fs_res_t lv_fs_open(lv_fs_file_t * file_p, const char * path, lv_fs_mode_t mode)
{
    LV_CHECK_ARG(file_p != NULL, return LV_FS_RES_INV_PARAM);
    LV_CHECK_ARG(path != NULL, return LV_FS_RES_INV_PARAM);

    /*Creating or truncating a file makes sense only if it's open for writing*/
    LV_CHECK_ARG(!(mode & (LV_FS_MODE_TRUNC | LV_FS_MODE_CREATE)) || (mode & LV_FS_MODE_WR), return LV_FS_RES_INV_PARAM);

    lv_fs_res_t res = fs_open(file_p, path, mode);
    if(res != LV_FS_RES_OK) {
        LV_LOG_WARN("Failed to open file %s: %s", path, error_to_string(res));
    }
    return res;
}

void lv_fs_make_path_from_buffer(lv_fs_path_ex_t * path, char letter, const void * buf, uint32_t size, const char * ext)
{
    LV_CHECK_ARG(path != NULL, return);
    LV_CHECK_ARG(buf != NULL, return);

    /*Make a path the contains both the address and the size. */

    /*Don't add the '.' and the extension if the extension is NULL*/
    if(ext == NULL) {
        lv_snprintf(path->path, sizeof(path->path), "%c:%" LV_PRIuPTR "-%" LV_PRIu32, letter,
                    (lv_uintptr_t)buf, size);
    }
    else {
        lv_snprintf(path->path, sizeof(path->path), "%c:%" LV_PRIuPTR "-%" LV_PRIu32 ".%s", letter,
                    (lv_uintptr_t)buf, size, ext);
    }
}

lv_result_t lv_fs_get_buffer_from_path(lv_fs_path_ex_t * path, void ** buffer, uint32_t * size)
{
    LV_CHECK_ARG(path != NULL, return LV_RESULT_INVALID);
    LV_CHECK_ARG(buffer != NULL, return LV_RESULT_INVALID);
    LV_CHECK_ARG(size != NULL, return LV_RESULT_INVALID);

    *size = 0;
    *buffer = NULL;

    if(path->path[0] < 'A' || path->path[0] > 'Z') return LV_RESULT_INVALID;
    if(path->path[1] != ':') return LV_RESULT_INVALID;

    uint32_t i;
    lv_uintptr_t adr = 0;
    for(i = 2; path->path[i] != '-' && path->path[i] != '\0' && i < sizeof(path->path); i++) {
        adr = adr * 10;
        adr += path->path[i] - '0';
    }

    if(path->path[i] == '\0' || i == sizeof(path->path)) return LV_RESULT_INVALID;
    i++; /*Skip '-'*/

    for(; path->path[i] != '.' && path->path[i] != '\0' && i < sizeof(path->path); i++) {
        *size = (*size) * 10;
        *size += path->path[i] - '0';
    }

    *buffer = (void *)adr;

    return LV_RESULT_OK;
}

lv_fs_res_t lv_fs_close(lv_fs_file_t * file_p)
{
    LV_CHECK_ARG(file_p != NULL, return LV_FS_RES_INV_PARAM);

    if(file_p->drv == NULL) {
        return LV_FS_RES_INV_PARAM;
    }

    if(file_p->drv->close_cb == NULL) {
        return LV_FS_RES_NOT_IMP;
    }

    LV_PROFILER_FS_BEGIN;

    lv_fs_res_t res = file_p->drv->close_cb(file_p->drv, file_p->file_d);

    if(file_p->drv->cache_size && file_p->cache) {
        /* Only free cache if it was pre-allocated (for memory-mapped files it is never allocated) */
        if(file_p->drv->cache_size != LV_FS_CACHE_FROM_BUFFER && file_p->cache->buffer) {
            lv_free(file_p->cache->buffer);
        }

        lv_free(file_p->cache);
    }

    file_p->file_d = NULL;
    file_p->drv    = NULL;
    file_p->cache  = NULL;

    LV_PROFILER_FS_END;

    return res;
}

lv_fs_res_t lv_fs_read(lv_fs_file_t * file_p, void * buf, uint32_t btr, uint32_t * br)
{
    LV_CHECK_ARG(file_p != NULL, return LV_FS_RES_INV_PARAM);
    LV_CHECK_ARG(btr == 0 || buf != NULL, return LV_FS_RES_INV_PARAM);

    if(br != NULL) *br = 0;
    if(file_p->drv == NULL) return LV_FS_RES_INV_PARAM;

    if(file_p->drv->cache_size) {
        if(file_p->drv->read_cb == NULL || file_p->drv->seek_cb == NULL) return LV_FS_RES_NOT_IMP;
    }
    else {
        if(file_p->drv->read_cb == NULL) return LV_FS_RES_NOT_IMP;
    }

    LV_PROFILER_FS_BEGIN;

    uint32_t br_tmp = 0;
    lv_fs_res_t res;

    if(file_p->drv->cache_size) {
        res = lv_fs_read_cached(file_p, buf, btr, &br_tmp);
    }
    else {
        res = file_p->drv->read_cb(file_p->drv, file_p->file_d, buf, btr, &br_tmp);
    }

    if(br != NULL) *br = br_tmp;

    LV_PROFILER_FS_END;

    return res;
}

lv_fs_res_t lv_fs_write(lv_fs_file_t * file_p, const void * buf, uint32_t btw, uint32_t * bw)
{
    LV_CHECK_ARG(file_p != NULL, return LV_FS_RES_INV_PARAM);
    LV_CHECK_ARG(btw == 0 || buf != NULL, return LV_FS_RES_INV_PARAM);

    if(bw != NULL) *bw = 0;

    if(file_p->drv == NULL) {
        return LV_FS_RES_INV_PARAM;
    }

    if(file_p->drv->cache_size) {
        if(file_p->drv->write_cb == NULL || file_p->drv->seek_cb == NULL) return LV_FS_RES_NOT_IMP;
    }
    else {
        if(file_p->drv->write_cb == NULL) return LV_FS_RES_NOT_IMP;
    }

    LV_PROFILER_FS_BEGIN;

    lv_fs_res_t res;
    uint32_t bw_tmp = 0;
    if(file_p->drv->cache_size) {
        res = lv_fs_write_cached(file_p, buf, btw, &bw_tmp);
    }
    else {
        res = file_p->drv->write_cb(file_p->drv, file_p->file_d, buf, btw, &bw_tmp);
    }
    if(bw != NULL) *bw = bw_tmp;

    LV_PROFILER_FS_END;
    return res;
}

lv_fs_res_t lv_fs_seek(lv_fs_file_t * file_p, uint32_t pos, lv_fs_whence_t whence)
{
    LV_CHECK_ARG(file_p != NULL, return LV_FS_RES_INV_PARAM);

    if(file_p->drv == NULL) {
        return LV_FS_RES_INV_PARAM;
    }

    if(file_p->drv->cache_size) {
        if(file_p->drv->seek_cb == NULL || file_p->drv->tell_cb == NULL) return LV_FS_RES_NOT_IMP;
    }
    else {
        if(file_p->drv->seek_cb == NULL) return LV_FS_RES_NOT_IMP;
    }

    LV_PROFILER_FS_BEGIN;

    lv_fs_res_t res;
    if(file_p->drv->cache_size) {
        res = lv_fs_seek_cached(file_p, pos, whence);
    }
    else {
        res = file_p->drv->seek_cb(file_p->drv, file_p->file_d, pos, whence);
    }

    LV_PROFILER_FS_END;

    return res;
}

lv_fs_res_t lv_fs_tell(lv_fs_file_t * file_p, uint32_t * pos)
{
    LV_CHECK_ARG(file_p != NULL, return LV_FS_RES_INV_PARAM);
    LV_CHECK_ARG(pos != NULL, return LV_FS_RES_INV_PARAM);

    if(file_p->drv == NULL) {
        *pos = 0;
        return LV_FS_RES_INV_PARAM;
    }

    if(file_p->drv->cache_size == 0 && file_p->drv->tell_cb == NULL) {
        *pos = 0;
        return LV_FS_RES_NOT_IMP;
    }

    LV_PROFILER_FS_BEGIN;

    lv_fs_res_t res;
    if(file_p->drv->cache_size) {
        *pos = file_p->cache->file_position;
        res = LV_FS_RES_OK;
    }
    else {
        res = file_p->drv->tell_cb(file_p->drv, file_p->file_d, pos);
    }

    LV_PROFILER_FS_END;

    return res;
}

lv_fs_res_t lv_fs_map(lv_fs_file_t * file_p, uint32_t offset, uint32_t len, const void ** ptr)
{
    LV_CHECK_ARG(file_p != NULL, return LV_FS_RES_INV_PARAM);
    LV_CHECK_ARG(file_p->drv != NULL, return LV_FS_RES_INV_PARAM);
    LV_CHECK_ARG(len > 0, return LV_FS_RES_INV_PARAM);
    LV_CHECK_ARG(ptr != NULL, return LV_FS_RES_INV_PARAM);

    /* TODO: refactor the memfs driver to use map/unmap which means
     * the special handling for LV_FS_CACHE_FROM_BUFFER can go away
     */
    if(file_p->drv->cache_size == LV_FS_CACHE_FROM_BUFFER) {
        uint32_t size = file_p->cache->end;
        if(offset > size || len > size - offset) {
            return LV_FS_RES_INV_PARAM;
        }
        *ptr = (const uint8_t *)file_p->cache->buffer + offset;
        return LV_FS_RES_OK;
    }

    if(!file_p->drv->map_cb) {
        return LV_FS_RES_NOT_IMP;
    }

    uint32_t size = 0;
    lv_fs_res_t res = lv_fs_get_size(file_p, &size);
    if(res != LV_FS_RES_OK) {
        return res;
    }

    if(offset > size || len > size - offset) {
        return LV_FS_RES_INV_PARAM;
    }

    return file_p->drv->map_cb(file_p->drv, file_p->file_d, offset, len, ptr);
}

lv_fs_res_t lv_fs_unmap(lv_fs_file_t * file_p, const void * ptr, uint32_t len)
{
    LV_CHECK_ARG(file_p != NULL, return LV_FS_RES_INV_PARAM);
    LV_CHECK_ARG(file_p->drv != NULL, return LV_FS_RES_INV_PARAM);
    LV_CHECK_ARG(ptr == NULL || len > 0, return LV_FS_RES_INV_PARAM);
    if(ptr == NULL) {
        return LV_FS_RES_OK;
    }
    if(!file_p->drv->unmap_cb) {
        return LV_FS_RES_OK;
    }

    return file_p->drv->unmap_cb(file_p->drv, file_p->file_d, ptr, len);
}

lv_fs_res_t lv_fs_get_size(lv_fs_file_t * file_p, uint32_t * size_res)
{
    LV_CHECK_ARG(file_p != NULL, return LV_FS_RES_INV_PARAM);
    LV_CHECK_ARG(size_res != NULL, return LV_FS_RES_INV_PARAM);

    uint32_t original_pos;
    lv_fs_res_t ret = lv_fs_tell(file_p, &original_pos);
    if(ret != LV_FS_RES_OK) {
        return ret;
    }

    ret = lv_fs_seek(file_p, 0, LV_FS_SEEK_END);
    if(ret != LV_FS_RES_OK) {
        return ret;
    }

    ret = lv_fs_tell(file_p, size_res);

    if(ret != LV_FS_RES_OK || *size_res != original_pos) {
        lv_fs_res_t seek_res = lv_fs_seek(file_p, original_pos, LV_FS_SEEK_SET);
        if(ret == LV_FS_RES_OK) {
            ret = seek_res;
        }
    }

    return ret;
}

lv_fs_res_t lv_fs_path_get_size(const char * path, uint32_t * size_res)
{
    LV_CHECK_ARG(path != NULL, return LV_FS_RES_INV_PARAM);
    LV_CHECK_ARG(size_res != NULL, return LV_FS_RES_INV_PARAM);

    lv_fs_stat_t st;
    lv_fs_res_t res = lv_fs_stat(path, &st);
    if(res == LV_FS_RES_OK) {
        *size_res = st.size;
    }
    return res;
}

lv_fs_res_t lv_fs_load_to_buf(void * buf, uint32_t buf_size, const char * path)
{
    LV_CHECK_ARG(buf != NULL, return LV_FS_RES_INV_PARAM);
    LV_CHECK_ARG(path != NULL, return LV_FS_RES_INV_PARAM);
    LV_CHECK_ARG(buf_size > 0, return LV_FS_RES_INV_PARAM);

    lv_fs_file_t file;
    lv_fs_res_t ret = lv_fs_open(&file, path, LV_FS_MODE_RD);
    if(ret != LV_FS_RES_OK) {
        return ret;
    }

    uint32_t bytes_read;
    ret = lv_fs_read(&file, buf, buf_size, &bytes_read);

    if(ret == LV_FS_RES_OK && bytes_read != buf_size) {
        LV_LOG_WARN("Only %"LV_PRIu32" bytes out of %"LV_PRIu32" were read from the file to the buffer",
                    bytes_read, buf_size);
        ret = LV_FS_RES_UNKNOWN;
    }

    lv_fs_res_t close_res = lv_fs_close(&file);
    if(ret == LV_FS_RES_OK) {
        ret = close_res;
    }

    return ret;
}

void * lv_fs_load_with_alloc(const char * path, uint32_t * size)
{
    LV_CHECK_ARG(path != NULL, return NULL);
    LV_CHECK_ARG(size != NULL, return NULL);

    lv_fs_file_t file;
    uint8_t * data = NULL;

    lv_fs_res_t ret = lv_fs_open(&file, path, LV_FS_MODE_RD);
    if(ret != LV_FS_RES_OK) {
        LV_LOG_WARN("can't open file %s, res %d", path, ret);
        return NULL;
    }

    ret = lv_fs_get_size(&file, size);
    if(ret != LV_FS_RES_OK) {
        LV_LOG_WARN("can't get file size %s, res %d", path, ret);
        goto fail;
    }

    data = lv_malloc(*size);
    if(data == NULL) {
        LV_LOG_WARN("malloc failed for data with size %" LV_PRIu32, *size);
        goto fail;
    }

    uint32_t bytes_read;
    ret = lv_fs_read(&file, data, *size, &bytes_read);
    if(ret != LV_FS_RES_OK || bytes_read != *size) {
        LV_LOG_WARN("read %s failed, rn %" LV_PRIu32 ", res %d", path, bytes_read, ret);
        lv_free(data);
        data = NULL;
    }

fail:
    lv_fs_close(&file);
    return data;
}

lv_fs_res_t lv_fs_dir_open(lv_fs_dir_t * rddir_p, const char * path)
{
    LV_CHECK_ARG(rddir_p != NULL, return LV_FS_RES_INV_PARAM);
    LV_CHECK_ARG(path != NULL, return LV_FS_RES_INV_PARAM);

    lv_fs_res_t res = fs_dir_open(rddir_p, path);
    if(res != LV_FS_RES_OK) {
        LV_LOG_WARN("Failed to open directory %s: %s", path, error_to_string(res));
    }
    return res;
}

lv_fs_res_t lv_fs_dir_read(lv_fs_dir_t * rddir_p, char * fn, uint32_t fn_len)
{
    LV_CHECK_ARG(rddir_p != NULL, return LV_FS_RES_INV_PARAM);
    LV_CHECK_ARG(fn != NULL, return LV_FS_RES_INV_PARAM);
    LV_CHECK_ARG(fn_len > 0, return LV_FS_RES_INV_PARAM);

    if(rddir_p->drv == NULL || rddir_p->dir_d == NULL) {
        fn[0] = '\0';
        return LV_FS_RES_INV_PARAM;
    }

    if(rddir_p->drv->dir_read_cb == NULL) {
        fn[0] = '\0';
        return LV_FS_RES_NOT_IMP;
    }

    LV_PROFILER_FS_BEGIN;

    lv_fs_res_t res = rddir_p->drv->dir_read_cb(rddir_p->drv, rddir_p->dir_d, fn, fn_len);

    LV_PROFILER_FS_END;

    return res;
}

lv_fs_res_t lv_fs_dir_close(lv_fs_dir_t * rddir_p)
{
    LV_CHECK_ARG(rddir_p != NULL, return LV_FS_RES_INV_PARAM);

    if(rddir_p->drv == NULL || rddir_p->dir_d == NULL) {
        return LV_FS_RES_INV_PARAM;
    }

    if(rddir_p->drv->dir_close_cb == NULL) {
        return LV_FS_RES_NOT_IMP;
    }

    LV_PROFILER_FS_BEGIN;

    lv_fs_res_t res = rddir_p->drv->dir_close_cb(rddir_p->drv, rddir_p->dir_d);

    rddir_p->dir_d = NULL;
    rddir_p->drv   = NULL;

    LV_PROFILER_FS_END;

    return res;
}

void lv_fs_drv_init(lv_fs_drv_t * drv)
{
    LV_CHECK_ARG(drv != NULL, return);

    lv_memzero(drv, sizeof(lv_fs_drv_t));
}

void lv_fs_drv_register(lv_fs_drv_t * drv)
{
    LV_CHECK_ARG(drv != NULL, return);

    /*Save the new driver*/
    lv_fs_drv_t ** new_drv;
    new_drv = lv_ll_ins_head(fsdrv_ll_p);
    LV_ASSERT_MALLOC(new_drv);
    if(new_drv == NULL) return;

    *new_drv = drv;
}

void lv_fs_remove_drive(char letter)
{
    lv_fs_drv_t ** drv = lv_ll_get_head(fsdrv_ll_p);
    while(drv) {
        lv_fs_drv_t ** next = lv_ll_get_next(fsdrv_ll_p, drv);
        if((*drv)->letter == letter) {
            lv_ll_remove(fsdrv_ll_p, drv); /* remove the drive from the list of registered drives */
            if((*drv)->remove_cb) {
                (*drv)->remove_cb(*drv); /* call the remove callback if available */
            }
            lv_free(drv); /* free the list node*/
        }
        drv = next;
    }
}

lv_fs_drv_t * lv_fs_get_drv(char letter)
{
    lv_fs_drv_t ** drv;

    LV_LL_READ(fsdrv_ll_p, drv) {
        if((*drv)->letter == letter) {
            return *drv;
        }
    }

    return NULL;
}

char * lv_fs_get_letters(char * buf)
{
    LV_CHECK_ARG(buf != NULL, return NULL);

    lv_fs_drv_t ** drv;
    uint8_t i = 0;

    LV_LL_READ(fsdrv_ll_p, drv) {
        buf[i] = (*drv)->letter;
        i++;
    }

    buf[i] = '\0';

    return buf;
}

const char * lv_fs_get_ext(const char * fn)
{
    LV_CHECK_ARG(fn != NULL, return "");

    size_t i;
    for(i = lv_strlen(fn); i > 0; i--) {
        if(fn[i] == '.') {
            return &fn[i + 1];
        }
        else if(fn[i] == '/' || fn[i] == '\\') {
            return ""; /*No extension if a '\' or '/' found*/
        }
    }

    return ""; /*Empty string if no '.' in the file name.*/
}

char * lv_fs_up(char * path)
{
    LV_CHECK_ARG(path != NULL, return NULL);

    size_t len = lv_strlen(path);
    if(len == 0) return path;

    len--; /*Go before the trailing '\0'*/

    /*Ignore trailing '/' or '\'*/
    while(path[len] == '/' || path[len] == '\\') {
        path[len] = '\0';
        if(len > 0)
            len--;
        else
            return path;
    }

    size_t i;
    for(i = len; i > 0; i--) {
        if(path[i] == '/' || path[i] == '\\') break;
    }

    if(i > 0) path[i] = '\0';

    return path;
}

const char * lv_fs_get_last(const char * path)
{
    LV_CHECK_ARG(path != NULL, return NULL);

    size_t len = lv_strlen(path);
    if(len == 0) return path;

    len--; /*Go before the trailing '\0'*/

    /*Ignore trailing '/' or '\'*/
    while(path[len] == '/' || path[len] == '\\') {
        if(len > 0)
            len--;
        else
            return path;
    }

    size_t i;
    for(i = len; i > 0; i--) {
        if(path[i] == '/' || path[i] == '\\' || path[i] == ':') break;
    }

    /*No '/' or '\' in the path so return with path itself*/
    if(i == 0) return path;

    return &path[i + 1];
}

int lv_fs_path_join(char * buf, size_t buf_sz, const char * base, const char * end)
{
    LV_CHECK_ARG(buf != NULL, return -1);
    LV_CHECK_ARG(base != NULL, return -1);
    LV_CHECK_ARG(end != NULL, return -1);
    LV_CHECK_ARG(buf_sz > 0, return -1);

    if(base[0] == '\0') return lv_strlcpy(buf, end, buf_sz);
    if(end[0] == '\0') return lv_strlcpy(buf, base, buf_sz);

    size_t base_len = lv_strlen(base);
    char base_end_char = base_len ? base[base_len - 1] : '\0';

    bool base_has_sep = base_end_char == '/' || base_end_char == '\\';
    bool end_has_sep = end[0] == '/' || end[0] == '\\';

    if(base_has_sep && end_has_sep) {
        end++;
        end_has_sep = false;
    }

    const char * sep = "/";
    if(base_has_sep || end_has_sep) {
        sep = "";
    }

    return lv_snprintf(buf, buf_sz, "%s%s%s", base, sep, end);
}

/**********************
 *   STATIC FUNCTIONS
 **********************/

/**
 * Extract the drive letter and the real path from LVGL's "abstracted file system" path string
 * @param path path string (E.g. S:/folder/file.txt)
 */
static resolved_path_t lv_fs_resolve_path(const char * path)
{
    LV_ASSERT(path != NULL);
    resolved_path_t resolved;

#if LV_FS_DEFAULT_DRIVER_LETTER != '\0' /* When using default driver-identifier letter, strict format (X:) is mandatory */
    bool has_drive_prefix = ('A' <= path[0]) && (path[0] <= 'Z') && (path[1] == ':');

    if(has_drive_prefix) {
        resolved.driver_letter = path[0];
        resolved.real_path = path + 2;
    }
    else {
        resolved.driver_letter = LV_FS_DEFAULT_DRIVER_LETTER;
        resolved.real_path = path;
    }
# else /*Lean rules for backward compatibility*/
    resolved.driver_letter = path[0];

    if(*path != '\0') {
        path++; /*Ignore the driver letter*/
        if(*path == ':') path++;
    }

    resolved.real_path = path;
#endif

    return resolved;
}

static lv_fs_res_t lv_fs_read_cached(lv_fs_file_t * file_p, void * buf, uint32_t btr, uint32_t * br)
{
    LV_ASSERT(file_p != NULL);
    LV_ASSERT(buf != NULL || btr == 0);
    LV_ASSERT(br != NULL);
    lv_fs_res_t res = LV_FS_RES_OK;
    uint32_t file_position = file_p->cache->file_position;
    uint32_t start = file_p->cache->start;
    uint32_t end = file_p->cache->end;
    char * buffer = file_p->cache->buffer;
    uint32_t buffer_size = file_p->drv->cache_size;

    if(start <= file_position && file_position <= end) {
        /* Data can be read from cache buffer */
        uint32_t buffer_remaining_length = (uint32_t)end - file_position + 1;
        uint32_t buffer_offset = (end - start) - buffer_remaining_length + 1;

        /* Do not allow reading beyond the actual memory block for memory-mapped files.
         * For them `end` is the buffer size, so only `buffer_remaining_length - 1` bytes are valid*/
        if(file_p->drv->cache_size == LV_FS_CACHE_FROM_BUFFER) {
            if(btr >= buffer_remaining_length)
                btr = buffer_remaining_length - 1;
        }

        if(btr <= buffer_remaining_length) {
            /*Data is in cache buffer, and buffer end not reached, no need to read from FS*/
            lv_memcpy(buf, buffer + buffer_offset, btr);
            *br = btr;
        }
        else {
            /*First part of data is in cache buffer, but we need to read rest of data from FS*/
            lv_memcpy(buf, buffer + buffer_offset, buffer_remaining_length);

            file_p->drv->seek_cb(file_p->drv, file_p->file_d, file_p->cache->end + 1,
                                 LV_FS_SEEK_SET);

            uint32_t bytes_read_to_buffer = 0;
            if(btr - buffer_remaining_length > buffer_size) {
                /*If remaining data chuck is bigger than buffer size, then do not use cache, instead read it directly from FS*/
                res = file_p->drv->read_cb(file_p->drv, file_p->file_d, (char *)buf + buffer_remaining_length,
                                           btr - buffer_remaining_length, &bytes_read_to_buffer);
            }
            else {
                /*If remaining data chunk is smaller than buffer size, then read into cache buffer*/
                res = file_p->drv->read_cb(file_p->drv, file_p->file_d, buffer, buffer_size, &bytes_read_to_buffer);
                file_p->cache->start = file_p->cache->end + 1;
                file_p->cache->end = file_p->cache->start + bytes_read_to_buffer - 1;

                uint16_t data_chunk_remaining = LV_MIN(btr - buffer_remaining_length, bytes_read_to_buffer);
                lv_memcpy((char *)buf + buffer_remaining_length, buffer, data_chunk_remaining);
            }
            *br = LV_MIN(buffer_remaining_length + bytes_read_to_buffer, btr);
        }
    }
    else {
        file_p->drv->seek_cb(file_p->drv, file_p->file_d, file_p->cache->file_position,
                             LV_FS_SEEK_SET);

        /*Data is not in cache buffer*/
        if(btr > buffer_size) {
            /*If bigger data is requested, then do not use cache, instead read it directly*/
            res = file_p->drv->read_cb(file_p->drv, file_p->file_d, (void *)buf, btr, br);
        }
        else {
            /*If small data is requested, then read from FS into cache buffer*/
            if(buffer == NULL) {
                file_p->cache->buffer = lv_malloc(buffer_size);
                LV_ASSERT_MALLOC(file_p->cache->buffer);
                buffer = file_p->cache->buffer;
            }

            uint32_t bytes_read_to_buffer = 0;
            res = file_p->drv->read_cb(file_p->drv, file_p->file_d, (void *)buffer, buffer_size, &bytes_read_to_buffer);
            file_p->cache->start = file_position;
            file_p->cache->end = file_p->cache->start + bytes_read_to_buffer - 1;

            *br = LV_MIN(btr, bytes_read_to_buffer);
            lv_memcpy(buf, buffer, *br);

        }
    }

    if(res == LV_FS_RES_OK) {
        file_p->cache->file_position += *br;
    }

    return res;
}

static lv_fs_res_t lv_fs_write_cached(lv_fs_file_t * file_p, const void * buf, uint32_t btw, uint32_t * bw)
{
    LV_ASSERT(file_p != NULL);
    LV_ASSERT(buf != NULL || btw == 0);
    LV_ASSERT(bw != NULL);
    lv_fs_res_t res = LV_FS_RES_OK;

    /*Need to do FS seek before writing data to FS*/
    res = file_p->drv->seek_cb(file_p->drv, file_p->file_d, file_p->cache->file_position, LV_FS_SEEK_SET);
    if(res != LV_FS_RES_OK) return res;

    res = file_p->drv->write_cb(file_p->drv, file_p->file_d, buf, btw, bw);
    if(res != LV_FS_RES_OK) return res;

    if(file_p->cache->end >= file_p->cache->start) {
        uint32_t start_position = file_p->cache->file_position;
        uint32_t end_position = file_p->cache->file_position + *bw - 1;
        char * cache_buffer = file_p->cache->buffer;
        const char * write_buffer = buf;

        if(start_position <= file_p->cache->start && end_position >= file_p->cache->end) {
            lv_memcpy(cache_buffer,
                      write_buffer + (file_p->cache->start - start_position),
                      file_p->cache->end + 1 - file_p->cache->start);
        }
        else if(start_position >= file_p->cache->start && end_position <= file_p->cache->end) {
            lv_memcpy(cache_buffer + (start_position - file_p->cache->start),
                      write_buffer,
                      end_position + 1 - start_position);
        }
        else if(end_position >= file_p->cache->start && end_position <= file_p->cache->end) {
            lv_memcpy(cache_buffer,
                      write_buffer + (file_p->cache->start - start_position),
                      end_position + 1 - file_p->cache->start);
        }
        else if(start_position >= file_p->cache->start && start_position <= file_p->cache->end) {
            lv_memcpy(cache_buffer + (start_position - file_p->cache->start),
                      write_buffer,
                      file_p->cache->end + 1 - start_position);
        }
    }

    file_p->cache->file_position += *bw;

    return res;
}

static lv_fs_res_t lv_fs_seek_cached(lv_fs_file_t * file_p, uint32_t pos, lv_fs_whence_t whence)
{
    LV_ASSERT(file_p != NULL);
    lv_fs_res_t res = LV_FS_RES_OK;
    switch(whence) {
        case LV_FS_SEEK_SET: {
                file_p->cache->file_position = pos;
                break;
            }
        case LV_FS_SEEK_CUR: {
                file_p->cache->file_position += pos;
                break;
            }
        case LV_FS_SEEK_END: {
                /*Because we don't know the file size, we do a little trick: do a FS seek, then get the new file position from FS*/
                res = file_p->drv->seek_cb(file_p->drv, file_p->file_d, pos, whence);
                if(res == LV_FS_RES_OK) {
                    uint32_t tmp_position;
                    res = file_p->drv->tell_cb(file_p->drv, file_p->file_d, &tmp_position);

                    if(res == LV_FS_RES_OK) {
                        file_p->cache->file_position = tmp_position;
                    }
                }
                break;
            }
    }

    return res;
}

static lv_fs_res_t fs_open(lv_fs_file_t * file_p, const char * path, lv_fs_mode_t mode)
{
    LV_ASSERT(file_p != NULL);
    LV_ASSERT(path != NULL);
    resolved_path_t resolved_path = lv_fs_resolve_path(path);
    lv_fs_drv_t * drv = lv_fs_get_drv(resolved_path.driver_letter);

    lv_memzero(file_p, sizeof(*file_p));

    if(drv == NULL) {
        return LV_FS_RES_NOT_EX;
    }

    if(drv->ready_cb) {
        if(drv->ready_cb(drv) == false) {
            return LV_FS_RES_HW_ERR;
        }
    }

    if(drv->open_cb == NULL) {
        return LV_FS_RES_NOT_IMP;
    }

    LV_PROFILER_FS_BEGIN;

    void * file_d = drv->open_cb(drv, resolved_path.real_path, mode);
    if(file_d == NULL || file_d == (void *)(-1)) {
        LV_PROFILER_FS_END;
        return LV_FS_RES_UNKNOWN;
    }

    file_p->drv = drv;

    /* For memory-mapped files we set the file handle to our file descriptor so that we can access the cache from the file operations */
    if(drv->cache_size == LV_FS_CACHE_FROM_BUFFER) {
        file_p->file_d = file_p;
    }
    else {
        file_p->file_d = file_d;
    }

    if(drv->cache_size) {
        file_p->cache = lv_malloc_zeroed(sizeof(lv_fs_file_cache_t));
        LV_ASSERT_MALLOC(file_p->cache);

        /* If this is a memory-mapped file, then set "cache" to the memory buffer */
        if(drv->cache_size == LV_FS_CACHE_FROM_BUFFER) {
            lv_fs_path_ex_t * path_ex = (lv_fs_path_ex_t *)path;
            lv_result_t res = lv_fs_get_buffer_from_path(path_ex, &file_p->cache->buffer, &file_p->cache->end);
            if(res == LV_RESULT_INVALID) {
                lv_fs_close(file_p);
                LV_PROFILER_FS_END;
                return LV_FS_RES_UNKNOWN;
            }
            file_p->cache->start = 0;
            file_p->cache->file_position = 0;
        }
        /*Set an invalid range by default*/
        else {
            file_p->cache->start = UINT32_MAX;
            file_p->cache->end = UINT32_MAX - 1;
        }
    }

    LV_PROFILER_FS_END;
    return LV_FS_RES_OK;
}

static lv_fs_res_t fs_dir_open(lv_fs_dir_t * rddir_p, const char * path)
{
    LV_ASSERT(rddir_p != NULL);
    LV_ASSERT(path != NULL);
    resolved_path_t resolved_path = lv_fs_resolve_path(path);
    lv_fs_drv_t * drv = lv_fs_get_drv(resolved_path.driver_letter);

    if(drv == NULL) {
        return LV_FS_RES_NOT_EX;
    }

    if(drv->ready_cb) {
        if(drv->ready_cb(drv) == false) {
            return LV_FS_RES_HW_ERR;
        }
    }

    if(drv->dir_open_cb == NULL) {
        return LV_FS_RES_NOT_IMP;
    }

    LV_PROFILER_FS_BEGIN;

    void * dir_d = drv->dir_open_cb(drv, resolved_path.real_path);

    if(dir_d == NULL || dir_d == (void *)(-1)) {
        LV_PROFILER_FS_END;
        return LV_FS_RES_UNKNOWN;
    }

    rddir_p->drv = drv;
    rddir_p->dir_d = dir_d;

    LV_PROFILER_FS_END;
    return LV_FS_RES_OK;
}

#if LV_USE_LOG
static const char * error_to_string(lv_fs_res_t res)
{
    switch(res) {
        case LV_FS_RES_OK:
            return "OK";
        case LV_FS_RES_HW_ERR:
            return "hardware error";
        case LV_FS_RES_FS_ERR:
            return "file system error";
        case LV_FS_RES_NOT_EX:
            return "doesn't exist";
        case LV_FS_RES_FULL:
            return "disk full";
        case LV_FS_RES_LOCKED:
            return "already opened";
        case LV_FS_RES_DENIED:
            return "access denied";
        case LV_FS_RES_BUSY:
            return "busy";
        case LV_FS_RES_TOUT:
            return "timeout";
        case LV_FS_RES_NOT_IMP:
            return "not implemented";
        case LV_FS_RES_OUT_OF_MEM:
            return "out of memory";
        case LV_FS_RES_INV_PARAM:
            return "invalid parameter";
        case LV_FS_RES_DRIVE_LETTER_ALREADY_USED:
            return "drive letter already used";
        case LV_FS_RES_UNKNOWN:
            break;
    }
    return "unknown error";
}
#endif
