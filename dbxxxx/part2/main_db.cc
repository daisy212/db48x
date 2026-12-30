// ****************************************************************************
//  main.cc                                                       DB48X project
// ****************************************************************************
//
//   File Description:
//
//      The DB48X main RPL loop
//
//
//
//C:\segger\embOS_Ultra_CortexM_ES_Obj_SFL_V5.20.0.0\STM32U585_db48x_v0.a\db48x\src\dmcp\main.cc
//
//
//
//
// ****************************************************************************
//   (C) 2022 Christophe de Dinechin <christophe@dinechin.org>
//   This software is licensed under the terms outlined in LICENSE.txt
// ****************************************************************************
//   This file is part of DB48X.
//
//   DB48X is free software: you can redistribute it and/or modify
//   it under the terms outlined in the LICENSE.txt file
//
//   DB48X is distributed in the hope that it will be useful,
//   but WITHOUT ANY WARRANTY; without even the implied warranty of
//   MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
//
// This code is distantly derived from the SwissMicro SDKDemo calculator

/*
// ----------------------------------------------------------------------------
//   Return the complete key ID from HP48-style Row/Column/Plane position
// ----------------------------------------------------------------------------
// HP48 key codes are given in the form rc.ph, where r, c, p and h
// are one decimal digit each.
// r = row
// c = column
// p = plane
// h = hold (i.e. shift + key held simultaneously)
//
// On DMCP, we reinterpret "h" as "transient alpha"
//
// The plane is documented as follows:
// 0: Like 1
// 1: Unshifted
// 2: Left shift
// 3: Right shift
// 4: Alpha
// 5: Alpha left shift
// 6: Alpha right shift
//
// DB48X adds 7, 8 and 9 for lowercase alpha
*/


// PARTIE 2 : plus de SEGGER_RTT.h ni DBxxxx.h ; tout le bas niveau passe par
// api/dbx_api.h (inclus par dmcp.h)
#include "blitter.h"
#include "dmcp.h"
#include "expression.h"
#include "font.h"
#include "program.h"
#include "recorder.h"
#include "stack.h"
#include "sysmenu.h"
#include "target.h"
#include "user_interface.h"
#include "util.h"

#if SIMULATOR
#  include "tests.h"
#endif


#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>

using std::max;
using std::min;


extern "C" {
}


// ============================================================================
//
// Those are put in the same file to guarantee initialization order
//
// ============================================================================

/* Initialize the screen
        surface(pixword *p, size w, size h, size scanline, size swap)
            : pixels(p),
              w(w),
              h(h),
              scanline(scanline),
              swapsize(swap-1),
              drawable(w, h)
*/
// Pre-built patterns for shades of grey
const pattern pattern::black   = pattern(0, 0, 0);
const pattern pattern::gray10  = pattern(32, 32, 32);
const pattern pattern::gray25  = pattern(64, 64, 64);
const pattern pattern::gray50  = pattern(128, 128, 128);
const pattern pattern::gray75  = pattern(192, 192, 192);
const pattern pattern::gray90  = pattern(224, 224, 224);
const pattern pattern::white   = pattern(255, 255, 255);
const pattern pattern::invert  = pattern(~0ULL);

surface Screen((pixword *) LCD_GetFramebuffer(), LCD_W, LCD_H, LCD_SCANLINE, LCD_W);

//                                                                 W si rotation ok
//surface Screen((pixword *) LCD_GetFramebuffer(), LCD_W, LCD_H, LCD_H, LCD_W);

// Reserve memory for db48x : size and section come from the board (board_cfg.h)
static uint8_t DBX_DB48X_MEM_ATTR db48x_mem[1024*DB_MEM_SIZE] = {0};

// Settings depend on patterns
settings Settings;

// Runtime must be initialized before ser interface, which contains GC pointers
runtime::gcptr *runtime::GCSafe;
runtime rt(nullptr, 0);
user_interface ui;

uint32_t last_keystroke_time = 0;

char keymap_name[80] = { 0 };

// modif re tests !!!
int  last_key            = 0;

RECORDER(main,          16, "Main RPL thread");
RECORDER(main_error,    16, "Errors in the main RPL thread");
RECORDER(tests_rpl,    256, "Test request processing on RPL");
RECORDER(refresh,       16, "Refresh requests");


static byte *lcd_buffer = nullptr;


void mark_dirty(uint32_t x_min, uint32_t y_min, uint32_t x_max, uint32_t y_max)
// ----------------------------------------------------------------------------
//   Mark a screen range as dirty
// ----------------------------------------------------------------------------
{
   dbx_lcd_mark_dirty(x_min, y_min, x_max, y_max);
}

// True while redraw_lcd() / redraw_periodics() are drawing. A refresh_dirty()
// coming from inside the drawing (busy cursor during a garbage collection while
// the stack is rendered, ...) would send a half drawn screen: it is skipped,
// the final ui.refresh() sends everything.
static bool dbx_drawing = false;

void refresh_dirty()
// ----------------------------------------------------------------------------
//  Send an LCD refresh request for the area dirtied by drawing
// ----------------------------------------------------------------------------
{
    if (dbx_drawing)
        return;
    uint32_t start = sys_current_ms();
    LCD_Status_t lcd_res = dbx_lcd_update(false, false, true);
    if (lcd_res != LCD_OK)  RTT_vprintf_cr_time( "Lcd update err :%s", LCD_Status_Desc[lcd_res]);
    program::refresh_time += sys_ellapsed_ms(start);
}

void refresh_d( bool wait, bool fast)
// ----------------------------------------------------------------------------
//  Send an LCD refresh request for the area dirtied by drawing
// ----------------------------------------------------------------------------
{
    uint32_t start = sys_current_ms();
    LCD_Status_t lcd_res = dbx_lcd_update(false, wait, fast);
    if (lcd_res != LCD_OK)  RTT_vprintf_cr_time( "Lcd update err :%s", LCD_Status_Desc[lcd_res]);
    program::refresh_time += sys_ellapsed_ms(start);
}



uint slowdown(uint random)
// ----------------------------------------------------------------------------
//   Artificial slow-down for QSPI acceess
// ----------------------------------------------------------------------------
//   The reason for slowing down is that the QSPI occasionally feeds bad bytes
//   if read too fast. See also issue #12, issue #304, #1532, and
//   commit 63eb8efabd1 introducing DEOPTIMIZE_CATALOG.
{
//    char buffer[8];
//    for (uint i = 0; i < sizeof(buffer); i++)
//        buffer[i] = random++;
//    return buffer[0] ^ buffer[sizeof(buffer)-1];
return 0;
}


void redraw_lcd(bool force)
// ----------------------------------------------------------------------------
//   Redraw the whole LCD
// ----------------------------------------------------------------------------
{
    uint start       = program::read_time();
    bool was_drawing = dbx_drawing;
    dbx_drawing = true;

    // Draw the various components handled by the user interface
    ui.draw_start(force);

    ui.draw_header();               // rtc is read here
    ui.draw_battery(force);
    ui.draw_annunciators();

    ui.draw_menus();

    if (!ui.draw_help())
    {
        ui.draw_editor();
        ui.draw_cursor(true, ui.cursor_position());
        ui.draw_stack();
        if (!ui.draw_stepping_object())
            ui.draw_command();

    }
    ui.draw_error();

    // Refresh the screen
// 0.9.14
    dbx_drawing = was_drawing;      // nested call : the outer one refreshes
    ui.refresh();  // refresh_dirty

    // Compute next refresh
    uint period = ui.draw_refresh();
//    record(main,            "Refresh at %u (%u later), period %u", end, end - start, period);

    // Refresh screen moving elements after the requested period
//  if (Settings.ShowSeconds() &&(period <60000))   set_timer(TIMER1, period);  // 1min interrupt from rtc is allways active
//  set_timer(TIMER1, period);

//    uint end = program::read_time();
    program::display_time += sys_ellapsed_ms( start);

}


static void redraw_periodics(void)
// ----------------------------------------------------------------------------
//   Redraw the elements that move
// not restarting timer anymore
// ----------------------------------------------------------------------------
{
    uint start       = program::read_time();
    bool was_drawing = dbx_drawing;
    dbx_drawing = true;
    ui.draw_start(false);
    ui.draw_header();
    ui.draw_battery();
    if (program::animated())
    {
        ui.draw_cursor(false, ui.cursor_position());
        ui.draw_menus();
        ui.draw_refresh(100);
    }
    dbx_drawing = was_drawing;
    ui.refresh();
    program::display_time += sys_ellapsed_ms( start);
}

static void redraw_periodics_old()
// ----------------------------------------------------------------------------
//   Redraw the elements that move
// ----------------------------------------------------------------------------
{
    uint start       = program::read_time();
    uint dawdle_time = start - last_keystroke_time;

//SEGGER_RTT_printf(0,"\nPeriodics %u", start);
    ui.draw_start(false);
    ui.draw_header();
    ui.draw_battery();
    if (program::animated())
    {
        ui.draw_cursor(false, ui.cursor_position());
        ui.draw_menus();
        ui.draw_refresh(100);
    }
    ui.refresh();

// Slow things down if inactive for long enough
    uint period = ui.draw_refresh();
    if (!program::animated())
    {
        // Adjust refresh time based on time since last interaction
        // After 10s, update at most every 3s
        // After 1 minute, update at most every 10s
        // After 3 minutes, update at most once per minute
        if (dawdle_time > 240000 && period < 60000)
            period = 60000;
        else if (dawdle_time > 120000 && period < 10000)
            period = 10000;
        else if (dawdle_time > 60000 && period < 5000)
            period = 5000;
    }
// Refresh screen moving elements after 0.1s
//    set_timer(TIMER1, period);    // 1min interrupt from rtc is allways active
    program::display_time += sys_ellapsed_ms( start);
}



static void handle_key(int key, bool repeating, bool talpha)
// ----------------------------------------------------------------------------
//   Handle all user-interface keys
// ----------------------------------------------------------------------------
{
//    sys_timer_disable(TIMER0);
    bool consumed = ui.key(key, repeating, talpha);
    if (!consumed)
        beep(1835, 125);

    // Font settings changed without a font command (ResetModes, purge...)
    dbx_fonts_check();

    // Key repeat timer
//    if (ui.repeating())
//        sys_timer_start(TIMER0, repeating ? KB_DB_REPEAT_PERIOD : KB_DB_REPEAT_FIRST);
}


bool load_saved_keymap(cstring name)
// ----------------------------------------------------------------------------
//   Load the default system state file
// ----------------------------------------------------------------------------
#if KBD_CASIO_50
#define KEYMAP_CFG      "config/keymap50.cfg"   // 50-key keyboard: own choice file
#define KEYMAP_DEFAULT  "/config/db50x.50k"
#else
#define KEYMAP_CFG      "config/keymap.cfg"
#define KEYMAP_DEFAULT  "/config/db48x.48k"
#endif
{
    bool isdefault = false;
    
    if (name)
    {
        file kcfg(KEYMAP_CFG, file::WRITING);
        if (kcfg.valid())
            kcfg.write(name, strlen(name));
    }

    file kcfg(KEYMAP_CFG, file::READING);
    if (kcfg.valid())
    {
        kcfg.read(keymap_name, sizeof(keymap_name)-1);
        for (size_t i = 0; i < sizeof(keymap_name); i++)
            if (keymap_name[i] == '\n')
                keymap_name[i] = 0;
    }
    else
    {
        strncpy(keymap_name, KEYMAP_DEFAULT, sizeof(keymap_name));
        isdefault = true;
    }
//#if KBD_CASIO_50==0
    // Load default keymap
    if (!ui.load_keymap(keymap_name))
    {
        // Fail silently if we try to load a default file
        if (isdefault)
            rt.clear_error();
        else
            rt.command(command::static_object(object::ID_KeyMap));
        return false;
    }
 
// #endif
    return true;
}


void program_init()
// ----------------------------------------------------------------------------
//   Initialize the program
// ----------------------------------------------------------------------------
{
    lcd_buffer = LCD_GetFramebuffer();

    // Setup default fonts
    font_defaults();

    rt.memory(db48x_mem, sizeof(db48x_mem));
    RTT_vprintf_cr_time( "Db48x Memory : %dkb", sizeof(db48x_mem)>>10);

    // Check if we have a state file to load
    dbx_fonts_lenient(true);        // fonts loaded once after the state, missing ones replaced
    bool res = load_system_state();
    dbx_fonts_lenient(false);
    RTT_vprintf_cr_time( "Load state ==> %s", res ? "ok":"err");
    // CPU clock always back to the ids.tbl default (160 MHz) after the state load, before
    // the main loop : a state saved at another CpuFreq must not change the boot clock (user 2026-12-07)
    Settings.CpuFreq(settings().CpuFreq());
    RTT_vprintf_cr_time( "CpuFreq ==> %u MHz (ids.tbl default)", (uint) Settings.CpuFreq());

    res = load_saved_keymap();
    RTT_vprintf_cr_time("Load keymap %s ==> %s", keymap_name, res ? "ok" : "err");
}

extern "C" void DBx_Task_App()
// ----------------------------------------------------------------------------
//   DMCP main entry point and main loop
// ----------------------------------------------------------------------------
{
    uint32_t Db48xEvents;           // masque EV_DBx_xxx (api/dbx_api.h)
    bool repeating = false;
    char buff[80] = {"xxx"};
    st_key_data drcvd;
    int  key        = 0;
    uint32_t key_p1, key_p2, key_p3;
    bool transalpha = false;
    bool key_release = false;
    bool refresh_minute = false;
    bool graphics = false;
    bool lcd_refresh = false;
    uint start       = last_keystroke_time;
    uint dawdle_time = 0;
    uint period = 0;
    uint32_t t_rd_vbat=0;

    dbx_wait_lcd_kbd_ready();       // ex OS_EVENT_GetBlocked(&EV_db_lcd_kbd_ready)
#if DBX_HAS_CRASH_LOG
    dbx_crash_log();                // previous crash : /sys_err.txt + RTT, before the state load
#endif // DBX_HAS_CRASH_LOG
    RTT_vprintf_cr_time( "Bkp string n1 : %s\n", buff);
// Initialization
    program_init();
    {
        uint32_t st_first = sys_current_ms();
        redraw_lcd(true);
        RTT_vprintf_cr_time( "First redraw_lcd %u ms", (uint) sys_ellapsed_ms(st_first));
    }
    RTT_vprintf_cr_T_F( DBx_Task_App, "%s : init end", HARD_NAME);
    dbx_signal_app_ready();         // ex OS_EVENT_Set(&EV_db_app_ready) + OS_EVENT_Set(&USB_Start)
#if DBX_HAS_CRASH_LOG
    if (dbx_crash_pending())
    {
        dbx_crash_report();         // keyboard scanned only after dbx_signal_app_ready
        redraw_lcd(true);
    }
#endif // DBX_HAS_CRASH_LOG
    last_keystroke_time = program::read_time();
    int32_t waiting_time;       

    while (true)        // Main loop
    {
        bool hadKey = false;
// replace TIMER0 for repeating key, 
// 95000 > 1mn : waiting the rtc interrupt
// KB_DB_REPEAT_PERIOD  KB_DB_REPEAT_FIRST : keyboard repeat
        if ( (key>0) && (ui.repeating())) 
            waiting_time = repeating ? KB_DB_REPEAT_PERIOD : KB_DB_REPEAT_FIRST;
        else
            waiting_time = 95000;

// conditions for display refresh periods
        dawdle_time = program::read_time() - last_keystroke_time;
        period = ui.draw_refresh();
        graphics = ui.showing_graphics();
        refresh_minute = false;
        lcd_refresh = (!ui.showing_graphics()) && ( !key);
        if (graphics)
        {
            if (RTC_AlmA_Delay_ms32) RTC3_AlarmACancel();
        }
        else
        {
            if  ( lcd_refresh && (program::animated() || (dawdle_time<60000 && Settings.ShowSeconds())))
            {
                RTC3_AlarmAfterMs(period);
            }
            else 
            {
    // wake with rv3032 interrupt each minute, could be RTC3_AlarmAfterMs(60000)
                if (lcd_refresh) refresh_minute = true;
                // refresh around 0sec
                uint32_t tmp_t = 61000 - UT_current_ms()%60000;
                RTC3_AlarmAfterMs(tmp_t);
            }
        }
// processing keys in the mail box, then Waiting events, sub seconds rtc Alarm A for periodics refresh, ext rtc_int for minute, keys, usb events
        refresh_d( false, false);
        if (key_remaining() != 0)
            Db48xEvents = EV_DBx_KBD;
        else
            Db48xEvents = power_check(DBX_WAIT_STOP2_POFF, waiting_time);

        program::on_usb = usb_powered();
        if ( EV_DBx_PON & Db48xEvents)  
        { // power on
            RTT_vprintf_cr_T_F( DBx_Task_App,  "Reset, redraw ");            
            key = 0;
            key_release = false;
            redraw_lcd(true); 
        }
        if ( EV_DBx_RESET & Db48xEvents)  
        { // reset
            char buff[80];
            snprintf(buff, sizeof(buff), "%s_V%s %dMhz %dko Lcd %dx%d 49keys H",HARD_NAME, HARD_VERSION, dbx_cpu_clock_hz()/1000000, DB_MEM_SIZE, LCD_WIDTH, LCD_HEIGHT);
            RTT_vprintf_cr_T_F( DBx_Task_App,  "Db48x reset");
            ui.draw_message("F1 F6 EXIT : reboot", buff);
            redraw_periodics();
            refresh_dirty();
            while(1){
                sys_delay(50);      // ex OS_TASK_Delay(50)
            }
            break;
        }
        if ( EV_DBx_USB_CON & Db48xEvents)  
        { // usb connected
            redraw_lcd(true); 
        }
        if ( EV_DBx_USB_DIS & Db48xEvents)  
        { // usb disconnected
            redraw_lcd(true);       
        }
        if ( EV_DBx_RTCALA & Db48xEvents)  
        {  // periodic redraw, now using rtc alarm A, sub seconds register 32bits
            int32_t st_refresh = sys_current_ms();
            // Only the moving parts (header with the seconds, battery, running
            // program cursor): a full redraw every second makes the TFT glitch
            redraw_periodics();
            if ( sys_ellapsed_ms(t_rd_vbat) >= 60000 ) 
            {
                vbat = ReadBatVoltage();
                t_rd_vbat = sys_current_ms();
            }
            RTT_vprintf_cr_T_F_L( DBx_Task_App, DL_timers,  "wake up from rtc alarm A, redraw_periodics in %dmsec, ADC %d.%02dV",
                                sys_ellapsed_ms( st_refresh), vbat/1000, (vbat/10)%100);     
        }
        if ( EV_DBx_RTC & Db48xEvents)  
        { // 1min interrupt from rv-3032, allways active
            vbat = ReadBatVoltage();
            RTT_vprintf_cr_T_F_L( DBx_Task_App, DL_timers, "Rtc, 1mn, redraw_lcd, ADC %d.%02dV", vbat/1000, (vbat/10)%100);     
            if (refresh_minute) redraw_lcd(true);
        }
        if  ( 0 == dbx_kbd_get(&drcvd)) // ex OS_MAILBOX_Get(&Mb_Keyboard, &drcvd)
        { // keyboard event in the mailbox
            hadKey = true;
            if (drcvd.released == true) 
            { // release
                key = 0;
                key_release = true;
            } 
            else 
            { // press
                key = key_DB_to_DM(drcvd.key);
                key_release = false;
                if (0 == key) 
                { // unknown key
                    key_release = true;
                }
            }
            key_p1 = key_DB_to_DM(drcvd.key1);
            key_p2 = key_DB_to_DM(drcvd.key2);
            key_p3 = key_DB_to_DM(drcvd.key3);    
                
            RTT_vprintf_cr_T_F_L( DBx_Task_App, DL_keyboard,  
                "key %02d %02d %02d %02d, %02d, %02d, %02d %s %02d",    
                drcvd.key3, drcvd.key2, drcvd.key1, drcvd.key, key_p1, key_p2, key_p3, key_release ?"Rl":"--", key );
// check Back light adjust
            if ((KEY_EXIT == key_p1)&&( KEY_ADD == key)) 
            {
               key = 0;
               key_release = false;
            } 
            if ((KEY_EXIT == key_p1)&&( KEY_SUB == key)) 
            {
                key = 0;
                key_release = false;
            } 
// Check transient alpha mode
            if (key == KEY_UP || key == KEY_DOWN)
            {
                transalpha = true;
            }
            else if (transalpha)
            {
                transalpha = key_p1 == KEY_UP || key_p1 == KEY_DOWN
                          || key_p2 == KEY_UP || key_p2 == KEY_DOWN;
            }
        } // end of get key event
        repeating = key > 0
// repeating after power_check timeout, and empty key buffer
            && Db48xEvents == 0;
// repeating after TIMER0
//          && sys_timer_active(TIMER0)
//          && sys_timer_timeout(TIMER0);

        if (repeating )
        {
            hadKey = true;
            record(main, "Repeating key %d", key);
        }
// Check if we are displaying a graphic image - If so wait for key
        
        if (graphics && hadKey)
        {
            if (key > 0)
            {
                record(tests_rpl, "Clearing graphics from key %d", key);
                int32_t st_refresh = sys_current_ms();
                ui.show_graphics(false);
                redraw_lcd(true);
                RTT_vprintf_cr_T_F_L( DBx_Task_App, DL_keyboard, "Clearing graphics from key %d, in %dmsec", key, sys_ellapsed_ms( st_refresh));
            }
        }
//    Fetch the key (<0: no key event, >0: key pressed, 0: key released)
//    record(main, "Testing key %d (%+s)", key, hadKey ? "had" : "nope");
        if (key >= 0 && hadKey)
        { // process key
            if (!graphics)
            {
                RTT_vprintf_L( DL_keyboard, " ==> %s %s", repeating ?"Rp":"--", transalpha ?"Ta":"--");
                record(main, "Handle key %d last %d", key, last_key);
                int32_t st_handle = sys_current_ms();
                handle_key(key, repeating, transalpha);
                hadKey = false;
                record(main, "Did key %d last %d", key, last_key);
// Redraw the LCD unless there is some type-ahead
//              if (key_empty() && !ui.showing_graphics()){
                if  (!ui.showing_graphics())
                {
                    int32_t st_refresh = sys_current_ms();
                    redraw_lcd(false);
                    RTT_vprintf_cr_T_F_L( DBx_Task_App, DL_keyboard, "Did key %d last %d, in %dmsec, refresh %dmsec", 
                                        key, last_key, st_refresh - st_handle,sys_ellapsed_ms( st_refresh));
                }
                else
                {
                    // What a program displayed stays until the next key, but
                    // not if it ended with an error: the message would stay
                    // hidden, as if the program still ran (src/dmcp/main.cc)
                    if (rt.error())
                        redraw_lcd(true);
                RTT_vprintf_cr_T_F_L( DBx_Task_App, DL_keyboard, "Did key %d last %d, in %dmsec", key, last_key, sys_ellapsed_ms( st_handle));
                }
            }
            // Record the last keystroke
            last_key = key;
            last_keystroke_time = program::read_time();
            record(main, "Last keystroke time %u", last_keystroke_time);
        }
   }
}
 

