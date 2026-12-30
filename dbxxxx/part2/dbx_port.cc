// ****************************************************************************
//  dbx_port.cc  --  PARTIE 2 : code de portage qui etait dans la partie 1
// ****************************************************************************
//  Ces fonctions utilisent des objets db48x (Settings, program::, ui) et ne
//  peuvent donc pas rester dans DBxxxx/ (bas niveau) :
//
//   - power_check()        ex DBxxxx/DBxxxx.c. Le coeur RTOS (semaphore,
//                          OS_TASKEVENT_GetSingleTimed...) est dbx_wait_events()
//                          dans DBxxxx/dbx_api.c ; ici on ne garde que la
//                          lecture des Settings et les statistiques program::.
//   - DBx_App_TimeZone()   rappel pour DBxxxx/DB_time.c (ex Settings.TMzone())
//
//  Seul lien avec le bas niveau : api/dbx_api.h
// ****************************************************************************

#include "dbx_api.h"

#include "dmcp.h"
#include "font.h"
#include "program.h"
#include "settings.h"
#include "sysmenu.h"
#include "user_interface.h"
#include "util.h"
#if DBcg50
#include "cg_platform.h"                // cg_kbd_swap_exe()
#endif // DBcg50

extern settings Settings;
void refresh_dirty();                   // main_db.cc


#if DBcg50
int cg_kbd_shift_plane(void)
// ----------------------------------------------------------------------------
//   Shift plane of the user interface for cg_kbd.cc (SwEXE)
// ----------------------------------------------------------------------------
// 0 none, 1 Shift, 2 Shift2
{
    return ui.shift_plane();
}


void cg_kbd_shift_clear(void)
// ----------------------------------------------------------------------------
//   No shift left in the user interface (OS menu)
// ----------------------------------------------------------------------------
{
    ui.shift_plane(0);
}
#endif // DBcg50


uint32_t power_check(uint8_t wait_mode, uint32_t max_wait)
// ----------------------------------------------------------------------------
//   Attente d'evenement pour la tache db48x, honore l'auto-off
// ----------------------------------------------------------------------------
// wait_mode : DBX_WAIT_ONLY (no stop mode), DBX_WAIT_STOP2 (STOP2, no auto power
// off), DBX_WAIT_STOP2_POFF (STOP2 + auto power off) ; max_wait in ms.
// Returns the EV_DBx_xxx event mask (0 = timeout).
{
    static uint32_t last_awake = 0;
    uint            t_in       = 0;
    dbx_events_t    Db48xEvents;

#if DBcg50
    // fx-CG50 : FCPU (DBxxxx menu) is the Ptune level 1 .. 5, not MHz
    dbx_set_power_params(Settings.PoffTime(), Settings.FCPU());
    cg_kbd_swap_exe(Settings.SwEXE());  // EXE and AC/ON swapped (DBxxxx menu)
#else // !DBcg50
    dbx_set_power_params(Settings.PoffTime(), Settings.CpuFreq());
#endif // DBcg50
#if DBX_HAS_BACKLIGHT
    // DBxxxx menu BLlevel (1 .. 5), from the state ; BLTime = 0 : backlight always off (user 2026-12-06)
    dbx_lcd_set_backlight(Settings.BLTime() ? Settings.BLlevel() : 0);
    dbx_lcd_set_backlight_time(Settings.BLTime()); // DBxxxx menu BLTime (s), 0 : no backlight hold
#endif
    t_in = program::read_time();
    if (last_awake)
        program::active_time += t_in > last_awake ? t_in - last_awake : 0;

    Db48xEvents = dbx_wait_events(wait_mode, max_wait);

    if (EV_DBx_KBD == Db48xEvents)
        program::run_cycles++;

    last_awake = program::read_time();

    if ((EV_DBx_PON & Db48xEvents) == 0)
    {
        // update sleeping time, except during power off
        uint32_t check_time = sys_ellapsed_ms(t_in);
        RTT_vprintf_cr_T_F_L(power_check, DL_low_power,
                             "%04X, Check sleeping time : %dmsec", Db48xEvents, check_time);
        program::sleeping_time += check_time;
    }
    return Db48xEvents;
}


extern "C" int DBx_App_TimeZone(void)
// ----------------------------------------------------------------------------
//   Fuseau horaire courant (index dans cities[])
// ----------------------------------------------------------------------------
{
    return Settings.TMzone();
}


