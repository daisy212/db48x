// ****************************************************************************
//  dmcp.cpp                                                      DB48X project
// ****************************************************************************
//
//   File Description:
//
//     A fake DMCP implementation with the functions we use in the simulator
//
//
//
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
// ****************************************************************************

// on n'utilise pas test


#include "dmcp.h"         // -> api/dbx_api.h (PARTIE 2 : plus de DBxxxx.h)


#include "datetime.h"
// dmcp_fonts.c supprime : polices db48x/fonts uniquement (cf font.cc)
#include "recorder.h"


#include "target.h"
#include "tests.h"
#include "types.h"

#include <iostream>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
//#include <sys/select.h>
#include <sys/stat.h>
#include <sys/time.h>


// SEGGER_RTT.h / RTOS.h retires : RTT_vprintf, dbx_critical_xxx (api/dbx_api.h)

#include "user_interface.h"

//#include "LS027B7DH01.h"

#ifndef  SIMULATOR
volatile uint test_command = 0;
#endif

#pragma GCC diagnostic ignored "-Wunused-parameter"

RECORDER(dmcp,          64, "DMCP system calls");
RECORDER(dmcp_notyet,   64, "DMCP features that are not yet implemented");


cstring get_wday_shortcut(int day)
{
    static cstring dow[] = { "Mon", "Tue", "Wed", "Thu", "Fri", "Sat", "Sun" };
    return dow[day];
}


cstring get_month_shortcut(int month)
{
    static cstring name[] =
    {
        "Jan", "Feb", "Mar", "Apr", "May", "Jun",
        "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"
    };
    return name[month - 1];
}


int create_screenshot(int report_error)
{
    record(dmcp_notyet,
           "create_screenshot(%d) not implemented", report_error);
 //   ui_screenshot();
    return 0;
}


// handle_menu() : menus systeme DMCP supprimes (seul About reste, sysmenu.cc)


void start_buzzer_freq(uint32_t freq)
// freq in milli-hertz; db48x beep() already checks the BeepOn setting
{
    record(dmcp, "start_buzzer %u.%03uHz", freq / 1000, freq % 1000);
    dbx_buzzer_start(freq);
//    if (!no_beep && (!tests::running || noisy_tests))
//        ui_start_buzzer(freq);

}
void stop_buzzer()
// Buzzer off
{
    record(dmcp, "stop_buzzer");
    dbx_buzzer_stop();
//    if (!no_beep && (!tests::running || noisy_tests))
//        ui_stop_buzzer();
}

// sys_free_mem() : in each board BSP (heap probe of its C library)


// file_selection_screen(), power_check_screen() : supprimes avec les menus


int sys_disk_write_enable(int val)
{
    return 0;
}


void set_reset_state_file(const char * str)
{
//    ui_save_setting("state", str);
//    record(dmcp, "Setting saved state: %s", str);
    file kcfg("state/state.cfg", file::WRITING);
    if (kcfg.valid())
        kcfg.write(str, strlen(str));

}


// new
char StName[256];
char *get_reset_state_file()
{
    bool isdefault = false;
    file kcfg("state/state.cfg", file::READING);
    if (kcfg.valid())
    {
        memset(StName, 0, sizeof(StName));  // read() adds no end of string
        kcfg.read(StName, sizeof(StName)-1);
        for (size_t i = 0; i < sizeof(StName); i++){
            if (StName[i] == '\n')
                StName[i] = 0;
//            if (StName[i] == ' ')
//                StName[i] = 0;
        }
    }
    else
    { // create a default state.cfg file, 
        strncpy(StName, "/state/State1.48s", sizeof(StName));
        file kcfg("state/state.cfg", file::WRITING);
        if (kcfg.valid())
            kcfg.write(StName, strlen(StName));

        isdefault = true;
    }
    return StName;
}


int is_menu_auto_off()
{
    return false;
}


int check_create_dir(const char * dir)
// DMCP : create directory dir if it does not exist (used by db48x files::filename
// when writing, for each level of the path). Returns 0 if ok.
{
    if (dbx_is_dir(dir))
        return 0;
    return dbx_mkdir(dir);
}


void bitblt24(uint32_t x,
              uint32_t dx,
              uint32_t y,
              uint32_t val,
              int      blt_op,
              int      fill)
{
}
