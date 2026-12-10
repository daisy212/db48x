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
