// ****************************************************************************
//  cg_files.cc                                       DBxxxx partie 1, fx-CG50
// ****************************************************************************
//
//   File Description:
//
//     dbx_api.h section 8: files of the storage memory (fls0), through the
//     OS file system (BFile, cg_fs.c: each call switches to the OS).
//
//     Files read often (config/*.csv, help file and index...) are kept in RAM:
//     a read-only open of a cached file reads no storage at all. The cache
//     is dropped for a file written, removed or renamed, and entirely when
//     the OS ran (files may have changed over USB). Pool: 12 KB static, or
//     the fx-CG50 extra RAM (cg_files_cache_setup), least recently used out.
//
// ****************************************************************************

#include "dbx_api.h"
#include "cg_platform.h"
#include "cg_fs.h"
extern "C" {
#include "ff_ifc.h"
}

#include <stdlib.h>
#include <string.h>
#include <ctype.h>


enum
{
    CACHE_FILES    = 16,                // Read-only files kept in RAM
    CACHE_SMALL    = 4096,              // Largest file of the static pool
    CACHE_STATIC   = 12 * 1024,         // Static pool, without extra RAM
    PATH_MAX_LEN   = 128,
    WRITE_BUF      = 4096,              // Writes gathered: one OS call each
};

struct cache_entry
{
    char     path[PATH_MAX_LEN];        // Empty: dropped (data kept while open)
    uint32_t offset;                    // In the pool
    uint32_t size;
    uint32_t used;                      // LRU stamp
    uint32_t opens;                     // Open files reading it: not moved
};

static uint8_t     cache_static[CACHE_STATIC];
static uint8_t    *cache_pool     = cache_static;
static uint32_t    cache_size     = CACHE_STATIC;
static uint32_t    cache_file_max = CACHE_SMALL;
static cache_entry cache[CACHE_FILES];
static uint32_t    cache_stamp;

struct cg_file
{
    int      fd;                        // cg_fs descriptor, -1 if in the cache
    int      slot;                      // Cache slot when fd < 0
    bool     writing;
    uint32_t pos;
    uint32_t size;
    uint8_t *wbuf;                      // Write buffer (writing only)
    uint32_t wstart;                    // File offset of wbuf[0]
    uint32_t wlen;                      // Bytes in wbuf
};


static int write_flush(cg_file *cf)
// ----------------------------------------------------------------------------
//   Write the buffered bytes, 0 = ok
// ----------------------------------------------------------------------------
//   Partie 2 writes the state one object (often one byte) at a time: each
//   storage write is a switch to the OS, so the writes are gathered here.
{
    if (!cf->wlen)
        return 0;
    int put = cg_fs_pwrite(cf->fd, cf->wstart, cf->wbuf, cf->wlen);
    bool ok = put == int(cf->wlen);
    cf->wlen = 0;
    return ok ? 0 : -1;
}


static void norm_path(const char *src, char *dst)
// ----------------------------------------------------------------------------
//   '\\' -> '/', at most PATH_MAX_LEN - 1 characters
// ----------------------------------------------------------------------------
{
    unsigned i = 0;
    for (; src[i] && i < PATH_MAX_LEN - 1; i++)
        dst[i] = src[i] == '\\' ? '/' : src[i];
    dst[i] = 0;
}


void cg_files_cache_setup(uint8_t *pool, uint32_t size)
// ----------------------------------------------------------------------------
//   Pool of the cache: extra RAM if given (cg_mem_init), any file up to size
// ----------------------------------------------------------------------------
{
    cg_files_cache_clear();
    if (pool && size > CACHE_STATIC)
    {
        cache_pool     = pool;
        cache_size     = size;
        cache_file_max = size;
    }
}


static bool cache_busy(const cache_entry &e)
// Entry holding data: cached, or dropped but still read by an open file
{
    return e.path[0] || e.opens;
}


void cg_files_cache_clear(void)
// ----------------------------------------------------------------------------
//   Forget all cached files (data of open files kept until their close)
// ----------------------------------------------------------------------------
{
    for (auto &e : cache)
        e.path[0] = 0;
}


static void cache_drop(const char *path)
// A file changed: forget it
{
    for (auto &e : cache)
        if (e.path[0] && !strcmp(e.path, path))
            e.path[0] = 0;
}


static int cache_find(const char *path)
// Slot of a cached file, -1 if not cached
{
    for (int i = 0; i < CACHE_FILES; i++)
        if (cache[i].path[0] && !strcmp(cache[i].path, path))
        {
            cache[i].used = ++cache_stamp;
            return i;
        }
    return -1;
}


static uint32_t cache_compact(void)
// ----------------------------------------------------------------------------
//   Entries packed from the start of the pool, returns the first free byte
// ----------------------------------------------------------------------------
//   Open entries are moved too: readers always use cache[slot].offset.
{
    uint32_t top = 0;
    for (;;)
    {
        // Lowest entry above top, moved down to top
        int low = -1;
        for (int i = 0; i < CACHE_FILES; i++)
            if (cache_busy(cache[i]) && cache[i].offset >= top &&
                (low < 0 || cache[i].offset < cache[low].offset))
                low = i;
        if (low < 0)
            return top;
        cache_entry &e = cache[low];
        if (e.offset != top)
            memmove(cache_pool + top, cache_pool + e.offset, e.size);
        e.offset = top;
        top += e.size;
    }
}


static int cache_add(const char *path, int fd, uint32_t size)
// ----------------------------------------------------------------------------
//   Read a file into the pool, -1 if it cannot be cached
// ----------------------------------------------------------------------------
//   Pool allocation: after the highest entry; if no room, the least recently
//   used entries not open are dropped and the pool packed, until it fits.
{
    if (size > cache_file_max || strlen(path) >= PATH_MAX_LEN)
        return -1;
    for (;;)
    {
        uint32_t top  = 0;
        int      slot = -1;
        for (int i = 0; i < CACHE_FILES; i++)
        {
            if (cache_busy(cache[i]))
            {
                if (cache[i].offset + cache[i].size > top)
                    top = cache[i].offset + cache[i].size;
            }
            else if (slot < 0)
            {
                slot = i;
            }
        }
        if (slot >= 0 && top + size > cache_size)
        {
            uint32_t packed = cache_compact();
            if (packed + size <= cache_size)
                top = packed;
        }
        if (slot >= 0 && top + size <= cache_size)
        {
            // Read by 64 KB blocks: no single huge OS read
            for (uint32_t done = 0; done < size; )
            {
                uint32_t len = size - done > 65536u ? 65536u : size - done;
                if (cg_fs_pread(fd, done, cache_pool + top + done, len) != int(len))
                    return -1;
                done += len;
            }
            cache_entry &e = cache[slot];
            strcpy(e.path, path);
            e.offset = top;
            e.size   = size;
            e.used   = ++cache_stamp;
            e.opens  = 0;
            return slot;
        }

        // No room or no slot: drop the least recently used entry not open
        int lru = -1;
        for (int i = 0; i < CACHE_FILES; i++)
            if (cache[i].path[0] && !cache[i].opens &&
                (lru < 0 || cache[i].used < cache[lru].used))
                lru = i;
        if (lru < 0)
            return -1;                  // Only open entries left
        cache[lru].path[0] = 0;
    }
}


int dbx_fopen(const char *name, const char *mode, dbx_file_t *f)
// ----------------------------------------------------------------------------
//   "r" read, "w" / "w+" create or truncate, "a" append; 0 = ok
// ----------------------------------------------------------------------------
{
    char path[PATH_MAX_LEN];
    norm_path(name, path);
    *f = nullptr;
    bool reading = mode[0] == 'r' && !strchr(mode, '+');
    bool append  = mode[0] == 'a';

    cg_file *cf = (cg_file *) malloc(sizeof(cg_file));
    if (!cf)
        return -1;
    cf->fd      = -1;
    cf->slot    = -1;
    cf->writing = !reading;
    cf->pos     = 0;
    cf->size    = 0;
    cf->wbuf    = nullptr;
    cf->wstart  = 0;
    cf->wlen    = 0;

    if (reading)
    {
        int slot = cache_find(path);
        if (slot < 0)
        {
            unsigned size = 0;
            int fd = cg_fs_open(path, CG_FS_READ, &size);
            if (fd < 0)
            {
                free(cf);
                return -2;
            }
            slot = cache_add(path, fd, size);
            if (slot >= 0)
            {
                cg_fs_close(fd);
            }
            else
            {
                cf->fd   = fd;
                cf->size = size;
            }
        }
        if (slot >= 0)
        {
            cf->slot = slot;
            cf->size = cache[slot].size;
            cache[slot].opens++;
        }
    }
    else
    {
        cache_drop(path);
        unsigned size = 0;
        int fd = cg_fs_open(path, append ? CG_FS_APPEND : CG_FS_WRITE, &size);
        if (fd < 0)
        {
            free(cf);
            return -2;
        }
        cf->fd   = fd;
        cf->size = size;
        cf->pos  = append ? size : 0;
        cf->wbuf = (uint8_t *) malloc(WRITE_BUF);   // nullptr: unbuffered
    }
    *f = cf;
    return 0;
}


int dbx_fclose(dbx_file_t f)
// ----------------------------------------------------------------------------
//   Close, 0 = ok
// ----------------------------------------------------------------------------
{
    cg_file *cf = (cg_file *) f;
    if (!cf)
        return -1;
    int w = cf->wbuf ? write_flush(cf) : 0;
    int r = cf->fd >= 0 ? cg_fs_close(cf->fd) : 0;
    if (cf->fd < 0 && cf->slot >= 0 && cache[cf->slot].opens)
        cache[cf->slot].opens--;
    free(cf->wbuf);
    free(cf);
    return r < 0 || w < 0 ? -1 : 0;
}


uint32_t dbx_fread(void *buf, uint32_t size, uint32_t n, dbx_file_t f)
// ----------------------------------------------------------------------------
//   Read n items of size bytes, returns the number of items read
// ----------------------------------------------------------------------------
{
    cg_file *cf = (cg_file *) f;
    if (!cf || cf->writing || !size)
        return 0;
    uint32_t want = size * n;
    if (cf->pos >= cf->size)
        return 0;
    if (want > cf->size - cf->pos)
        want = cf->size - cf->pos;
    if (cf->fd < 0)
    {
        cache_entry &e = cache[cf->slot];
        memcpy(buf, cache_pool + e.offset + cf->pos, want);
    }
    else
    {
        int got = cg_fs_pread(cf->fd, cf->pos, buf, want);
        if (got < 0)
            return 0;
        want = uint32_t(got);
    }
    cf->pos += want;
    return want / size;
}


uint32_t dbx_fwrite(const void *buf, uint32_t size, uint32_t n, dbx_file_t f)
// ----------------------------------------------------------------------------
//   Write n items of size bytes, returns the number of items written
// ----------------------------------------------------------------------------
{
    cg_file *cf = (cg_file *) f;
    if (!cf || !cf->writing || cf->fd < 0 || !size)
        return 0;
    uint32_t len = size * n;
    if (cf->wbuf)
    {
        // Not following the buffered bytes, or no room: write them first
        if (cf->wlen && (cf->pos != cf->wstart + cf->wlen ||
                         cf->wlen + len > WRITE_BUF))
            if (write_flush(cf) < 0)
                return 0;
        if (len < WRITE_BUF)
        {
            if (!cf->wlen)
                cf->wstart = cf->pos;
            memcpy(cf->wbuf + cf->wlen, buf, len);
            cf->wlen += len;
            cf->pos  += len;
            if (cf->pos > cf->size)
                cf->size = cf->pos;
            return n;
        }
    }
    int put = cg_fs_pwrite(cf->fd, cf->pos, buf, len);
    if (put < 0)
        return 0;
    cf->pos += uint32_t(put);
    if (cf->pos > cf->size)
        cf->size = cf->pos;
    return uint32_t(put) / size;
}


int dbx_fseek(dbx_file_t f, int32_t offset, int whence)
// ----------------------------------------------------------------------------
//   Move the position, 0 = ok
// ----------------------------------------------------------------------------
{
    cg_file *cf = (cg_file *) f;
    if (!cf)
        return -1;
    int32_t base = whence == DBX_SEEK_CUR ? int32_t(cf->pos)
                 : whence == DBX_SEEK_END ? int32_t(cf->size)
                 : 0;
    int32_t pos = base + offset;
    if (pos < 0)
        return -1;
    cf->pos = uint32_t(pos);
    return 0;
}


int32_t dbx_ftell(dbx_file_t f)
// ----------------------------------------------------------------------------
//   Current position
// ----------------------------------------------------------------------------
{
    cg_file *cf = (cg_file *) f;
    return cf ? int32_t(cf->pos) : -1;
}


int dbx_fremove(const char *name)
// ----------------------------------------------------------------------------
//   Remove a file, 0 = ok
// ----------------------------------------------------------------------------
{
    char path[PATH_MAX_LEN];
    norm_path(name, path);
    cache_drop(path);
    return cg_fs_unlink(path) < 0 ? -1 : DBX_FERR_OK;
}


const char *dbx_ferror_text(int err)
// ----------------------------------------------------------------------------
//   Text of an error of dbx_fopen
// ----------------------------------------------------------------------------
{
    switch (err)
    {
    case DBX_FERR_OK:           return "Ok";
    case DBX_FERR_FILE_IS_OPEN: return "File is open";
    case -2:                    return "File not found";
    default:                    return "File error";
    }
}


// ============================================================================
//
//   Directories
//
// ============================================================================

static int ext_match(const char *name, const char *ext)
// Extension, case ignored (ext with its dot)
{
    if (!ext)
        return 1;
    size_t ln = strlen(name), le = strlen(ext);
    if (ln < le)
        return 0;
    for (size_t i = 0; i < le; i++)
        if (tolower((unsigned char) name[ln - le + i]) != tolower((unsigned char) ext[i]))
            return 0;
    return 1;
}


enum { LIST_MAX = 96 };


int dbx_dir_list(const char *dir, const char *ext, dbx_dir_fn fn, void *ctx)
// ----------------------------------------------------------------------------
//   Files of a directory (not the directories), filtered by extension
// ----------------------------------------------------------------------------
{
    char path[PATH_MAX_LEN];
    norm_path(dir, path);
    cg_fs_entry *list = (cg_fs_entry *) malloc(LIST_MAX * sizeof(cg_fs_entry));
    if (!list)
        return -1;
    int n = cg_fs_list(path, nullptr, list, LIST_MAX);
    int count = 0;
    for (int i = 0; i < n; i++)
    {
        if (list[i].is_dir || !ext_match(list[i].name, ext))
            continue;
        count++;
        if (fn(list[i].name, list[i].size, ctx))
            break;
    }
    free(list);
    return n < 0 ? -1 : count;
}


int dbx_dir_entries(const char *dir, dbx_dir_entry_fn fn, void *ctx)
// ----------------------------------------------------------------------------
//   Files and directories of a directory ("." and ".." excluded)
// ----------------------------------------------------------------------------
{
    char path[PATH_MAX_LEN];
    norm_path(dir, path);
    cg_fs_entry *list = (cg_fs_entry *) malloc(LIST_MAX * sizeof(cg_fs_entry));
    if (!list)
        return -1;
    int n = cg_fs_list(path, nullptr, list, LIST_MAX);
    int count = 0;
    for (int i = 0; i < n; i++)
    {
        if (!strcmp(list[i].name, ".") || !strcmp(list[i].name, ".."))
            continue;
        count++;
        if (fn(list[i].name, list[i].size, list[i].is_dir, ctx))
            break;
    }
    free(list);
    return n < 0 ? -1 : count;
}


int dbx_mkdir(const char *dir)
// One level, parent existing; 0 = ok
{
    char path[PATH_MAX_LEN];
    norm_path(dir, path);
    return cg_fs_mkdir(path) < 0 ? -1 : 0;
}


int dbx_rmdir(const char *dir)
// Empty directory only; 0 = ok
{
    char path[PATH_MAX_LEN];
    norm_path(dir, path);
    cg_files_cache_clear();
    return cg_fs_rmdir(path) < 0 ? -1 : 0;
}


int dbx_is_dir(const char *p)
// 1 if p is an existing directory
{
    char path[PATH_MAX_LEN];
    norm_path(p, path);
    return cg_fs_size(path) == -2;
}


uint32_t dbx_disk_free_kb(void)     { return 0; }   // not known yet
uint32_t dbx_disk_size_kb(void)     { return 0; }
int      dbx_disk_format(void)      { return -1; }  // the OS formats
int      Check_Disk(void)           { return 1; }   // storage memory present

int dbx_flash_id(uint8_t id[3], uint32_t *p_mbit)
// No NOR flash of DB48x on this board
{
    id[0] = id[1] = id[2] = 0;
    if (p_mbit)
        *p_mbit = 0;
    return -1;
}

const char *dbx_flash_name(void)    { return nullptr; }


FRESULT f_lseek(FIL *fp, FSIZE_t ofs)
// ----------------------------------------------------------------------------
//   FatFS seek of file.h fseek(): no FatFS on this board
// ----------------------------------------------------------------------------
{
    return FR_INT_ERR;
}
