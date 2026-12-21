// ****************************************************************************
//  cg_port.cc                              fx-CG50, partie 2 side of the board
// ****************************************************************************
//
//   File Description:
//
//     The one board hook of partie 1 that needs DB48x (cg_platform.h): save
//     the state before the OS runs (SHIFT+MENU: another add-in may start)
//     and before power off (SHIFT+EXIT, SHIFT+AC/ON, auto power off).
//     The STM32 boards keep their RAM when off and have no OS menu.
//
// ****************************************************************************

#include "cg_platform.h"
#include "sysmenu.h"
#include <cstdlib>                   // malloc / free (sys_free_mem)


extern "C" void DBx_App_SaveState(void)
// ----------------------------------------------------------------------------
//   Default state file, as at power off on the DMCP calculators
// ----------------------------------------------------------------------------
{
    save_system_state();
}


extern "C" int sys_free_mem(void)
// DMCP : free C heap memory (malloc), used by the SystemMemory command (Mem menu).
// Largest block malloc accepts, found by dichotomy (about 23 malloc / free pairs,
// upper bound 8 MB). Total free memory may be larger when the heap is fragmented.
// malloc / free called through volatile pointers, so that the compiler cannot
// remove the unused malloc/free pair.
{
    void *(*volatile do_malloc)(size_t) = malloc;
    void  (*volatile do_free)(void *)   = free;
    size_t lo = 0;
    size_t hi = 8u * 1024u * 1024u;
    while (lo < hi)
    {
        size_t mid = lo + (hi - lo + 1u) / 2u;
        void  *p   = do_malloc(mid);
        if (p)
        {
            do_free(p);
            lo = mid;
        }
        else
        {
            hi = mid - 1u;
        }
    }
    return (int) lo;
}
