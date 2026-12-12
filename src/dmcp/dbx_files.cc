// ****************************************************************************
//  dbx_files.cc                                                  DB48X project
// ****************************************************************************
//
//   File Description:
//
//     State and file commands of the STM32 (DBxxxx) version, for the menus
//     Modes > State and File (shift .): StLoad, StList, StSaveUpV, Pwd, Cd,
//     Ls... Same behaviour as db48x/new_fcts.cpp and db48x/sysmenu.cc of the
//     STM32 project, for the platforms without DBxxxx (simulator, fx-CG50)
//     through the directory functions of dbx_api.h.
//
// ****************************************************************************

#if DBX_FILES && !DBxxxx

#include "command.h"
#include "file.h"
#include "integer.h"
#include "list.h"
#include "runtime.h"
#include "symbol.h"
#include "sysmenu.h"
#include "text.h"
#include "unit.h"
#include "user_interface.h"

#include "dbx_api.h"

#include <stdio.h>
#include <string.h>

// sysmenu.cc (DBX_FILES)
bool dbx_is_state_file(cstring path);
bool dbx_state_load(cstring path, bool merge);
bool dbx_state_save(cstring path);
bool dbx_state_clean();

// Default state name when there is none (as save_system_state on the STM32)
static const char DEFAULT_STATE[] = "state/State1.48S";


static bool state_file_exists(cstring path)
// ----------------------------------------------------------------------------
//   Check that a file can be opened
// ----------------------------------------------------------------------------
{
    dbx_file_t f;
    if (dbx_fopen(path, "r", &f) != 0)
        return false;
    dbx_fclose(f);
    return true;
}


static bool make_data_dir()
// ----------------------------------------------------------------------------
//   The /data directory, created at first use
// ----------------------------------------------------------------------------
{
    return dbx_is_dir("data") || dbx_mkdir("data") == 0;
}



// ============================================================================
//
//   States: state/<name>.48S
//
// ============================================================================

static bool state_path_arg(char *out, size_t size)
// ----------------------------------------------------------------------------
//   Level 1 text "St3" -> "state/St3.48S" ("St3.48s" keeps its extension)
// ----------------------------------------------------------------------------
{
    object_p obj = rt.stack(0);
    if (!obj)
        return false;
    text_p txt = obj->as<text>();
    if (!txt)
    {
        rt.type_error();
        return false;
    }
    size_t len  = 0;
    utf8   name = txt->value(&len);
    bool   ext  = false;
    for (size_t i = 0; i < len; i++)
        if (name[i] == '.')
            ext = true;
    int n = snprintf(out, size, "state/%.*s%s",
                     int(len), cstring(name), ext ? "" : ".48S");
    if (!len || n <= 0 || size_t(n) >= size || !dbx_is_state_file(out))
    {
        rt.invalid_file_name_error();
        return false;
    }
    return true;
}


COMMAND_BODY(LoadState)
// ----------------------------------------------------------------------------
//   "St3" StLoad : replace the state with state/St3.48S
// ----------------------------------------------------------------------------
{
    char path[128];
    if (!state_path_arg(path, sizeof(path)))
        return ERROR;
    if (!state_file_exists(path))
    {
        rt.file_not_found_error();
        return ERROR;
    }
    rt.drop();
    if (!dbx_state_load(path, false))
        return ERROR;
    ui.menu(nullptr);
    redraw_lcd(true);
    return OK;
}


COMMAND_BODY(MergeState)
// ----------------------------------------------------------------------------
//   "St3" StMerge : add state/St3.48S to the current state
// ----------------------------------------------------------------------------
{
    char path[128];
    if (!state_path_arg(path, sizeof(path)))
        return ERROR;
    if (!state_file_exists(path))
    {
        rt.file_not_found_error();
        return ERROR;
    }
    rt.drop();
    return dbx_state_load(path, true) ? OK : ERROR;
}


COMMAND_BODY(SetStateName)
// ----------------------------------------------------------------------------
//   "St3" StSetName : next saves go to state/St3.48S
// ----------------------------------------------------------------------------
{
    char path[128];
    if (!state_path_arg(path, sizeof(path)))
        return ERROR;
    rt.drop();
    set_reset_state_file(path);
    return OK;
}


static bool save_current_state()
// ----------------------------------------------------------------------------
//   Save under the current state name, the default name if there is none
// ----------------------------------------------------------------------------
{
    cstring path = get_reset_state_file();
    if (!dbx_is_state_file(path))
    {
        set_reset_state_file(DEFAULT_STATE);
        path = get_reset_state_file();
    }
    return dbx_state_save(path);
}


static int state_name_increment(char *name, size_t cap)
// ----------------------------------------------------------------------------
//   Next name for SaveUpV: 1 = incremented, 0 = unchanged, -1 = too long
// ----------------------------------------------------------------------------
//   StateV1 -> StateV2, StateV9 -> StateV10, StateV09 -> StateV10
//   StateV1a -> StateV1b ... StateV1z -> StateV1aa, StateV1az -> StateV1ba
//   (lower case letters only after a digit). State, StateV1A: unchanged
{
    size_t len = strlen(name);
    if (!len)
        return 0;

    if (name[len-1] >= '0' && name[len-1] <= '9')
    {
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
        if (len + 1 >= cap)
            return -1;
        memmove(name + start + 1, name + start, len - start + 1);
        name[start] = '1';
        return 1;
    }

    if (name[len-1] >= 'a' && name[len-1] <= 'z')
    {
        size_t start = len;
        while (start > 0 && name[start-1] >= 'a' && name[start-1] <= 'z')
            start--;
        if (start == 0 || name[start-1] < '0' || name[start-1] > '9')
            return 0;
        for (size_t i = len; i > start; i--)
        {
            if (name[i-1] != 'z')
            {
                name[i-1]++;
                return 1;
            }
            name[i-1] = 'a';
        }
        if (len + 1 >= cap)
            return -1;
        name[len]   = 'a';
        name[len+1] = 0;
        return 1;
    }
    return 0;
}


COMMAND_BODY(SaveUpV)
// ----------------------------------------------------------------------------
//   Save under the current name, go to the next name, save again
// ----------------------------------------------------------------------------
{
    if (!save_current_state())
    {
        rt.disk_io_error_error();
        return ERROR;
    }

    cstring path  = get_reset_state_file();
    cstring slash = strrchr(path, '/');
    cstring base  = slash ? slash + 1 : path;
    cstring dot   = strrchr(base, '.');
    size_t  dlen  = size_t(base - path);
    size_t  blen  = dot ? size_t(dot - base) : strlen(base);
    cstring ext   = dot ? dot : ".48S";
    char    name[64];
    if (blen >= sizeof(name))
        blen = sizeof(name) - 1;
    memcpy(name, base, blen);
    name[blen] = 0;

    int inc = state_name_increment(name, sizeof(name));
    if (inc == 0)
        return OK;                      // No counter in the name: saved
    char buf[128];
    if (inc < 0 ||
        dlen + strlen(name) + strlen(ext) >= sizeof(buf))
    {
        rt.invalid_file_name_error();
        return ERROR;
    }
    snprintf(buf, sizeof(buf), "%.*s%s%s", int(dlen), path, name, ext);
    set_reset_state_file(buf);
    if (!dbx_state_save(buf))
    {
        rt.disk_io_error_error();
        return ERROR;
    }
    return OK;
}


COMMAND_BODY(DeleteState)
// ----------------------------------------------------------------------------
//   "St3" StDelete : delete state/St3.48S (name left on error)
// ----------------------------------------------------------------------------
{
    char path[128];
    if (!state_path_arg(path, sizeof(path)))
        return ERROR;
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
//   Start again from a clean state (after confirmation)
// ----------------------------------------------------------------------------
{
    dbx_state_clean();
    ui.menu(nullptr);
    redraw_lcd(true);
    return OK;
}


struct names_ctx
// ----------------------------------------------------------------------------
//   What names_add pushes
// ----------------------------------------------------------------------------
{
    const char *ext;            // Extension of the files kept ("" : all)
    bool        strip_ext;      // Push names without their extension
    bool        dirs;           // Push directories as "name/"
    bool        ok;             // False after a memory error
};


static int names_add(const char *name, uint32_t, int is_dir, void *ctx)
// ----------------------------------------------------------------------------
//   dbx_dir_entries callback : push one name on the stack
// ----------------------------------------------------------------------------
{
    names_ctx *c = (names_ctx *) ctx;
    size_t len = strlen(name);
    if (is_dir)
    {
        if (!c->dirs)
            return 0;
    }
    else if (c->ext && *c->ext)
    {
        size_t e = strlen(c->ext);
        if (len <= e || strcasecmp(name + len - e, c->ext) != 0)
            return 0;
    }
    if (!is_dir && c->strip_ext)
        if (const char *dot = strrchr(name, '.'))
            len = size_t(dot - name);
    text_g t = text::make(name, len);
    if (t && is_dir)
        t = t + text_g(text::make("/", 1));
    if (!t || !rt.push(+t))
    {
        c->ok = false;
        return 1;                       // Stop reading the directory
    }
    return 0;
}


static list_p names_list(const char *dir, const char *ext,
                         bool strip_ext, bool dirs)
// ----------------------------------------------------------------------------
//   Sorted list of the names of a directory
// ----------------------------------------------------------------------------
{
    list_g result;
    {
        stack_depth_restore sdr;        // Names removed from the stack on exit
        names_ctx ctx = { ext, strip_ext, dirs, true };
        if (dbx_dir_entries(dir, names_add, &ctx) < 0)
        {
            rt.path_not_found_error();
            return nullptr;
        }
        if (!ctx.ok)
            return nullptr;
        size_t   depth = sdr.extra_depth();
        scribble scr;
        for (size_t i = depth; i > 0; i--)
            if (object_g obj = rt.stack(i - 1))
                if (!scr.append(obj))
                    return nullptr;
        result = list::make(object::ID_list, scr.scratch(), scr.growth());
    }
    if (result)
        if (list_p sorted = result->sort())
            result = sorted;
    return result;
}


COMMAND_BODY(StList)
// ----------------------------------------------------------------------------
//   { "St1" "St3" ... } : states of state/, sorted, without extension
// ----------------------------------------------------------------------------
{
    if (list_p list = names_list("state", ".48S", true, false))
        if (rt.push(list))
            return OK;
    return ERROR;
}



// ============================================================================
//
//   File menu (shift .): the /data tree, used by "name" STO / RCL / PURGE
//
// ============================================================================

static char dbx_cwd[128] = "data";      // Back to /data at each start


const char *dbx_data_dir()
// ----------------------------------------------------------------------------
//   Current data directory, as used by files::make()
// ----------------------------------------------------------------------------
{
    return dbx_cwd;
}


static bool dbx_path_resolve(utf8 arg, size_t len, char *out, size_t size)
// ----------------------------------------------------------------------------
//   Path below "data" from arg: relative, or absolute starting with /data
// ----------------------------------------------------------------------------
{
    size_t o = 0;
    size_t i = 0;
    if (len > 0 && (arg[0] == '/' || arg[0] == '\\'))
    {
        bool data = len >= 5;
        for (size_t k = 0; data && k < 4; k++)
            data = (arg[k + 1] | 0x20) == byte("data"[k]);
        if (!data || (len > 5 && arg[5] != '/' && arg[5] != '\\'))
        {
            rt.invalid_path_error();
            return false;
        }
        strcpy(out, "data");
        o = 4;
        i = 5;
    }
    else
    {
        o = strlen(dbx_cwd);
        if (o >= size)
            return false;
        memcpy(out, dbx_cwd, o + 1);
    }

    while (i < len)
    {
        size_t start = i;
        while (i < len && arg[i] != '/' && arg[i] != '\\')
            i++;
        size_t seg = i - start;
        if (i < len)
            i++;
        if (seg == 0 || (seg == 1 && arg[start] == '.'))
            continue;
        if (seg == 2 && arg[start] == '.' && arg[start + 1] == '.')
        {
            char *slash = strrchr(out, '/');
            if (!slash)
            {
                rt.invalid_path_error();
                return false;
            }
            *slash = 0;
            o = size_t(slash - out);
            continue;
        }
        if (o + 1 + seg >= size)
        {
            rt.file_name_too_long_error();
            return false;
        }
        out[o++] = '/';
        memcpy(out + o, arg + start, seg);
        o += seg;
        out[o] = 0;
    }
    return true;
}


static bool dbx_path_arg(char *out, size_t size)
// ----------------------------------------------------------------------------
//   Level 1 text resolved as a /data path
// ----------------------------------------------------------------------------
{
    object_p arg = rt.stack(0);
    if (!arg)
        return false;
    text_p txt = arg->as<text>();
    if (!txt)
    {
        rt.type_error();
        return false;
    }
    size_t len = 0;
    utf8   val = txt->value(&len);
    return dbx_path_resolve(val, len, out, size);
}


static bool is_dir(const char *path)
// ----------------------------------------------------------------------------
//   Directory of the storage memory
// ----------------------------------------------------------------------------
{
    return dbx_is_dir(path);
}


COMMAND_BODY(Pwd)
// ----------------------------------------------------------------------------
//   "/data/..." : current data directory
// ----------------------------------------------------------------------------
{
    text_g path = text_g(text::make("/", 1)) + text_g(text::make(dbx_cwd));
    if (path && rt.push(+path))
        return OK;
    return ERROR;
}


COMMAND_BODY(Ls)
// ----------------------------------------------------------------------------
//   { "a.txt" "prog/" } : files and directories of the data directory
// ----------------------------------------------------------------------------
{
    make_data_dir();
    if (list_p list = names_list(dbx_cwd, "", false, true))
        if (rt.push(list))
            return OK;
    return ERROR;
}


COMMAND_BODY(Cd)
// ----------------------------------------------------------------------------
//   "name" Cd : change the data directory ("sub", "../x", "/data/x")
// ----------------------------------------------------------------------------
{
    char path[sizeof(dbx_cwd)];
    if (!dbx_path_arg(path, sizeof(path)))
        return ERROR;
    if (!is_dir(path))
    {
        rt.path_not_found_error();
        return ERROR;
    }
    strcpy(dbx_cwd, path);
    rt.drop();
    return OK;
}


COMMAND_BODY(CdUp)
// ----------------------------------------------------------------------------
//   Cd.. : parent data directory (stays at /data)
// ----------------------------------------------------------------------------
{
    if (char *slash = strrchr(dbx_cwd, '/'))
        *slash = 0;
    return OK;
}


COMMAND_BODY(FMkDir)
// ----------------------------------------------------------------------------
//   "name" FMkDir (menu MkDir) : create a directory in the data tree
// ----------------------------------------------------------------------------
{
    char path[sizeof(dbx_cwd)];
    if (!dbx_path_arg(path, sizeof(path)))
        return ERROR;
    if (is_dir(path))
    {
        rt.file_already_exists_error();
        return ERROR;
    }
    if (!make_data_dir() || dbx_mkdir(path) != 0)
    {
        rt.path_not_found_error();
        return ERROR;
    }
    rt.drop();
    return OK;
}


COMMAND_BODY(FRmDir)
// ----------------------------------------------------------------------------
//   "name" FRmDir (menu RmDir) : remove an empty directory of the data tree
// ----------------------------------------------------------------------------
{
    char path[sizeof(dbx_cwd)];
    if (!dbx_path_arg(path, sizeof(path)))
        return ERROR;
    if (!is_dir(path))
    {
        rt.path_not_found_error();
        return ERROR;
    }
    size_t plen = strlen(path);
    if (strncmp(dbx_cwd, path, plen) == 0 &&
        (dbx_cwd[plen] == 0 || dbx_cwd[plen] == '/'))
    {
        rt.purge_active_directory_error();
        return ERROR;
    }
    if (dbx_rmdir(path) != 0)
    {
        rt.nonemtpy_directory_error();
        return ERROR;
    }
    rt.drop();
    return OK;
}


static object::result push_kib(uint32_t kb)
// ----------------------------------------------------------------------------
//   Push kb as a value with unit KiB (e.g. 12_KiB), 0 = not available
// ----------------------------------------------------------------------------
{
    if (!kb)
    {
        rt.unimplemented_error();
        return object::ERROR;
    }
    if (algebraic_g value = integer::make(kb))
        if (algebraic_g sym = +symbol::make("KiB"))
            if (algebraic_p uvalue = unit::make(value, sym))
                if (rt.push(uvalue))
                    return object::OK;
    return object::ERROR;
}


COMMAND_BODY(DiskFree)
// ----------------------------------------------------------------------------
//   Free space of the file system, in KiB
// ----------------------------------------------------------------------------
{
    return push_kib(dbx_disk_free_kb());
}


COMMAND_BODY(DiskSize)
// ----------------------------------------------------------------------------
//   Total size of the file system, in KiB
// ----------------------------------------------------------------------------
{
    return push_kib(dbx_disk_size_kb());
}

#endif // DBX_FILES && !DBxxxx
