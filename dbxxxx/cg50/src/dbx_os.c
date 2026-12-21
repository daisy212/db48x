// ****************************************************************************
//  dbx_os.c                                                    DB48X on CG50
// ****************************************************************************
//
//   File Description:
//
//     Main menu, power off and key wait, as in c47-cg's src/plat_gint.c
//     (https://github.com/fxprgm/c47-cg, GPL-3.0), including its fix for
//     the return to the main menu after the calculator was off for an hour.
//
// ****************************************************************************

#include "dbx_os.h"

#include <gint/gint.h>
#include <gint/keyboard.h>
#include <gint/cpu.h>
#include <gint/dma.h>



// Syscall 0x1834: one step of the OS's own key wait. After an hour off the
// OS restarts itself and leaves a flag set until this runs; while it is set,
// the main menu relaunches the running add-in instead of showing itself.
// gint never runs the OS's key wait, so it is run once before each trip to
// the main menu (c47-cg issue #3).
void os_keywait_step(void);
__asm__(
    ".text\n"
    ".align 2\n"
    "_os_keywait_step:\n"
    "  mov.l 1f, r2\n"
    "  mov.l 2f, r0\n"
    "  jmp @r2\n"
    "  nop\n"
    ".align 2\n"
    "1: .long 0x80020070\n"
    "2: .long 0x1834\n");


static void os_menu_native(void)
// ----------------------------------------------------------------------------
//   In the OS world: finish a resume from deep standby, then the main menu
// ----------------------------------------------------------------------------
{
    os_keywait_step();
    gint_osmenu_native();
}


void dbx_os_menu(void)
// ----------------------------------------------------------------------------
//   Go to the main menu; returns when the add-in is selected again
// ----------------------------------------------------------------------------
{
    dma_transfer_wait(0);           // No display transfer across the switch
    gint_world_switch(GINT_CALL(os_menu_native));
    clearevents();
}


void dbx_power_off(void)
// ----------------------------------------------------------------------------
//   Switch the calculator off (with the Casio logo); returns at power on
// ----------------------------------------------------------------------------
{
    dma_transfer_wait(0);
    gint_poweroff(true);
    clearevents();
}


key_event_t dbx_wait_event(void)
// ----------------------------------------------------------------------------
//   Next key event; sleep() returns at the next interrupt (keyboard scan)
// ----------------------------------------------------------------------------
{
    for (;;)
    {
        key_event_t ev = pollevent();
        if (ev.type != KEYEV_NONE)
            return ev;
        sleep();
    }
}
