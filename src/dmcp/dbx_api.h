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
//     files through stdio, RTT log to stderr. ROM fonts by default
//     (DBX_FONT_RAM_KB 0): the file functions are then not called.
//
// ****************************************************************************

#include "dmcp.h"

#include <stdint.h>

#ifndef DBX_FONT_RAM_KB
#  define DBX_FONT_RAM_KB       (0)     // 0 = ROM fonts, else RAM arena (KB)
#endif

typedef void *dbx_file_t;

int      dbx_fopen(const char *name, const char *mode, dbx_file_t *f);
int      dbx_fclose(dbx_file_t f);
uint32_t dbx_fread(void *buf, uint32_t size, uint32_t n, dbx_file_t f);
void     RTT_vprintf_cr_time(const char *format, ...);

#endif // DBX_API_SIM_H
