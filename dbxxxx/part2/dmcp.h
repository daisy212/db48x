/*  

BSD 3-Clause License

Copyright (c) 2015-2022, SwissMicros
All rights reserved.

Redistribution and use in source and binary forms, with or without
modification, are permitted provided that the following conditions are met:

* Redistributions of source code must retain the above copyright notice, this
  list of conditions and the following disclaimer.

* Redistributions in binary form must reproduce the above copyright notice,
  this list of conditions and the following disclaimer in the documentation
  and/or other materials provided with the distribution.

* Neither the name of the copyright holder nor the names of its
  contributors may be used to endorse or promote products derived from
  this software without specific prior written permission.

THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS "AS IS"
AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE
IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE
DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT HOLDER OR CONTRIBUTORS BE LIABLE
FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL
DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR
SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER
CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY,
OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE
OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.


  The software and related material is released as “NOMAS”  (NOt MAnufacturer Supported).

  1. Info is released to assist customers using, exploring and extending the product
  2. Do NOT contact the manufacturer with questions, seeking support, etc. regarding
     NOMAS material as no support is implied or committed-to by the Manufacturer
  3. The Manufacturer may reply and/or update materials if and when needed solely
     at their discretion

*/

/********************************************************************************
 * Différences avec version originale :
   Reduced to the DMCP calls still used by the db48x core (db48x_ref/src) and
   by part 2 (db48x/). System data block (sdb), DMCP fonts (line_font_t,
   disp_stat_t), system menus, timers, printer, USB, QSPI and flashing
   declarations removed (unused with DBxxxx).
 */


#ifndef __SYS_DMCP_H__
#define __SYS_DMCP_H__

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif // __cplusplus

typedef unsigned int uint;

#include "ff_ifc.h"
// PARTIE 2 : seul lien vers le bas niveau (ex #include "DBxxxx.h")
#include "dbx_api.h"

// Garde-fou : la partie 2 doit etre compilee avec db48x/version.h inclus de
// force (propriete c_include_files du dossier DB48x dans le .emProject).
#if !defined(DM42) || !defined(FIRMWARE)
#  error "db48x/version.h non inclus : verifier c_include_files du dossier DB48x"
#endif


// Blitter (bitblt24 : user_interface.cc debug_printf)
#define BLT_NONE  0
#define BLT_XOR   2


// HW interface (bitblt24 : user_interface.cc debug_printf)
void bitblt24(uint32_t x, uint32_t dx, uint32_t y, uint32_t val, int blt_op, int fill);

// ----------------------------------


const char* get_wday_shortcut(int day); // 0 = Monday
const char* get_month_shortcut(int month); // 1 = Jan


// ----------------------------------

// ==== RTC : rtc_read / rtc_write in api/dbx_api.h


// ==== Buzzer
// Freq in mHz
void start_buzzer_freq(uint32_t freq);
void stop_buzzer();


// === RESET STATE FILE
char * get_reset_state_file();
void set_reset_state_file(const char * str);


// --------------------------------

#define MRET_EXIT         -2


#define IS_EXIT_KEY(k)  ( (k) == KEY_EXIT || (k) == KEY_BSP )


// Screenshot
int create_screenshot(int report_error);

int is_menu_auto_off();

// Check and create dir
// returns 0 on success
int check_create_dir(const char * dir);

int sys_disk_write_enable(int val);


// Free memory : sys_free_mem() in api/dbx_api.h


// ----------------------------------


// ----------------------------------

#ifdef __cplusplus
}
#endif // __cplusplus

#endif
