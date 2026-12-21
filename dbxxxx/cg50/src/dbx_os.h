#ifndef DBX_OS_H
#define DBX_OS_H
// ****************************************************************************
//  dbx_os.h                                                    DB48X on CG50
// ****************************************************************************
//
//   File Description:
//
//     Calls to the Casio OS through gint: main menu, power off, key events.
//
// ****************************************************************************

#ifdef __cplusplus
extern "C" {
#endif

#include <gint/keyboard.h>

void        dbx_os_menu(void);          // to the OS main menu, back on return
void        dbx_power_off(void);        // calculator off, back on power on
key_event_t dbx_wait_event(void);       // next key event, CPU asleep meanwhile

#ifdef __cplusplus
}
#endif

#endif // DBX_OS_H
