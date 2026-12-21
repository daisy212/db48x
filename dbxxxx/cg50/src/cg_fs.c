// ****************************************************************************
//  cg_fs.c                                                     DB48X on CG50
// ****************************************************************************
//
//   File Description:
//
//     Storage memory access through the gint Unix API (open, read, opendir,
//     ...) on the Fugue filesystem. BFile only works in the OS world, so each
//     operation below is a small function run by gint_world_switch(), with
//     its arguments in a structure. Reads and writes are positioned (offset
//     given), so one world switch does both the seek and the transfer.
//
// ****************************************************************************

#include "cg_fs.h"

#include <dirent.h>
#include <fcntl.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#include <stdio.h>

#ifdef CG_FS_HOST_ROOT
#  define FS_ROOT       CG_FS_HOST_ROOT "/"
#else
#  include <gint/gint.h>
#  include <gint/dma.h>
#  define FS_ROOT       "/"
#endif


typedef int (*os_fn)(void *);

unsigned cg_fs_switches = 0;            // World switches done (statistics)

static int run_os(os_fn fn, void *arg)
// ----------------------------------------------------------------------------
//   Run a filesystem operation where BFile works
// ----------------------------------------------------------------------------
{
    cg_fs_switches++;
#ifdef CG_FS_HOST_ROOT
    return fn(arg);
#else
    dma_transfer_wait(0);           // No display transfer across the switch
    return gint_world_switch(GINT_CALL(fn, arg));
#endif
}


static const char *full_path(char *out, size_t max, const char *path)
// ----------------------------------------------------------------------------
//   Absolute storage memory path: '\' becomes '/', root prefix added
// ----------------------------------------------------------------------------
{
    size_t n = strlen(FS_ROOT);
    if (n >= max)
        return NULL;
    memcpy(out, FS_ROOT, n);
    while (*path == '/' || *path == '\\')
        path++;
    while (*path && n + 1 < max)
    {
        char c = *path++;
        out[n++] = c == '\\' ? '/' : c;
    }
    if (*path)
        return NULL;
    while (n > 1 && out[n-1] == '/')
        n--;
    out[n] = 0;
    return out;
}



// ============================================================================
//
//   Files
//
// ============================================================================

typedef struct
{
    const char *path;
    int         mode;
    unsigned   *size;
} open_args;

static void make_parents(const char *path)
// ----------------------------------------------------------------------------
//   Create the missing directories of a file path
// ----------------------------------------------------------------------------
{
    char dir[256];
    size_t n = strlen(path);
    if (n >= sizeof(dir))
        return;
    memcpy(dir, path, n + 1);
    for (char *p = dir + 1; *p; p++)
    {
        if (*p != '/')
            continue;
        *p = 0;
        struct stat st;
        if (stat(dir, &st) < 0)
            mkdir(dir, 0755);
        *p = '/';
    }
}


static int open_mode(const char *path, int mode)
// ----------------------------------------------------------------------------
//   open() for one of the cg_fs modes
// ----------------------------------------------------------------------------
{
    if (mode == CG_FS_READ)
        return open(path, O_RDONLY);
    if (mode == CG_FS_WRITE)
        return open(path, O_WRONLY | O_CREAT | O_TRUNC, 0644);
    return open(path, O_WRONLY | O_CREAT, 0644);
}


static int os_open(void *data)
// ----------------------------------------------------------------------------
//   Open a file, return its size; writing creates missing directories
// ----------------------------------------------------------------------------
{
    open_args *a = data;
    int fd = open_mode(a->path, a->mode);
    if (fd < 0 && a->mode != CG_FS_READ)
    {
        make_parents(a->path);
        fd = open_mode(a->path, a->mode);
    }
    if (fd < 0)
        return -1;
    off_t end = lseek(fd, 0, SEEK_END);
    if (end < 0)
        end = 0;
    if (a->size)
        *a->size = (unsigned) end;
    if (a->mode != CG_FS_APPEND)
        lseek(fd, 0, SEEK_SET);
    return fd;
}


int cg_fs_open(const char *path, int mode, unsigned *size)
// ----------------------------------------------------------------------------
//   Open a file in the storage memory
// ----------------------------------------------------------------------------
{
#if defined(CG_FS_HOST_ROOT) && defined(CG_FS_TRACE)
    fprintf(stderr, "open %s\n", path);
#endif
    char full[256];
    open_args a = { full_path(full, sizeof(full), path), mode, size };
    if (size)
        *size = 0;
    if (!a.path)
        return -1;
    return run_os(os_open, &a);
}


typedef struct
{
    int         fd;
    unsigned    offset;
    void       *buf;
    unsigned    len;
} io_args;

static int os_pread(void *data)
// ----------------------------------------------------------------------------
//   Seek and read
// ----------------------------------------------------------------------------
{
    io_args *a = data;
    if (lseek(a->fd, a->offset, SEEK_SET) < 0)
        return -1;
    unsigned done = 0;
    while (done < a->len)
    {
        ssize_t n = read(a->fd, (char *) a->buf + done, a->len - done);
        if (n < 0)
            return done ? (int) done : -1;
        if (n == 0)
            break;
        done += n;
    }
    return done;
}


int cg_fs_pread(int fd, unsigned offset, void *buf, unsigned len)
// ----------------------------------------------------------------------------
//   Read len bytes at offset, return the count read
// ----------------------------------------------------------------------------
{
    io_args a = { fd, offset, buf, len };
    return run_os(os_pread, &a);
}


static int os_pwrite(void *data)
// ----------------------------------------------------------------------------
//   Seek and write
// ----------------------------------------------------------------------------
{
    io_args *a = data;
    if (lseek(a->fd, a->offset, SEEK_SET) < 0)
        return -1;
    unsigned done = 0;
    while (done < a->len)
    {
        ssize_t n = write(a->fd, (const char *) a->buf + done, a->len - done);
        if (n <= 0)
            return done ? (int) done : -1;
        done += n;
    }
    return done;
}


int cg_fs_pwrite(int fd, unsigned offset, const void *buf, unsigned len)
// ----------------------------------------------------------------------------
//   Write len bytes at offset, return the count written
// ----------------------------------------------------------------------------
{
    io_args a = { fd, offset, (void *) buf, len };
    return run_os(os_pwrite, &a);
}


static int os_close(void *data)
// ----------------------------------------------------------------------------
//   Close a file descriptor
// ----------------------------------------------------------------------------
{
    return close(*(int *) data);
}


int cg_fs_close(int fd)
// ----------------------------------------------------------------------------
//   Close a file
// ----------------------------------------------------------------------------
{
    return run_os(os_close, &fd);
}



// ============================================================================
//
//   Names
//
// ============================================================================

static int os_size(void *data)
// ----------------------------------------------------------------------------
//   Size of a file, -1 if missing, -2 if a directory
// ----------------------------------------------------------------------------
{
    struct stat st;
    if (stat((const char *) data, &st) < 0)
        return -1;
    if (S_ISDIR(st.st_mode))
        return -2;
    return (int) st.st_size;
}


int cg_fs_size(const char *path)
// ----------------------------------------------------------------------------
//   Check if a file exists and return its size
// ----------------------------------------------------------------------------
{
    char full[256];
    if (!full_path(full, sizeof(full), path))
        return -1;
    return run_os(os_size, full);
}


static int os_mkdir(void *data)
// ----------------------------------------------------------------------------
//   Create a directory, fine if it is already there
// ----------------------------------------------------------------------------
{
    const char *path = data;
    struct stat st;
    if (stat(path, &st) == 0)
        return S_ISDIR(st.st_mode) ? 0 : -1;
    return mkdir(path, 0755);
}


int cg_fs_mkdir(const char *path)
// ----------------------------------------------------------------------------
//   Make sure a directory exists
// ----------------------------------------------------------------------------
{
    char full[256];
    if (!full_path(full, sizeof(full), path))
        return -1;
    return run_os(os_mkdir, full);
}


static int os_rmdir(void *data)
// ----------------------------------------------------------------------------
//   Remove an empty directory
// ----------------------------------------------------------------------------
{
    return rmdir((const char *) data);
}


int cg_fs_rmdir(const char *path)
// ----------------------------------------------------------------------------
//   Remove an empty directory
// ----------------------------------------------------------------------------
{
    char full[256];
    if (!full_path(full, sizeof(full), path))
        return -1;
    return run_os(os_rmdir, full);
}


static int os_unlink(void *data)
// ----------------------------------------------------------------------------
//   Delete a file
// ----------------------------------------------------------------------------
{
    return unlink((const char *) data);
}


int cg_fs_unlink(const char *path)
// ----------------------------------------------------------------------------
//   Delete a file
// ----------------------------------------------------------------------------
{
    char full[256];
    if (!full_path(full, sizeof(full), path))
        return -1;
    return run_os(os_unlink, full);
}


typedef struct
{
    const char *from;
    const char *to;
} rename_args;

static int os_rename(void *data)
// ----------------------------------------------------------------------------
//   Rename a file
// ----------------------------------------------------------------------------
{
    rename_args *a = data;
    return rename(a->from, a->to);
}


int cg_fs_rename(const char *from, const char *to)
// ----------------------------------------------------------------------------
//   Rename a file
// ----------------------------------------------------------------------------
{
    char f[256], t[256];
    rename_args a = { full_path(f, sizeof(f), from), full_path(t, sizeof(t), to) };
    if (!a.from || !a.to)
        return -1;
    return run_os(os_rename, &a);
}



// ============================================================================
//
//   Directories
//
// ============================================================================

typedef struct
{
    const char  *dir;
    const char  *ext;
    cg_fs_entry *entries;
    int          max;
} list_args;


static int has_ext(const char *name, const char *ext)
// ----------------------------------------------------------------------------
//   Case-insensitive extension check (empty extension: any file)
// ----------------------------------------------------------------------------
{
    if (!ext || !*ext)
        return 1;
    size_t n = strlen(name), e = strlen(ext);
    if (n <= e)
        return 0;
    for (size_t i = 0; i < e; i++)
    {
        char a = name[n - e + i], b = ext[i];
        if (a >= 'a' && a <= 'z') a -= 32;
        if (b >= 'a' && b <= 'z') b -= 32;
        if (a != b)
            return 0;
    }
    return 1;
}


static int os_list(void *data)
// ----------------------------------------------------------------------------
//   Read a directory: subdirectories, then files with the extension
// ----------------------------------------------------------------------------
{
    list_args *a = data;
    DIR *dp = opendir(a->dir);
    if (!dp)
        return -1;
    int count = 0;
    struct dirent *ent;
    while (count < a->max && (ent = readdir(dp)))
    {
        const char *name = ent->d_name;
        if (name[0] == '.')
            continue;
        int is_dir = ent->d_type == DT_DIR;
        if (!is_dir && !has_ext(name, a->ext))
            continue;
        if (strlen(name) >= sizeof(a->entries[0].name))
            continue;
        cg_fs_entry *e = &a->entries[count++];
        strcpy(e->name, name);
        e->is_dir = is_dir;
        e->size = 0;
        if (!is_dir)
        {
            char path[256];
            if (snprintf(path, sizeof(path), "%s/%s", a->dir, name) <
                (int) sizeof(path))
            {
                struct stat st;
                if (stat(path, &st) == 0)
                    e->size = st.st_size;
            }
        }
    }
    closedir(dp);
    return count;
}


int cg_fs_list(const char *dir, const char *ext, cg_fs_entry *entries, int max)
// ----------------------------------------------------------------------------
//   List a directory (order as stored), return the entry count or -1
// ----------------------------------------------------------------------------
{
    char full[256];
    list_args a = { full_path(full, sizeof(full), dir), ext, entries, max };
    if (!a.dir)
        return -1;
    return run_os(os_list, &a);
}
