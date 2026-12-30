

#include "new_fcts.h"


#include "arithmetic.h"
#include "array.h"
#include "bignum.h"
#include "compare.h"
#include "conditionals.h"
#include "decimal.h"
#include "expression.h"
#include "fraction.h"
#include "integer.h"
#include "integrate.h"
#include "list.h"
#include "logical.h"
#include "polynomial.h"
#include "range.h"
#include "solve.h"
#include "tag.h"
#include "unit.h"
#include "variables.h"
#include "files.h"
#include "user_interface.h"

// PARTIE 2 : SEGGER_RTT.h retire, RTT_vprintf_xxx / dbx_read_temperature via l'API
#include "dbx_api.h"

// déclaration dans ids.tbl
// NAMED(testnfct, "Fct1")
// CMD(BL_increase)

extern char StName[256];




// todo

// [DBxxxx, About]  replace Setup, 2. About
void about_dialog();
void redraw_lcd(bool force);
COMMAND_BODY(About){
    about_dialog();
    redraw_lcd(true);
    return OK;
}

int state_load_callback(cstring path, cstring name, void *merge);

static bool state_file_exists(cstring path)
// ----------------------------------------------------------------------------
//   Check that a state file can be opened, else "File not found"
// ----------------------------------------------------------------------------
//   To be called before anything is changed: state_load_callback() clears the
//   state before it opens the file, and the next save would then replace the
//   current state file with an empty state
{
    file f(path, file::READING);
    if (f.valid())
        return true;
    if (!rt.error())
        rt.file_not_found_error();
    return false;
}


COMMAND_BODY(LoadState){
    object_p name = rt.stack(0);
    if (!name)
        return ERROR;
    id nty = name->type();
    if (ID_text!=nty)
        return ERROR;

    text_g n_name =   name->as_text();
     text_g nmg =   name->as_text();

    size_t len  = 0;
    utf8   path = n_name->value(&len);
    size_t extpos = len;
    while (extpos > 0 && path[extpos-1] != '.')
        extpos--;
    if (!extpos)
    {
        nmg = text_g(text::make( "/state/"))
            + text_g(n_name)
            + text_g(text::make("."))
            + text_g(text::make( "48S"));
    }   else
    {
        nmg = text_g(text::make( "/state/"))
            + text_g(n_name);   
    }
    len  = 0;
    utf8   n_utf8 = nmg->value(&len);
    char   file_path[256];              // StName stays the current state
    if (len && len < sizeof(file_path))
    {
        memcpy(file_path, n_utf8, len);
        file_path[len] = 0;
        if (!state_file_exists(file_path))
            return ERROR;               // the name stays on the stack
        rt.drop();
        int result=     state_load_callback( file_path, file_path, NULL);
        if ( MRET_EXIT == result) return OK;
    }
    return ERROR;
}



COMMAND_BODY(MergeState){
    bool merge = true;
    object_p name = rt.stack(0);
    if (!name)
        return ERROR;
    id nty = name->type();
    if (ID_text!=nty)
        return ERROR;

    text_g n_name =   name->as_text();
     text_g nmg =   name->as_text();

    size_t len  = 0;
    utf8   path = n_name->value(&len);
    size_t extpos = len;
    while (extpos > 0 && path[extpos-1] != '.')
        extpos--;
    if (!extpos)
    {
        nmg = text_g(text::make( "/state/"))
            + text_g(n_name)
            + text_g(text::make("."))
            + text_g(text::make( "48S"));
    }   else
    {
        nmg = text_g(text::make( "/state/"))
            + text_g(n_name);
    }


    len  = 0;
    utf8   n_utf8 = nmg->value(&len);
    char   file_path[256];              // StName stays the current state
    if (len && len < sizeof(file_path))
    {
        memcpy(file_path, n_utf8, len);
        file_path[len] = 0;
        if (!state_file_exists(file_path))
            return ERROR;               // the name stays on the stack
        rt.drop();
        int result=     state_load_callback( file_path, file_path, (void*)&merge);
        if ( MRET_EXIT == result) return OK;
    }
    return ERROR;
}

COMMAND_BODY(SetStateName){
    object_p name = rt.stack(0);
    if (!name)
        return ERROR;
    id nty = name->type();
    if (ID_text!=nty)
        return ERROR;

    rt.drop();
    text_g n_name =   name->as_text();
     text_g nmg =   name->as_text();

    size_t len  = 0;
    utf8   path = n_name->value(&len);
    size_t extpos = len;
    while (extpos > 0 && path[extpos-1] != '.')
        extpos--;
    if (!extpos)
    {
        nmg = text_g(text::make( "/state/"))
            + text_g(n_name)
            + text_g(text::make("."))
            + text_g(text::make( "48S"));
    }   else
    {
        nmg = text_g(text::make( "/state/"))
            + text_g(n_name);
    }


    len  = 0;
    utf8   n_utf8 = nmg->value(&len);
    if (len)
    {
        strncpy(StName, (cstring)n_utf8, len);
        StName[len] = 0;
        file kcfg("state/state.cfg", file::WRITING);
        if (kcfg.valid())
            kcfg.write(StName, strlen(StName));
//      ui.draw_message((cstring)n_utf8);
    }
//  OS_TASK_Delay_ms(5000);     // 
    return OK;
}




// déclaration dans command.h
// COMMAND_DECLARE(BL_increase,-1);   
COMMAND_BODY(BL_increase){
   return OK;
}

COMMAND_BODY(BL_decrease){
   return OK;
}



/*
COMMAND_BODY(BatteryVoltage)
// ----------------------------------------------------------------------------
//   Return the current battery voltage, e.g. for custom headers
// ----------------------------------------------------------------------------
{
    int vdd = get_vbat();
    program::battery_voltage = vdd;
    if (algebraic_g value = integer::make(vdd))
        if (algebraic_g sym = +symbol::make("mV"))
            if (algebraic_p uvalue = unit::make(value, sym))
                if (rt.push(uvalue))
                    return OK;
    return ERROR;
}


hwfloat::make(float(x));
hwdouble::make(double(x));
*/

static int stlist_add(const char *name, uint32_t size, void *ctx)
// ----------------------------------------------------------------------------
//   Rappel de dbx_dir_list : pousse le nom sans extension sur la pile RPL
// ----------------------------------------------------------------------------
{
    (void) size;
    size_t      len = strlen(name);
    const char *dot = strrchr(name, '.');
    if (dot)
        len = size_t(dot - name);
    text_g t = text::make(name, len);
    if (!t || !rt.push(+t))
    {
        *(bool *) ctx = false;
        return 1;                       // arreter la lecture du repertoire
    }
    return 0;
}


static list_p stlist_make()
// ----------------------------------------------------------------------------
//   Liste des noms d'etats (fichiers /state/*.48S), sans extension
// ----------------------------------------------------------------------------
{
    stack_depth_restore sdr;            // retire les noms de la pile en sortie
    bool ok = true;
    int  n  = dbx_dir_list("/state", ".48S", stlist_add, &ok);
    if (n < 0)
    {
        rt.path_not_found_error();
        return nullptr;
    }
    if (!ok)
        return nullptr;                 // erreur memoire deja signalee

    size_t   count = sdr.extra_depth();
    scribble scr;
    for (size_t i = count; i > 0; i--)  // rt.stack(0) = dernier pousse
        if (object_g obj = rt.stack(i - 1))
            if (!scr.append(obj))
                return nullptr;
    return list::make(object::ID_list, scr.scratch(), scr.growth());
}


COMMAND_BODY(StList)
// ----------------------------------------------------------------------------
//   { "St1" "St3" ... } : etats disponibles dans /state, tries par nom
// ----------------------------------------------------------------------------
{
    list_g list = stlist_make();
    if (!list)
        return ERROR;
    if (list_p sorted = list->sort())
        list = sorted;
    if (rt.push(+list))
        return OK;
    return ERROR;
}


// ============================================================================
//
//   File menu (shift .) : commands on the /data tree of the file system
//
// ============================================================================
//   The current data directory is used by "name" STO / RCL / PURGE
//   (variables.cc, files::make(dbx_data_dir())). It is kept without leading
//   '/', e.g. "data" or "data/prog/tests", and never goes above "data".

static char dbx_cwd[128] = "data";      // reset to /data at each start

const char *dbx_data_dir()
// ----------------------------------------------------------------------------
//   Current data directory, as used by files::make()
// ----------------------------------------------------------------------------
{
    return dbx_cwd;
}


static bool dbx_path_resolve(utf8 arg, size_t len, char *out, size_t size)
// ----------------------------------------------------------------------------
//   Build in out a path below "data" from arg : relative to the current
//   directory, or absolute when arg starts with "/data". "." and ".." are
//   handled, "" segments ignored (trailing '/' as shown by Ls is accepted).
//   Returns false (invalid path error raised) if the path leaves /data.
// ----------------------------------------------------------------------------
{
    size_t o = 0;
    size_t i = 0;
    if (len > 0 && (arg[0] == '/' || arg[0] == '\\'))
    {
        // Absolute : must start with /data (any case)
        bool data = len >= 5;
        for (size_t k = 0; data && k < 4; k++)
            data = (arg[k + 1] | 0x20) == byte("data"[k]);
        if (!data ||
            (len > 5 && arg[5] != '/' && arg[5] != '\\'))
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
            i++;                        // skip separator
        if (seg == 0 || (seg == 1 && arg[start] == '.'))
            continue;
        if (seg == 2 && arg[start] == '.' && arg[start + 1] == '.')
        {
            char *slash = strrchr(out, '/');
            if (!slash)                 // already at "data"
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
//   Read the text at level 1 and resolve it as a /data path (see above)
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


static int ls_add(const char *name, uint32_t size, int is_dir, void *ctx)
// ----------------------------------------------------------------------------
//   Rappel de dbx_dir_entries : pousse "nom.ext" ou "repertoire/" sur la pile
// ----------------------------------------------------------------------------
{
    (void) size;
    size_t len = strlen(name);
    text_g t   = text::make(name, len);
    if (t && is_dir)
        t = t + text_g(text::make("/", 1));
    if (!t || !rt.push(+t))
    {
        *(bool *) ctx = false;
        return 1;                       // arreter la lecture du repertoire
    }
    return 0;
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
//   { "a.txt" "b.48s" "prog/" } : files (with extension) and directories
//   of the current data directory, sorted by name
// ----------------------------------------------------------------------------
{
    list_g list;
    {
        stack_depth_restore sdr;        // retire les noms de la pile en sortie
        bool ok = true;
        int  n  = dbx_dir_entries(dbx_cwd, ls_add, &ok);
        if (n < 0)
        {
            rt.path_not_found_error();
            return ERROR;
        }
        if (!ok)
            return ERROR;               // erreur memoire deja signalee

        size_t   count = sdr.extra_depth();
        scribble scr;
        for (size_t i = count; i > 0; i--)  // rt.stack(0) = dernier pousse
            if (object_g obj = rt.stack(i - 1))
                if (!scr.append(obj))
                    return ERROR;
        list = list::make(object::ID_list, scr.scratch(), scr.growth());
    }
    if (!list)
        return ERROR;
    if (list_p sorted = list->sort())
        list = sorted;
    if (rt.push(+list))
        return OK;
    return ERROR;
}


COMMAND_BODY(Cd)
// ----------------------------------------------------------------------------
//   "name" Cd : change the current data directory ("sub", "../x", "/data/x")
// ----------------------------------------------------------------------------
{
    char path[sizeof(dbx_cwd)];
    if (!dbx_path_arg(path, sizeof(path)))
        return ERROR;
    if (!dbx_is_dir(path))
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
//   Cd.. : go to the parent data directory (stays at /data)
// ----------------------------------------------------------------------------
{
    if (char *slash = strrchr(dbx_cwd, '/'))
        *slash = 0;
    return OK;
}


COMMAND_BODY(FMkDir)
// ----------------------------------------------------------------------------
//   "name" FMkDir (menu MkDir) : create a directory in the data tree
//   (MkDir is already the HP alias of CrDir, for variable directories)
// ----------------------------------------------------------------------------
{
    char path[sizeof(dbx_cwd)];
    if (!dbx_path_arg(path, sizeof(path)))
        return ERROR;
    if (dbx_is_dir(path))
    {
        rt.file_already_exists_error();
        return ERROR;
    }
    if (dbx_mkdir(path) != 0)
    {
        rt.path_not_found_error();      // parent absent, or name used by a file
        return ERROR;
    }
    rt.drop();
    return OK;
}


COMMAND_BODY(FRmDir)
// ----------------------------------------------------------------------------
//   "name" FRmDir (menu RmDir) : remove an empty directory of the data tree
//   (RmDir is already the HP alias of PgDir, for variable directories)
// ----------------------------------------------------------------------------
{
    char path[sizeof(dbx_cwd)];
    if (!dbx_path_arg(path, sizeof(path)))
        return ERROR;
    if (!dbx_is_dir(path))
    {
        rt.path_not_found_error();
        return ERROR;
    }
    if (strncmp(dbx_cwd, path, strlen(path)) == 0 &&
        (dbx_cwd[strlen(path)] == 0 || dbx_cwd[strlen(path)] == '/'))
    {
        rt.purge_active_directory_error();  // current directory or a parent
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


static object::result dbx_push_kib(uint32_t kb)
// ----------------------------------------------------------------------------
//   Push kb as a value with unit KiB (e.g. 12_KiB)
// ----------------------------------------------------------------------------
{
    if (algebraic_g value = integer::make(kb))
        if (algebraic_g sym = +symbol::make("KiB"))
            if (algebraic_p uvalue = unit::make(value, sym))
                if (rt.push(uvalue))
                    return object::OK;
    return object::ERROR;
}


COMMAND_BODY(DiskFree)
// ----------------------------------------------------------------------------
//   Free space of the file system (default volume), in KiB
// ----------------------------------------------------------------------------
{
    return dbx_push_kib(dbx_disk_free_kb());
}


COMMAND_BODY(DiskSize)
// ----------------------------------------------------------------------------
//   Total size of the file system (default volume), in KiB
// ----------------------------------------------------------------------------
{
    return dbx_push_kib(dbx_disk_size_kb());
}


COMMAND_BODY(FlashId)
// ----------------------------------------------------------------------------
//   "MT25QL128 128 Mbit" : NOR name when known (else JEDEC ID "20 BA 18")
//   followed by the size read in the SFDP table ("no SFDP" if absent),
//   values read once after reset
// ----------------------------------------------------------------------------
{
    uint8_t  id[3] = { 0 };
    uint32_t mbit  = 0;
    char     buf[48];

    if (dbx_flash_id(id, &mbit) != 0)
    {
        rt.error("Flash ID read error");
        return ERROR;
    }
    char        idtxt[12];
    const char *name = dbx_flash_name();
    if (!name)
    {
        snprintf(idtxt, sizeof(idtxt), "%02X %02X %02X", id[0], id[1], id[2]);
        name = idtxt;
    }
    if (mbit)
        snprintf(buf, sizeof(buf), "%s %u Mbit", name, (unsigned) mbit);
    else
        snprintf(buf, sizeof(buf), "%s no SFDP", name);
    text_g txt = text::make(buf, strlen(buf));
    if (txt && rt.push(+txt))
        return OK;
    return ERROR;
}


COMMAND_BODY(Temp)
// ----------------------------------------------------------------------------
//   Return the current temperature, read from th rv-3032
// ----------------------------------------------------------------------------
{
    int32_t temperature;
    dbx_read_temperature(&temperature); // ex RV3032_ReadTemp (BSP)

    if (algebraic_g value = decimal::make(temperature, -1))
        if (algebraic_g sym = +symbol::make("°C"))
            if (algebraic_p uvalue = unit::make(value, sym))
                if (rt.push(uvalue))
                    return OK;
    return ERROR;
}



algebraic_p testnfct::evaluate(id op, algebraic_g args[], uint arity)
{

 algebraic_g &a = args[0];  

    algebraic_g &b = args[1];  
      
    // Create 1.5 constant  
    algebraic_g one_point_five = decimal::make(15, -1);  // 15 * 10^-1 = 1.5  
      

//
double d = 1.1;


    // Compute 1.5 * a  
    algebraic_g result = one_point_five * a;  
      
    // Subtract b  
    result = result - b;  
      
    return result;  
}

/*


            if (algebraic_g alg = value->as_algebraic())
                if (algebraic_g uobj = unit::simple(alg, uname))

if (algebraic::hwfp_promotion(aa))  
{  
    if (hwfloat_p hf = aa->as<hwfloat>())  
        d = hf->as_double();  
    else if (hwdouble_p hd = aa->as<hwdouble>())  
        d = hd->as_double();  
}  else
    {  
        rt.type_error();  
        return nullptr;  
    }  
    d*=1000.;
RTT_vprintf_cr_time("Fct1 d=%d", int32_t (d));



algebraic_p testnfct_old::evaluate(id op, algebraic_g args[], uint arity)
{

// Get the list argument  
    list_p lst = args[0]->as<list>();  
    if (!lst || lst->size() != 3)  
    {  
        rt.type_error();  
        return nullptr;  
    }  
  
    // Extract elements from list  
    object_p obj0 = lst->at(0);  
    object_p obj1 = lst->at(1);  
    object_p obj2 = lst->at(2);  
  
    // Validate types  
        if (text_p tobj = obj0->as<text>())
        {
               
        }
        else
        {
            rt.type_error();
            return nullptr; 
        }
    if ( !obj1->is_integer() || !obj2->is_real())  
    {  
        rt.type_error();  
        return nullptr;  
    }  
double d = 1.1;

    // Convert to appropriate types  
    text_p str = text_p(obj0);  
    integer_p int_val = integer_p(obj1);  
    algebraic_p float_val = algebraic_p(obj2);  
algebraic_g guarded = float_val; 

// Option 1: Promote to hardware FP and extract  
if (algebraic::hwfp_promotion(guarded))  
{  
    if (hwfloat_p hf = guarded->as<hwfloat>())  
        d = hf->as_double();  
    else if (hwdouble_p hd = guarded->as<hwdouble>())  
        d = hd->as_double();  
}  
// Option 2: If it's a decimal, convert directly  
else if (decimal_p dec = guarded->as<decimal>())  
{  
    d = dec->to_double();  
}  
else  
{  
    rt.type_error();  
    return nullptr; // or handle error  
}
  
      
hwfloat_p hf = hwfloat::make(static_cast<float>(d*2.1));

    return hf;  

}
*/