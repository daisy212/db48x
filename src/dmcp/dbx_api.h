#ifndef DBX_API_SIM_H
#define DBX_API_SIM_H
// ****************************************************************************
//  dbx_api.h (simulator)                                         DB48X project
// ****************************************************************************
//
//   File Description:
//
//     The few functions of the DBxxxx api/dbx_api.h contract that
//     dbx_fonts.cc uses, for the Qt simulator (DBX_FONTS builds, sim50*):
//     files through stdio, RTT log to stderr. Font files FogNN.dbf are
//     read from fonts/ under the simulator's current directory (its file
//     system root, as for state/ and help/); a missing height is taken from
//     the fonts compiled in (20, 24, 27, 32, 36, 54 px).
//
// ****************************************************************************

#include "dmcp.h"

#include <stdint.h>

#ifndef DBX_FONT_RAM_KB
#  define DBX_FONT_RAM_KB       (4096)  // fonts/FogNN.dbf read into a RAM arena (KB)
#endif
#ifndef DBX_FONT_MIN_H
#  define DBX_FONT_MIN_H        (15)    // font settings down to Fog15.dbf (help stays 20)
#endif
#ifndef DBX_FONT_ROM_FALLBACK
#  define DBX_FONT_ROM_FALLBACK (1)     // missing FogNN.dbf : ROM font (20 24 27 32 36 54)
#endif

typedef void *dbx_file_t;

int      dbx_fopen(const char *name, const char *mode, dbx_file_t *f);
int      dbx_fclose(dbx_file_t f);
uint32_t dbx_fread(void *buf, uint32_t size, uint32_t n, dbx_file_t f);
void     RTT_vprintf_cr_time(const char *format, ...);

#if DBX_FILES
// Directories (DBX_FILES: State and File menus, src/dmcp/dbx_files.cc)
// Same contract as api/dbx_api.h of DBxxxx. Paths without leading '/'
// are relative to the file system root (simulator: current directory).
typedef int (*dbx_dir_fn)(const char *name, uint32_t size, void *ctx);
int      dbx_dir_list(const char *dir, const char *ext, dbx_dir_fn fn, void *ctx);
typedef int (*dbx_dir_entry_fn)(const char *name, uint32_t size, int is_dir, void *ctx);
int      dbx_dir_entries(const char *dir, dbx_dir_entry_fn fn, void *ctx);
int      dbx_mkdir(const char *dir);            // One level, parent exists
int      dbx_rmdir(const char *dir);            // Empty directory only
int      dbx_is_dir(const char *path);          // 1 if an existing directory
uint32_t dbx_disk_free_kb(void);                // 0 if unknown
uint32_t dbx_disk_size_kb(void);                // 0 if unknown
#endif // DBX_FILES

#endif // DBX_API_SIM_H
