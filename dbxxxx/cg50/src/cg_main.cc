// ****************************************************************************
//  cg_main.cc                                        DBxxxx partie 1, fx-CG50
// ****************************************************************************
//
//   File Description:
//
//     gint calls main() once its kernel is set up: the platform, then the
//     application task of partie 2 (DBx_Task_App, main_db.cc), which never
//     returns (dbx_system_reset leaves with exit()).
//
// ****************************************************************************

#include "dbx_api.h"
#include "cg_platform.h"


int main()
// ----------------------------------------------------------------------------
//   Entry point of the add-in
// ----------------------------------------------------------------------------
{
    cg_platform_init();
    DBx_Task_App();
    cg_lcd_wait();
    cg_lcd_mirror(false);
    cg_speed_set(1);                    // CLOCK_SPEED_F1: gint keeps the speed
    return 0;
}
