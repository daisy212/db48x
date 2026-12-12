// ****************************************************************************
//  dbx_api_sim.cc                                                DB48X project
// ****************************************************************************
//
//   File Description:
//
//     Simulator side of the dbx_api.h functions used by dbx_fonts.cc
//     (DBX_FONTS builds). The name "\fonts\FogNN.dbf" is taken relative
//     to the simulator's current directory, with '/' separators.
//
// ****************************************************************************

#include "dbx_api.h"

#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include <strings.h>


int dbx_fopen(const char *name, const char *mode, dbx_file_t *f)
// ----------------------------------------------------------------------------
//   Open a file, '\' separators and leading separator removed ; 0 = ok
// ----------------------------------------------------------------------------
{
    char path[256];
    size_t i = 0;
    while (*name == '\\' || *name == '/')
        name++;
    for (; *name && i < sizeof(path) - 1; name++)
        path[i++] = *name == '\\' ? '/' : *name;
    path[i] = 0;
    char m[4] = { mode[0], 'b', 0, 0 };
    *f = fopen(path, m);
    return *f ? 0 : -1;
}


int dbx_fclose(dbx_file_t f)
// ----------------------------------------------------------------------------
//   Close a file
// ----------------------------------------------------------------------------
{
    return fclose((FILE *) f);
}


uint32_t dbx_fread(void *buf, uint32_t size, uint32_t n, dbx_file_t f)
// ----------------------------------------------------------------------------
//   Read n items of size bytes, returns the number of items read
// ----------------------------------------------------------------------------
{
    return uint32_t(fread(buf, size, n, (FILE *) f));
}


void RTT_vprintf_cr_time(const char *format, ...)
// ----------------------------------------------------------------------------
//   RTT log of the firmware : standard error, with the time in ms
// ----------------------------------------------------------------------------
{
    va_list va;
    va_start(va, format);
    fprintf(stderr, "[%8u] ", (unsigned) sys_current_ms());
    vfprintf(stderr, format, va);
    fputc('\n', stderr);
    va_end(va);
}


#if DBX_FILES
// ============================================================================
//
//   Directories for the State and File menus (dbx_files.cc)
//
// ============================================================================

#include <dirent.h>
#include <sys/stat.h>
#include <sys/statvfs.h>
#include <unistd.h>


static const char *sim_path(char *out, size_t size, const char *path)
// ----------------------------------------------------------------------------
//   Path relative to the current directory, '/' separators
// ----------------------------------------------------------------------------
{
    size_t i = 0;
    while (*path == '\\' || *path == '/')
        path++;
    for (; *path && i < size - 1; path++)
        out[i++] = *path == '\\' ? '/' : *path;
    out[i] = 0;
    return i ? out : ".";
}


static bool has_ext(const char *name, const char *ext)
// ----------------------------------------------------------------------------
//   Case-insensitive extension check (no extension: any file)
// ----------------------------------------------------------------------------
{
    if (!ext || !*ext)
        return true;
    size_t n = strlen(name), e = strlen(ext);
    return n > e && strcasecmp(name + n - e, ext) == 0;
}


int dbx_dir_entries(const char *dir, dbx_dir_entry_fn fn, void *ctx)
// ----------------------------------------------------------------------------
//   Files and directories of dir, -1 if it cannot be read
// ----------------------------------------------------------------------------
{
    char path[256];
    const char *d = sim_path(path, sizeof(path), dir);
    DIR *dp = opendir(d);
    if (!dp)
        return -1;
    int count = 0;
    while (struct dirent *ent = readdir(dp))
    {
        if (ent->d_name[0] == '.')
            continue;
        char full[512];
        snprintf(full, sizeof(full), "%s/%s", d, ent->d_name);
        struct stat st;
        if (stat(full, &st) != 0)
            continue;
        count++;
        if (fn(ent->d_name, uint32_t(st.st_size), S_ISDIR(st.st_mode), ctx))
            break;
    }
    closedir(dp);
    return count;
}


struct dir_list_ctx
// ----------------------------------------------------------------------------
//   dbx_dir_list on top of dbx_dir_entries
// ----------------------------------------------------------------------------
{
    const char *ext;
    dbx_dir_fn  fn;
    void       *ctx;
};


static int dir_list_entry(const char *name, uint32_t size, int is_dir, void *ctx)
// ----------------------------------------------------------------------------
//   Keep the files with the extension
// ----------------------------------------------------------------------------
{
    dir_list_ctx *l = (dir_list_ctx *) ctx;
    if (is_dir || !has_ext(name, l->ext))
        return 0;
    return l->fn(name, size, l->ctx);
}


int dbx_dir_list(const char *dir, const char *ext, dbx_dir_fn fn, void *ctx)
// ----------------------------------------------------------------------------
//   Files of dir with extension ext
// ----------------------------------------------------------------------------
{
    dir_list_ctx l = { ext, fn, ctx };
    return dbx_dir_entries(dir, dir_list_entry, &l);
}


int dbx_mkdir(const char *dir)
// ----------------------------------------------------------------------------
//   Create a directory
// ----------------------------------------------------------------------------
{
    char path[256];
    return mkdir(sim_path(path, sizeof(path), dir), 0755) == 0 ? 0 : -1;
}


int dbx_rmdir(const char *dir)
// ----------------------------------------------------------------------------
//   Remove an empty directory
// ----------------------------------------------------------------------------
{
    char path[256];
    return rmdir(sim_path(path, sizeof(path), dir)) == 0 ? 0 : -1;
}


int dbx_is_dir(const char *p)
// ----------------------------------------------------------------------------
//   1 if p is an existing directory
// ----------------------------------------------------------------------------
{
    char path[256];
    struct stat st;
    return stat(sim_path(path, sizeof(path), p), &st) == 0 && S_ISDIR(st.st_mode);
}


uint32_t dbx_disk_free_kb(void)
// ----------------------------------------------------------------------------
//   Free space of the file system of the current directory
// ----------------------------------------------------------------------------
{
    struct statvfs vfs;
    if (statvfs(".", &vfs) != 0)
        return 0;
    return uint32_t((unsigned long long) vfs.f_bavail * vfs.f_frsize / 1024);
}


uint32_t dbx_disk_size_kb(void)
// ----------------------------------------------------------------------------
//   Size of the file system of the current directory
// ----------------------------------------------------------------------------
{
    struct statvfs vfs;
    if (statvfs(".", &vfs) != 0)
        return 0;
    return uint32_t((unsigned long long) vfs.f_blocks * vfs.f_frsize / 1024);
}
#endif // DBX_FILES
