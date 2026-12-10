#ifndef UTIL_H
#define UTIL_H
// ****************************************************************************
//  util.h                                                        DB48X project
// ****************************************************************************
//
//   File Description:
//
//     Basic utilities
//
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

#include "types.h"
#include <cstring>

// DBxxxx : plus de RTOS.h ici, power_check renvoie un masque d'evenements
// (dbx_events_t == uint32_t, cf api/dbx_api.h), implemente dans db48x/dbx_port.cc


void beep(uint frequency, uint duration);
void click(uint frequency = 4400);
bool screenshot();
bool exit_key_pressed();
#if DBxxxx
// wait_mode : DBX_WAIT_ONLY / DBX_WAIT_STOP2 / DBX_WAIT_STOP2_POFF (api/dbx_api.h)
uint32_t power_check(uint8_t wait_mode, uint32_t max_wait);
#else // !DBxxxx
void power_check(bool running, bool offimage = true);
#endif // DBxxxx


inline cstring strend(cstring s)        { return s + strlen(s); }
inline char *  strend(char *s)          { return s + strlen(s); }
char *render_u64(char *buffer, ularge value);
char *render_i64(char *buffer, large value);

#endif // UTIL_H
