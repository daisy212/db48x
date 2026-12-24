#ifndef CG_PLATFORM_H
#define CG_PLATFORM_H
// ****************************************************************************
//  cg_platform.h                                     DBxxxx partie 1, fx-CG50
// ****************************************************************************
//
//   File Description:
//
//     What the files of the Casio partie 1 share between them (not part of
//     the api/dbx_api.h contract). gint has no tasks: everything runs in
//     the main flow, interrupts only feed the 1 kHz clock, the keyboard
//     event queue of gint and the end of the display DMA.
//
// ****************************************************************************

#include <stdint.h>
#include <stdbool.h>
#include <time.h>

#ifdef __cplusplus
extern "C" {
#endif

// cg_time.cc
extern volatile uint32_t cg_ms;         // 1 kHz timer interrupt
void     cg_time_init(void);
int32_t  cg_alarm_remaining(void);      // ms before alarm A, < 0 if none
int32_t  offset_sec_utc_to_local(int i, time_t utc_time);

// cg_kbd.cc
void     cg_kbd_init(void);
int      cg_kbd_pump(bool one_press);   // gint events -> mailbox, special keys
uint32_t cg_kbd_last_activity(void);    // cg_ms of the last key event
int      cg_kbd_special(void);          // Shift then Shift2 (OS menu) pending
int      cg_kbd_count(void);            // events waiting in the mailbox

// cg_lcd.cc
void     cg_lcd_init(void);
void     cg_lcd_mirror(bool on);        // controller column order (R003h)
void     cg_lcd_flush(bool wait);       // pending rows, if any
void     cg_lcd_wait(void);             // DMA over, nothing pending
void     cg_lcd_backlight_poll(void);   // backlight level for the last key time
void     cg_speed_set(int speed);       // Ptune level (gint clock_set_speed)
void     cg_kbd_swap_exe(int on);       // SwEXE: EXE and AC/ON swapped
int      cg_kbd_shift_plane(void);      // dbx_port.cc: 0 none, 1 Shift, 2 Shift2
void     cg_kbd_shift_clear(void);      // dbx_port.cc: no Shift left (OS menu)
void     cg_files_cache_setup(uint8_t *pool, uint32_t size);  // extra RAM pool
uint32_t cg_xram_kb(void);              // Extra RAM used (KB), About

// cg_files.cc
void     cg_files_cache_clear(void);    // files may have changed (OS menu)

// dbx_api_cg.cc
void     cg_platform_init(void);
void     cg_os_menu(void);              // Shift then Shift2
void     cg_power_off(void);            // Shift EXIT, auto off, power_off()

// Optional hook of the board (weak, cg_port.cc): save the state before the
// OS runs (OS menu: another add-in may be started)
void     DBx_App_SaveState(void);

#ifdef __cplusplus
}
#endif

#endif // CG_PLATFORM_H
