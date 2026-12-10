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

#endif // DBX_API_SIM_H
