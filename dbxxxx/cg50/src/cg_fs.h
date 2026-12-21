#ifndef CG_FS_H
#define CG_FS_H
// ****************************************************************************
//  cg_fs.h                                                     DB48X on CG50
// ****************************************************************************
//
//   File Description:
//
//     Storage memory access (\\fls0\ on the calculator). Every operation
//     runs in the OS world (gint_world_switch), as BFile requires. Paths
//     use '/' or '\', relative paths are taken from the root of the storage
//     memory, so "state/Demo.48S" is \\fls0\state\Demo.48S.
//
//     On a host (test harness), the same functions use POSIX directly under
//     the directory given by CG_FS_HOST_ROOT.
//
// ****************************************************************************

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

enum cg_fs_mode
{
    CG_FS_READ,                 // Existing file, read only
    CG_FS_WRITE,                // Create or truncate, write only
    CG_FS_APPEND,               // Create if needed, write at the end
};

typedef struct cg_fs_entry
{
    char name[40];              // File or directory name (no path)
    unsigned size;              // File size in bytes
    unsigned char is_dir;       // Directory
} cg_fs_entry;

int  cg_fs_open(const char *path, int mode, unsigned *size);
int  cg_fs_pread(int fd, unsigned offset, void *buf, unsigned len);
int  cg_fs_pwrite(int fd, unsigned offset, const void *buf, unsigned len);
int  cg_fs_close(int fd);

int  cg_fs_size(const char *path);      // -1 if missing, -2 if directory
int  cg_fs_mkdir(const char *path);     // 0 if created or already there
int  cg_fs_rmdir(const char *path);     // 0 if removed (must be empty)
int  cg_fs_unlink(const char *path);
int  cg_fs_rename(const char *from, const char *to);

int  cg_fs_list(const char *dir, const char *ext,
                cg_fs_entry *entries, int max);

#ifdef __cplusplus
}
#endif

#endif // CG_FS_H
