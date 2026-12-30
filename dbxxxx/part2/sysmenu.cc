// ****************************************************************************
//  sysmenu.cc                                                   DB48X project
// ****************************************************************************
//
//   File Description:
//
//     Handles the DMCP application menus on the DM42
//
//     This piece of code is DM42-specific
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


#if DBcg50
#include "cg_platform.h"                // cg_xram_kb()
#endif // DBcg50
#include "sysmenu.h"

#include "dmcp.h"
#include "file.h"
#include "object.h"
#include "program.h"
#include "renderer.h"
#include "runtime.h"
#include "settings.h"

// PARTIE 2 : DBxxxx.h retire, le bas niveau est vu via dmcp.h -> api/dbx_api.h


#include "target.h"
#include "types.h"
#include "user_interface.h"
#include "util.h"
#include "variables.h"

#include <cstdio>
#include <cstring>
#include <errno.h>





// Menus systeme DMCP supprimes : seul About (about_dialog) est conserve.
// La commande SystemSetup (shift+0, menu System) affiche About.
// Etat : commandes RPL LoadState / MergeState / SetStateName / CleanState

#if CONFIG_COLOR == 1
#define  P_MENU pattern(0, 255, 0)
#define  P_BACK pattern::black

#else
#define  P_MENU pattern::black
#define  P_BACK pattern::white
#endif

// bl_menu (retroeclairage) et tz_menu (fuseau) supprimes :
// reglages BLlevel / BLTime / TMzone du menu DBxxxx

extern char keymap_name[];



#if DBcg50
  #define SYS_TEXT_C pattern(0, 0, 0)       // fx-CG50 : black on white
#elif CONFIG_COLOR
  #define SYS_TEXT_C pattern(0, 254, 0)

#else
  #define SYS_TEXT_C pattern(0, 0, 0)

#endif

void about_dialog()
// ----------------------------------------------------------------------------
//   Display the About dialog
// ----------------------------------------------------------------------------
{
    char buff[50];

    lcd_clear_buf();    // ok


    font_p font = Fog24Font;            // FogSans 24 px (ex LibMonoFont10x17)
    coord x = 5;
    coord y = 5;
    size  h = font->height();
    coord x2;

#if DBcg50
    // fx-CG50 add-in : Casio OS, fxSDK / gint (no SEGGER tools, no network)
    // 224 rows : 8 lines of 24 px, no blank line
    Screen.text(x, y, utf8("Casio add-in built with fxSDK and gint"), font, SYS_TEXT_C);
    y += h;
    Screen.text(x, y, utf8("by Lephenixnoir, with grateful thanks"), font, SYS_TEXT_C);
#else // !DBcg50
    Screen.text(x, y, utf8("This project is powered by SEGGER Tools"), font, SYS_TEXT_C);
    y += h;
    Screen.text(x, y, utf8("under the Segger's Friendly License, FSL"), font, SYS_TEXT_C);
    y += h;
    Screen.text(x, y, utf8("with grateful thanks to SEGGER team"), font, SYS_TEXT_C);
#endif // DBcg50


#if KBD_H3_6
    snprintf(buff, sizeof(buff), "Horizontal keyboard 49keys, %s", keymap_name);
#elif DBcg50
    // fx-CG50 : DB48x memory and extra RAM used (fonts, file cache)
    snprintf(buff, sizeof(buff), "Casio CG50, db48x %dKb, ext ram %uKb",
             DB_MEM_SIZE, (unsigned) cg_xram_kb());
#elif KBD_CASIO_50
    snprintf(buff, sizeof(buff), "Casio Graph keyboard 50keys");
#else
    snprintf(buff, sizeof(buff), "Vertical keyboard 43keys, %s", keymap_name);
#endif
    y += h +10;
    x2 = Screen.text( 5, y, utf8(buff), font, SYS_TEXT_C);

#if SHARP_27_400x240 
    snprintf(buff, sizeof(buff), "Sharp 2.7'' %dx%d, 170dpi", LCD_WIDTH, LCD_HEIGHT);
#elif SHARP_32_536x336 
    snprintf(buff, sizeof(buff), "Sharp 3.2'' %dx%d, 200dpi", LCD_WIDTH, LCD_HEIGHT);
#elif TFT_LTDC 
    snprintf(buff, sizeof(buff), "LTDC VGA 3.5'' %dx%d, 230dpi", LCD_WIDTH, LCD_HEIGHT);
#endif
#if !DBcg50
    Screen.text( 10 + x2, y, utf8(buff), font, SYS_TEXT_C);    // same line as the keyboard
    y += h ;
    x2 = Screen.text(5, y, utf8("IP over USB, SNTP, FTP server : usb.local (Admin,Secret) "), font, SYS_TEXT_C);
#endif // !DBcg50
    y += h +5;
    for (uint i = 0; i < 2; i++)
        x2 = Screen.text(5+i, y, utf8(HARD_NAME ""), font, SYS_TEXT_C);
#if DBcg50
    // Memory sizes on the line above (Casio CG50, db48x, ext ram)
    snprintf(buff, sizeof(buff), "_v%s_%s, %3dMhz by d212", HARD_VERSION, OPTILEVEL, dbx_cpu_clock_hz()/1000000);
#else // !DBcg50
    snprintf(buff, sizeof(buff), "_V%s_%s, %3dMhz, %3dKb by d212", HARD_VERSION, OPTILEVEL, dbx_cpu_clock_hz()/1000000, DB_MEM_SIZE);
#endif // DBcg50
//    y += h+5;
    x2 = Screen.text( x2, y, utf8(buff), font, SYS_TEXT_C);

#if DBcg50
    y += h;                             // 224 rows : right after the board line
#else // !DBcg50
    y = LCD_H / 2 + 30;
#endif // DBcg50
    for (uint i = 0; i < 2; i++)
        x2 = Screen.text(x+i, y, utf8(PROGRAM_NAME " "), font, SYS_TEXT_C);
    Screen.text(x2, y, utf8("v" PROGRAM_VERSION " © 2024 C. de Dinechin"), font, SYS_TEXT_C);
    y += h;
    Screen.text(x, y, utf8("A modern implementation of RPL, and"), font, SYS_TEXT_C);
    y += h;
    Screen.text(x, y, utf8("a tribute to Bill Hewlett and Dave Packard"), font, SYS_TEXT_C);

    y += 3 * h / 2;
    Screen.text(x, y, utf8("    Press EXIT key to continue..."), font, SYS_TEXT_C);
    lcd_forced_refresh();
    wait_for_key_press();
}


static bool state_save_variable(object_p name, object_p obj, void *renderer_ptr)
// ----------------------------------------------------------------------------
//   Emit Object 'Name' STO for each object in the top level directory
// ----------------------------------------------------------------------------
{
    renderer &r = *((renderer *) renderer_ptr);

    object_g  n = name;
    object_g  o = obj;

    o->render(r);
    r.put("\n'");
    n->render(r);
    r.put("' STO\n\n");
    return true;
}


static int state_save_callback(cstring fpath, cstring fname, void *)
// ----------------------------------------------------------------------------
//   Callback when a file is selected
// ----------------------------------------------------------------------------
{
    // Display the name of the file being saved
//    ui.draw_message("Saving state...", fname);
    ui.draw_message("Saving state...", fpath);

    // Open save file name
    file prog(fpath, file::WRITING);
    if (!prog.valid())
    {
        ui.draw_message("State save failed", prog.error(), fpath);
        wait_for_key_press();
        return 1;
    }

    // Always render things to disk using default settings
    // See also what depends on "raw" (r.file_save()) in renderers
    renderer render(prog);
    settings saved = Settings;
    Settings = settings();
    Settings.FancyExponent(false);
    Settings.StandardExponent(1);
    Settings.MantissaSpacing(0);
    Settings.BasedSpacing(0);
    Settings.FractionSpacing(0);
    Settings.DisplayDigits(DB48X_MAXDIGITS);
    Settings.MinimumSignificantDigits(DB48X_MAXDIGITS);

    // Save global variables
    gcp<directory> home = rt.homedir();
    home->enumerate(state_save_variable, &render);

    // Save the stack
    uint depth = rt.depth();
    while (depth > 0)
    {
        depth--;
        object_p obj = rt.stack(depth);
        obj->render(render);
        render.put('\n');
    }

    // Save current settings
    saved.save(render);

    // Write the current path
    if (list_p path = directory::path(object::ID_block))
    {
        path->render(render);
        render.put('\n');
    }

    // Restore the settings we had
    Settings = saved;

    // Store the state file name so that we automatically reload it
    set_reset_state_file(fpath);

    return MRET_EXIT;
}

extern char StName[256];


static bool danger_will_robinson(cstring header,
                                 cstring msg1 = nullptr,
                                 cstring msg2 = nullptr,
                                 cstring msg3 = nullptr,
                                 cstring msg4 = nullptr,
                                 cstring msg5 = nullptr)
// ----------------------------------------------------------------------------
//  Warn user about the possibility to lose calculator state
// ----------------------------------------------------------------------------
{
    utf8 msgs[] =
    {
        utf8(msg1), utf8(msg2), utf8(msg3), utf8(msg4), utf8(msg5),
        utf8(""),
        utf8("Press [ENTER] to confirm, [EXIT] to cancel.")
    };

    ui.draw_message(utf8(header), sizeof(msgs)/sizeof(*msgs), msgs);

    while (true)
    {
        int key = wait_for_key_press();         // 0 : auto-off timeout
        if (key == 0 || IS_EXIT_KEY(key) || is_menu_auto_off())
            return false;
        if ( key == KEY_ENTER )
            return true; // Proceed with reset
    }
}


// DBxxxx : mesure du temps de chargement d'un etat, par phase
extern uint32_t dbx_fs_opens, dbx_fs_reads;   // file_mod.cc

struct dbx_load_meter
{
    uint32_t t0, t, o, r;
    dbx_load_meter() : t0(sys_current_ms()), t(t0),
                       o(dbx_fs_opens), r(dbx_fs_reads) {}
    void step(const char *phase)
    {
        RTT_vprintf_cr_time("State load %-8s %6u ms  opens %4u  reads %8u",
                            phase, (uint) sys_ellapsed_ms(t),
                            (uint) (dbx_fs_opens - o),
                            (uint) (dbx_fs_reads - r));
        t = sys_current_ms();
        o = dbx_fs_opens;
        r = dbx_fs_reads;
    }
    ~dbx_load_meter()
    {
        RTT_vprintf_cr_time("State load total    %6u ms",
                            (uint) sys_ellapsed_ms(t0));
    }
};


int state_load_callback(cstring path, cstring name, void *merge)
// ----------------------------------------------------------------------------
//   Callback when a file is selected for loading
// ----------------------------------------------------------------------------
{
    if (!merge)
    {
        // Check before erasing state
       if (!danger_will_robinson("Loading DB48X state",

                                  "You are about to erase the current",
                                  "calculator state to replace it with",
                                  "a new one",
                                  "",
                                  "WARNING: Current state will be lost"))
            return 0;

        // Clear the state
        rt.reset();
        Settings = settings();
        load_saved_keymap();
    }

    // DBxxxx : mesure a partir d'ici (apres la confirmation)
    dbx_load_meter meter;

    // Display the name of the file being loaded
    ui.draw_message(merge ? "Merge state" : "Load state",
                    "Loading state...", path);

    // Store the state file name
    {
        file prog(path, file::READING);
        if (!prog.valid())
        {

            ui.draw_message("State load failed", prog.error(), path);
#if DBh743
            wait_for_key_press();
#endif    
            return 1;
        }
        if (!merge)
            set_reset_state_file(path);

        // Loop on the input file and process it as if it was being typed
        size_t bytes = 0;
        rt.clear();

        for (unicode c = prog.get(); c; c = prog.get())
        {
            byte buffer[4];
            size_t count = utf8_encode(c, buffer);
            rt.insert(bytes, buffer, count);
            bytes += count;
        }
        meter.step("read");
    }

    // End of file: execute the command we typed
    size_t edlen = rt.editing();
    if (edlen)
    {
        text_g edstr = rt.close_editor( false);
        meter.step("editor");
        if (edstr)
        {
            // Need to re-fetch editor length after text conversion
            gcutf8 editor = edstr->value(&edlen);
            bool dc = Settings.DecimalComma();
            Settings.DecimalComma(false);
            bool store_at_end = Settings.StoreAtEnd();
            Settings.StoreAtEnd(true);
            program_g cmds = program::parse(editor, edlen);
            meter.step("parse");
            Settings.DecimalComma(dc);
            if (cmds)
            {
                // We successfully parsed the line
                rt.clear();
                object::result exec = settings_restore(cmds, edstr);
                meter.step("run");
                Settings.StoreAtEnd(store_at_end);
                if (exec != object::OK)
                {
                    ui.draw_error();
                    return 1;
                }

                // Clone all objects on the stack so that we can purge
                // the command-line above.
                rt.clone_stack();
                meter.step("clone");
            }
            else
            {
                utf8 pos = rt.source();
                utf8 ed = editor;

                Settings.StoreAtEnd(store_at_end);
                if (!rt.error())
                    rt.syntax_error();
                beep(3300, 100);
                if (pos >= editor && pos <= ed + edlen)
                    ui.cursor_position(pos - ed);
                if (!rt.edit(ed, edlen))
                    ui.cursor_position(0);

                return 1;
            }
        }
        else
        {
            rt.out_of_memory_error();
            return 1;
        }
    }


    // Exit with success
    return MRET_EXIT;
}


static bool is_valid_state_file(cstring filename)
// ----------------------------------------------------------------------------
//   Check if we have a valid DB48X state (to avoid touching DM42/DM32 states)
// ----------------------------------------------------------------------------
//   We accept both .48s and .48S
{
    if (cstring ext = file::extension(filename))
        return
            ext[1] == '4' && ext[2] == '8' && tolower(ext[3]) == 's'
            && !ext[4];
    return false;
}



cstring state_name()
// ----------------------------------------------------------------------------
//    Return the state name as stored in the non-volatile memory
// ----------------------------------------------------------------------------
{
    cstring name = get_reset_state_file();
    if (is_valid_state_file(name))
    {
        name = file::basename(name);
        if (cstring ext = file::extension(name))
        {
            static char buffer[16];
            char *p = buffer;
            while (p < buffer+sizeof(buffer)-1 && name < ext)
                *p++ = *name++;
            *p = 0;
            return buffer;
        }
    }
// error about file name, return std name : DB48X
    return PROGRAM_NAME;
}


#if   (SIMULATOR )
int       ui_wrap_io(file_sel_fn callback,
                     const char *path,
                     void       *data,
                     bool        writing);

#else

int ui_wrap_io(file_sel_fn callback,
               const char *path,
               void       *data,
               bool        writing)
// ----------------------------------------------------------------------------
//   On hardware, we simply compute the name from the path
// ----------------------------------------------------------------------------
{
    cstring name = path;
    for (cstring p = path; *p; p++)
        if (*p == '/' || *p == '\\')
            name = p + 1;
    return callback(path, name, data);
}


#endif // SIMULATOR




bool load_state_file(cstring path)
// ----------------------------------------------------------------------------
//   Load the state file directly 
//   used in main, load_system_state();
// ----------------------------------------------------------------------------
{
    return ui_wrap_io(state_load_callback, path, (void *) 1, false) == MRET_EXIT;
}


bool save_state_file(cstring path)
// ----------------------------------------------------------------------------
//   Save the state file directly
// ----------------------------------------------------------------------------
{
    return ui_wrap_io(state_save_callback, path, (void *) 1, true) == MRET_EXIT;
}


bool load_system_state()
// ----------------------------------------------------------------------------
//   Load the default system state file
// ----------------------------------------------------------------------------
{
    if (Check_Disk())
    {
        // Try to load the state file, but only if it has the right
        // extension. This is necessary, because get_reset_state_file() could
        // legitimately return a .f42 file if we just switched from DM42.
        char *state = get_reset_state_file();
        if (is_valid_state_file(state))
            return load_state_file(state);
    }
    return false;
}


bool save_system_state()
// ----------------------------------------------------------------------------
//   Save the default system state file
// ----------------------------------------------------------------------------
{
    if (Check_Disk())
    {
        // Try to save the state file, but only if it has the right
        // extension. This is necessary, because get_reset_state_file() could
        // legitimately return a .f42 file if we just switched from DM42.
        char *state = get_reset_state_file();
        if (!is_valid_state_file(state))
        {
            // Pas de nom valide (ex : apres CleanState) : nom par defaut
            strncpy(StName, "/state/State1.48s", 255);
            StName[255] = 0;
            set_reset_state_file(StName);
            state = StName;
        }
        return save_state_file(state);
    }
    return false;
}


void power_off(bool offimg)
// ----------------------------------------------------------------------------
//   Power off the calculator
// ----------------------------------------------------------------------------
{
   RTT_vprintf_cr_time( "Power Off, sysmenu.cc");
//   SET_ST(STAT_PGM_END);
   dbx_request_power_off();     // ex OS_TASKEVENT_Set( &TKBD, EV_KPo_ReqPOff)
}


void system_setup()
// ----------------------------------------------------------------------------
//   Commande SystemSetup (shift+0, menu System) : affiche About
// ----------------------------------------------------------------------------
{
    about_dialog();
    redraw_lcd(true);
}


static int state_name_increment(char *name, size_t cap)
// ----------------------------------------------------------------------------
//   Nom suivant pour SaveUpV. Retour : 1 = incremente, 0 = inchange, -1 = trop long
// ----------------------------------------------------------------------------
//   StateV1 -> StateV2, StateV9 -> StateV10, StateV09 -> StateV10
//   StateV1a -> StateV1b ... StateV1z -> StateV1aa, StateV1az -> StateV1ba
//   (lettres minuscules incrementees seulement si un chiffre les precede)
//   State, STATE, StateV1A... -> inchange
{
    size_t len = strlen(name);
    if (!len)
        return 0;

    if (name[len-1] >= '0' && name[len-1] <= '9')
    {
        // Chiffres : increment decimal avec retenue, largeur conservee
        size_t start = len;
        while (start > 0 && name[start-1] >= '0' && name[start-1] <= '9')
            start--;
        for (size_t i = len; i > start; i--)
        {
            if (name[i-1] != '9')
            {
                name[i-1]++;
                return 1;
            }
            name[i-1] = '0';
        }
        if (len + 1 >= cap)             // 99 -> 100
            return -1;
        memmove(name + start + 1, name + start, len - start + 1);
        name[start] = '1';
        return 1;
    }

    if (name[len-1] >= 'a' && name[len-1] <= 'z')
    {
        // Lettres minuscules apres un chiffre : a..z, aa..az, ba.. (base 26)
        size_t start = len;
        while (start > 0 && name[start-1] >= 'a' && name[start-1] <= 'z')
            start--;
        if (start == 0 || name[start-1] < '0' || name[start-1] > '9')
            return 0;                   // pas de chiffre devant : inchange
        for (size_t i = len; i > start; i--)
        {
            if (name[i-1] != 'z')
            {
                name[i-1]++;
                return 1;
            }
            name[i-1] = 'a';
        }
        if (len + 1 >= cap)             // z -> aa, zz -> aaa
            return -1;
        name[len]   = 'a';
        name[len+1] = 0;
        return 1;
    }
    return 0;                           // autre fin : inchange
}


COMMAND_BODY(SaveUpV)
// ----------------------------------------------------------------------------
//   Sauve l'etat sous son nom, passe au nom suivant, sauve sous le nouveau nom
//   (nom sans compteur, ex "State" : simple sauvegarde)
// ----------------------------------------------------------------------------
{
    // 1. Sauvegarde sous le nom actuel (nom par defaut si aucun nom valide)
    if (!save_system_state())
    {
        rt.disk_io_error_error();
        return ERROR;
    }

    // 2. Nouveau nom : /state/<base>.<ext> -> /state/<base+1>.<ext>
    cstring path = get_reset_state_file();
    if (!is_valid_state_file(path))
    {
        rt.invalid_file_name_error();
        return ERROR;
    }
    char    buf[256];
    cstring slash = strrchr(path, '/');
    cstring base  = slash ? slash + 1 : path;
    cstring dot   = strrchr(base, '.');
    size_t  dlen  = size_t(base - path);                // "/state/"
    size_t  blen  = dot ? size_t(dot - base) : strlen(base);
    cstring ext   = dot ? dot : ".48S";
    char    name[128];
    if (blen >= sizeof(name))
        blen = sizeof(name) - 1;
    memcpy(name, base, blen);
    name[blen] = 0;
    int inc = state_name_increment(name, sizeof(name));
    if (inc == 0)
        return OK;                      // pas de compteur dans le nom : deja sauve
    if (inc < 0 || dlen + strlen(name) + strlen(ext) >= sizeof(buf))
    {
        rt.invalid_file_name_error();
        return ERROR;
    }
    snprintf(buf, sizeof(buf), "%.*s%s%s", int(dlen), path, name, ext);

    // 3. Changement de nom (comme SetStateName) puis sauvegarde
    strncpy(StName, buf, sizeof(StName) - 1);
    StName[sizeof(StName) - 1] = 0;
    set_reset_state_file(StName);
    if (!save_state_file(StName))
    {
        rt.disk_io_error_error();
        return ERROR;
    }
    return OK;
}


COMMAND_BODY(DeleteState)
// ----------------------------------------------------------------------------
//   Supprime du disque l'etat dont le nom est au sommet de la pile
// ----------------------------------------------------------------------------
//   "St3" -> /state/St3.48S ; un nom avec extension doit etre un fichier d'etat
//   (.48s / .48S). En cas d'erreur, le nom reste sur la pile.
{
    object_p obj = rt.stack(0);
    if (!obj)
        return ERROR;
    text_p txt = obj->as<text>();
    if (!txt)
    {
        rt.type_error();
        return ERROR;
    }
    size_t len  = 0;
    utf8   name = txt->value(&len);
    char   path[256];
    bool   hasExt = false;
    for (size_t i = 0; i < len; i++)
        if (name[i] == '.')
            hasExt = true;
    int n = snprintf(path, sizeof(path), "/state/%.*s%s",
                     int(len), cstring(name), hasExt ? "" : ".48S");
    if (!len || n <= 0 || size_t(n) >= sizeof(path) ||
        !is_valid_state_file(path))
    {
        rt.invalid_file_name_error();
        return ERROR;
    }
    if (!file::unlink(path))
    {
        rt.file_not_found_error();
        return ERROR;
    }
    rt.drop();
    return OK;
}


COMMAND_BODY(CleanState)
// ----------------------------------------------------------------------------
//   Repartir d'un etat vierge (ex menu DMCP State > Clean)
// ----------------------------------------------------------------------------
//   Le nom d'etat est efface puis la carte redemarre sans sauvegarder :
//   au demarrage, aucun etat n'est charge. A la prochaine extinction, l'etat
//   est sauve sous /state/State1.48s (cf save_system_state).
{
    if (danger_will_robinson("Clear DB48X state",
                             "You are about to reset the DB48X",
                             "program to factory state.",
                             "",
                             "WARNING: Current state will be lost"))
    {
        set_reset_state_file("");
        dbx_system_reset();
    }
    redraw_lcd(true);
    return OK;
}


COMMAND_BODY(FFormat)
// ----------------------------------------------------------------------------
//   Format the file system (all files lost), then restart without saving
// ----------------------------------------------------------------------------
//   The standard directories (config, data, help, library, state) are created
//   again by dbx_disk_format. The state is not saved : at start no state file
//   is loaded.
{
    if (danger_will_robinson("Format the flash disk",
                             "You are about to format the file system.",
                             "",
                             "WARNING: ALL files will be lost",
                             "(states, data, help, libraries)"))
    {
        ui.draw_message("Formatting the flash disk", "Please wait...");
        lcd_forced_refresh();
        if (dbx_disk_format() != 0)
        {
            rt.error("Format failed");
            return ERROR;
        }
        dbx_system_reset();
    }
    redraw_lcd(true);
    return OK;
}


COMMAND_BODY(HardReset){
    if (danger_will_robinson("Reset DB48X stm32",
                              "",
                              "You are about to reset the DB48X",
                              "",
                             ""))
    {
        // Reset statefile name for next load
//        set_reset_state_file("");

        // Reset the system to force new statefile load
        dbx_system_reset();     // ex OS_TASK_Delay(100); NVIC_SystemReset();
    }

    return OK;
}

