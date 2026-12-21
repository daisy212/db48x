#ifndef SYSMENU_H
#define SYSMENU_H
// ****************************************************************************
//  menu.h                                                        DB48X project
// ****************************************************************************
//
//   File Description:
//
//     Access to DMCP menus
//
//     According to DMCP "documentation", menu items range are:
//       1..127: Usable by the application
//     128..255: System menus, e.g. Load Program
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

#include "types.h"

extern "C" {
#include "dmcp.h"
}

// enum menu_item (MI_xxx) : supprime avec les menus systeme DMCP



// Callbacks installed in the SDB to run the menu system
cstring               state_name();
bool                  load_state_file(cstring path);
bool                  save_state_file(cstring path);
bool                  load_system_state();
bool                  save_system_state();
bool                  load_saved_keymap(cstring name = nullptr);
void                  power_off(bool offimg);
void                  system_setup();
void                  mark_dirty(uint32_t x_min, uint32_t y_min, uint32_t x_max, uint32_t y_max);
void                  refresh_dirty();
void                  redraw_lcd(bool force);
#if SIMULATOR
void                  process_test_key(int key);
void                  process_test_commands();
#endif

#endif // SYSMENU_H
