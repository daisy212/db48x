// ****************************************************************************
//  settings.cc                                                   DB48X project
// ****************************************************************************
//
//   File Description:
//
//     Representation of settings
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

#include "settings.h"

#include "arithmetic.h"
#include "bignum.h"
#include "command.h"
#include "decimal.h"
#include "expression.h"
#include "font.h"
#include "functions.h"
#include "graphics.h"
#include "integer.h"
#include "menu.h"
#include "program.h"
#include "renderer.h"
#include "symbol.h"
#include "user_interface.h"
#include "variables.h"

#include <cstdarg>
#include <cstdlib>


RECORDER(settings,              16, "Settings");
RECORDER(settings_error,        16, "Errors during settings");

settings::settings() :
// ----------------------------------------------------------------------------
//    Initial values for all the settings
// ----------------------------------------------------------------------------
#define ID(id)
#define FLAG(Enable, Disable)
#define SETTING(Name,Low,High,Init)             Name##_bits(Init),
#define SETTING_BITS(Name,Type,Bits,Low,High,Init)
#include "ids.tbl"

    // Define the packed bits settings
#define ID(id)
#define FLAG(Enable, Disable)
#define SETTING(Name, Low, High, Init)
#define SETTING_BITS(Name,Type,Bits,Low,High,Init)   Name##_bits(Init - Low),
#include "ids.tbl"

    // Define the flags
#define ID(id)
#define FLAG(Enable, Disable)                   Enable##_bit(false),
#define SETTINGS(Name, Low, High, Init)
#define SETTING_BITS(Name,Type,Bits,Low,High,Init)
#include "ids.tbl"

        reserved(false)
{}


uint settings::hash() const
// ----------------------------------------------------------------------------
//   Compute a hash of the settings to see if value changed
// ----------------------------------------------------------------------------
{
    uint   result = 0;
    byte_p ptr    = byte_p(this);
    for (uint i = 0; i < sizeof(*this); i++)
        result = 0x1081 * result ^ ptr[i];
    return result;
}



// ============================================================================
//
//   Save the current settings to a renderer
//
// ============================================================================

static void format(settings UNUSED &s,
                   renderer        &out,
                   cstring          command,
                   object::id       value)
// ----------------------------------------------------------------------------
//   Print ids as commands
// ----------------------------------------------------------------------------
{
    out.printf("'%s' %s\n", command::fancy(value), command);
}


static void format(settings UNUSED &s,
                   renderer        &out,
                   cstring          command,
                   unsigned         value)
// ----------------------------------------------------------------------------
//   By default, we print values as integers
// ----------------------------------------------------------------------------
{
    out.printf("%u %s\n", value, command);
}


static void format(settings UNUSED &s,
                   renderer        &out,
                   cstring          command,
                   int              value)
// ----------------------------------------------------------------------------
//   By default, we print values as integers
// ----------------------------------------------------------------------------
{
    out.printf("%d %s\n", value, command);
}


static void format(settings UNUSED &s,
                   renderer        &out,
                   cstring          command,
                   ularge           value)
// ----------------------------------------------------------------------------
//   When we have 64-bit values, print them in hex (Foreground / Background)
// ----------------------------------------------------------------------------
{
    out.printf("16#%llX %s\n", value, command);
}


static void format(settings UNUSED &s, renderer &out, cstring command)
// ----------------------------------------------------------------------------
//   Case of SETTING_VALUE
// ----------------------------------------------------------------------------
{
    out.printf("%s\n", command);
}


static void format(settings &s, renderer &out, object::id type, cstring command)
// ----------------------------------------------------------------------------
//   Case of SETTING_ENUM
// ----------------------------------------------------------------------------
{
    switch (type)
    {
        // The FIX, SCI, ENG and SIG commands take an argument
    case object::ID_Fix:
    case object::ID_Sci:
    case object::ID_Eng:
    case object::ID_Sig:
        out.printf("%u %s\n", s.DisplayDigits(), command);
        break;
    default: out.printf("%s\n", command); break;
    }
}


void settings::save(renderer &out, bool show_defaults)
// ----------------------------------------------------------------------------
//   Save the current settings to the given renderer
// ----------------------------------------------------------------------------
{
    settings Defaults;

#define ID(id)

#define FLAG(Enable,Disable)                    \
    if (Enable())                               \
        out.put(#Enable "\n");                  \
    else if (show_defaults)                     \
        out.put(#Disable "\n");

#define SETTING(Name, Low, High, Init)                                  \
    if (Name() != Defaults.Name() || show_defaults)                     \
        format(*this, out, #Name, Name());

#define SETTING_VALUE(Name, Alias, Base, Value)                         \
    if (Base() == Value && (Value != Defaults.Base() || show_defaults)) \
        format(*this, out, #Name);                                      \
    else

#define SETTING_ENUM(Name, Alias, Base)                          \
    if (Base() == ID_##Name &&                                   \
        (ID_##Name != Defaults.Base() || show_defaults))         \
        format(*this, out, ID_##Name, #Name);                    \
    else

#include "ids.tbl"

    // Save the current menu
    if (menu_p menu = ui.menu())
    {
        // Menus numbered on the fly, like LibraryMenu00 or ConstantsMenu03,
        // are not commands: read back with the state, their name would land
        // on the stack. Save the menu they belong to instead.
        object::id mty = menu->type();
        if (mty >= object::ID_UnitMenu00 && mty <= object::ID_CharactersMenu99)
        {
            object::id parent =
                mty >= object::ID_CharactersMenu00 ? object::ID_CharactersMenu
              : mty >= object::ID_LibraryMenu00    ? object::ID_Library
              : mty >= object::ID_EquationsMenu00  ? object::ID_EquationsMenu
              : mty >= object::ID_ConstantsMenu00  ? object::ID_ConstantsMenu
              :                                      object::ID_UnitsMenu;
            object::static_object(parent)->render(out);
        }
        else
        {
            menu->render(out);
        }
        out.put('\n');
    }
}


settings::PrepareForProgramEvaluation::PrepareForProgramEvaluation()
// ----------------------------------------------------------------------------
//   Save settings in preparation for program evalution
// ----------------------------------------------------------------------------
    : saveLastArgs(false),
      saveProgramLastArg(false),
      saveLastStack(false),
      saveDebugOnError(false),
      saveStepping(program::stepping, 0),
      saveHalted(program::halted, false)
{
}



COMMAND_BODY(Modes)
// ----------------------------------------------------------------------------
//   Return a program that restores the current modes
// ----------------------------------------------------------------------------
{
    renderer modes;
    modes.put("«");
    Settings.save(modes);
    modes.put("»");

    size_t size = modes.size();
    gcutf8 code = modes.text();
    if (object_g program = object::parse(code, size))
        if (rt.push(program))
            return OK;
    return ERROR;
}


COMMAND_BODY(ResetModes)
// ----------------------------------------------------------------------------
//   Reset the default modes
// ----------------------------------------------------------------------------
{
    Settings = settings();
    ui.menu_refresh();
    return OK;
}



// ============================================================================
//
//    Font management
//
// ============================================================================

font_p settings::font(font_id size)
// ----------------------------------------------------------------------------
//   Return a font based on a font size
// ----------------------------------------------------------------------------
#if DBxxxx || DBX_FONTS
// DBxxxx : loaded font of that height, else nearest smaller (db48x/dbx_fonts.cc)
{
    return dbx_font(uint(size));
}
#else
{
    switch (size)
    {
    case EDITOR:        return ::EditorFont;
    case REDUCED:       return ::ReducedFont;
    default:
    case STACK:         return ::StackFont;
    case HELP:          return ::HelpFont;

    case LIB17:         return ::LibMonoFont10x17;
    case LIB18:         return ::LibMonoFont11x18;
    case LIB20:         return ::LibMonoFont12x20;
    case LIB22:         return ::LibMonoFont14x22;
    case LIB25:         return ::LibMonoFont17x25;
    case LIB28:         return ::LibMonoFont17x28;

    case SKR18:         return ::SkrMono13x18;
    case SKR24:         return ::SkrMono18x24;

    case FREE42:        return ::Free42Font;
    }
}
#endif // DBxxxx


font_p settings::cursor_font(font_id size)
// ----------------------------------------------------------------------------
//   Return a cursor font based on a font size
// ----------------------------------------------------------------------------
#if DBxxxx || DBX_FONTS
// DBxxxx : next smaller loaded font (db48x/dbx_fonts.cc)
{
    return dbx_font_cursor(uint(size));
}
#else
{
    switch (size)
    {
    case EDITOR:        return ::StackFont;
    default:
    case STACK:         return ::ReducedFont;
    case REDUCED:       return ::LibMonoFont14x22;
    case HELP:          return ::HelpFont;

    case LIB17:         return ::LibMonoFont10x17;
    case LIB18:         return ::LibMonoFont10x17;
    case LIB20:         return ::LibMonoFont11x18;
    case LIB22:         return ::LibMonoFont12x20;
    case LIB25:         return ::LibMonoFont14x22;
    case LIB28:         return ::LibMonoFont17x25;

    case SKR18:
    case SKR24:         return ::SkrMono13x18;

    case FREE42:        return ::Free42Font;
    }
}
#endif // DBxxxx


unicode settings::digit_separator(uint index)
// ----------------------------------------------------------------------------
//   Find the digit separator from
// ----------------------------------------------------------------------------
{
    static unicode sep[] = { SPACE_DEFAULT, ',', U'’', '_' };
    if (sep[index] == ',' && Settings.DecimalComma())
        return '.';
    return sep[index];
}



// ============================================================================
//
//   Setting a value in settings
//
// ============================================================================

template<>
ularge setting_value<ularge>(object_p obj, ularge init)
// ----------------------------------------------------------------------------
//   Specialization for the ularge type
// ----------------------------------------------------------------------------
{
    return obj->as_uint64(init, true);
}


template <>
int setting_value<int>(object_p obj, int init)
// ----------------------------------------------------------------------------
//   Specialization for signed integer values
// ----------------------------------------------------------------------------
{
    return int(obj->as_int32(init, true));
}

template <>
int16_t setting_value<int16_t>(object_p obj, int16_t init)
// ----------------------------------------------------------------------------
//   Specialization for signed integer values
// ----------------------------------------------------------------------------
{
    return int16_t(obj->as_int32(init, true));
}

template<>
object::id setting_value<object::id>(object_p obj, object::id UNUSED init)
// ----------------------------------------------------------------------------
//   Specialization for the object::id type
// ----------------------------------------------------------------------------
{
    if (object_p quote = obj->as_quoted(object::ID_object))
        return quote->type();
    return obj->type();
}


#if DBxxxx || DBX_FONTS
// ============================================================================
//
//   DBxxxx : restore a state without stopping at a refused setting
//
// ============================================================================

text_g *setting::restoring = nullptr;


object_p setting::bound(id value)
// ----------------------------------------------------------------------------
//   Limit of a setting which is a command name
// ----------------------------------------------------------------------------
{
    return command::static_object(value);
}


object_p setting::bound(ularge value, bool negative)
// ----------------------------------------------------------------------------
//   Limit of a numerical setting
// ----------------------------------------------------------------------------
{
    if (negative)
        return rt.make<neg_integer>(value);
    return integer::make(value);
}


bool setting::refused(cstring  msg,
                      id       type,
                      object_r value,
                      object_g min,
                      object_g max)
// ----------------------------------------------------------------------------
//   Replace the value with { "Setting value out of range" Name value min max }
// ----------------------------------------------------------------------------
//   True if the restoration can go on, the setting keeps its current value
{
    text_g   why  = text::make(msg);
    object_g name = command::static_object(type);
    list_p   err  = list::make(why, name, value, min, max);
    return err && rt.top(err);
}


bool setting::unknown(symbol_r name)
// ----------------------------------------------------------------------------
//   Name without a value in a state file: setting of another version ?
// ----------------------------------------------------------------------------
//   settings::save() writes one setting per line, "Name" or "value Name".
//   Then leave { "Unknown setting" 'Name' } or { "Unknown setting" 'Name' value }
//   on the stack and return true. Other names are not settings.
{
    size_t len = 0, nlen = 0;
    utf8   txt = (*restoring)->value(&len);
    utf8   sym = name->value(&nlen);
    bool   flag = false, valued = false;
    for (size_t bol = 0, eol = 0; bol < len && !flag && !valued; bol = eol + 1)
    {
        eol = bol;
        while (eol < len && txt[eol] != '\n')
            eol++;
        size_t end = eol;
        if (end > bol && txt[end-1] == '\r')
            end--;
        if (end - bol < nlen || memcmp(txt + end - nlen, sym, nlen))
            continue;
        size_t pos = end - nlen;
        flag = pos == bol;
        valued = pos > bol + 1 && txt[pos-1] == ' ';
        for (size_t i = bol; valued && i < pos - 1; i++)
            valued = txt[i] > ' ';              // only one word before
    }
    if (!flag && !valued)
        return false;

    text_g   why    = text::make("Unknown setting");
    algebraic_g sym_obj = algebraic_p(+name);
    object_g    quoted  = expression::make(sym_obj);
    if (valued)
    {
        if (object_g value = rt.top())
            if (list_p err = list::make(why, quoted, value))
                return rt.top(err);
        return false;
    }
    list_p err = list::make(why, quoted);
    return err && rt.push(err);
}


object::result settings_restore(program_r state, text_g text)
// ----------------------------------------------------------------------------
//   Run a state file: refused settings listed, fonts loaded once at the end
// ----------------------------------------------------------------------------
{
    save<text_g *> restoring(setting::restoring, &text);
    bool           lenient = dbx_fonts_lenient(true);
    object::result result  = state->run();
    dbx_fonts_lenient(lenient);
    return result;
}
#endif // DBxxxx


EVAL_BODY(value_setting)
// ----------------------------------------------------------------------------
//   Evaluate a value setting by invoking the base command
// ----------------------------------------------------------------------------
{
    id ty   = o->type();

    if (ty >= ID_Sig && ty <= ID_Eng)
    {
        using type = typeof(Settings.DisplayDigits());
        type digits = Settings.DisplayDigits();
        if (!validate(ty, digits, type(0), type(DB48X_MAXDIGITS)))
            return ERROR;
        Settings.DisplayDigits(digits);
    }
    else if (ty == ID_Std)
    {
        Settings.DisplayDigits(settings().DisplayDigits());
    }

    switch(ty)
    {
#define ID(i)
#define SETTING_VALUE(Name, Alias, Base, Value)                 \
        case ID_##Name:         Settings.Base(Value); break;
#include "ids.tbl"

    default:
        rt.invalid_setting_error();
        return ERROR;
    }
    update(ty);
    return OK;
}


bool settings::store(object::id name, object_p value)
// ----------------------------------------------------------------------------
//   Store settings and special variables such as ΣData
// ----------------------------------------------------------------------------
{
    switch(name)
    {
#define ID(n)
#define SETTING(Name, Low, High, Init)
#define FLAG(Enable,Disable) case ID_##Enable: case ID_##Disable:
#include "ids.tbl"
        {
            int dval = value->as_truth(true);
            if (dval >= 0)
                return flag(name, dval);
        }
        break;

#define ID(n)
#define SETTING(Name, Low, High, Init)          case ID_##Name:
#define FLAG(Enable,Disable)
#include "ids.tbl"
    case ID_Res:
        if (rt.push(value))
            return command::static_object(name)->evaluate() == object::OK;
        return false;

    default:
        break;
    }
    return false;
}



template <typename Value>
static object_p object_from_value(Value value)
// ----------------------------------------------------------------------------
//   Convert
// ----------------------------------------------------------------------------
{
    if (value < 0)
        return neg_integer::make(-value);
    return integer::make(value);
}


template <>
object_p object_from_value<ularge>(ularge value)
// ----------------------------------------------------------------------------
//   Convert patterns into hexadecimal or based integers
// ----------------------------------------------------------------------------
{
#if CONFIG_FIXED_BASED_OBJECTS
    return rt.make<hex_integer>(value);
#else
    return rt.make<based_integer>(value);
#endif
}


template <>
object_p object_from_value<object::id>(object::id value)
// ----------------------------------------------------------------------------
//   Return a static object for enum settings
// ----------------------------------------------------------------------------
{
    return command::static_object(value);
}


object_p settings::recall(object::id name)
// ----------------------------------------------------------------------------
//   Recall the value of a setting
// ----------------------------------------------------------------------------
{
    object::id rty = ID_object;
    object_p   obj = nullptr;

    switch (name)
    {
#define ID(i)
#define FLAG(Enable, Disable)                           \
    case ID_##Enable:                                   \
        rty = Settings.Enable() ? ID_True : ID_False;   \
        break;                                          \
    case ID_##Disable:                                  \
        rty = Settings.Disable() ? ID_True : ID_False;  \
        break;

#define SETTING(Name, Low, High, Init)                          \
        case ID_##Name:                                         \
            obj = object_from_value(Settings.Name());           \
            break;
#include "ids.tbl"

    case ID_Res:
    {
        PlotParametersAccess ppar;
        return ppar.resolution;
    }

    default:
        return nullptr;
    }

    if (rty)
        obj = command::static_object(rty);
    return obj;
}


bool settings::purge(object::id name)
// ----------------------------------------------------------------------------
//   Purging a setting returns it to initial value
// ----------------------------------------------------------------------------
{
    switch(name)
    {
        // For all settings, 'store' is much like running it
#define ID(n)
#define SETTING(Name, Low, High, Init)          \
    case ID_##Name:                             \
        Settings.Name(Init);                    \
        break;
#define FLAG(Enable, Disable)                   \
    case ID_##Enable:                           \
    case ID_##Disable:                          \
        Settings.Disable(true);                 \
        break;
#include "ids.tbl"

    case ID_Res:
        if (rt.push(integer::make(0)))
            if (Res::evaluate() == object::OK)
                return true;
        return false;

    default:
        return false;
    }
    ui.menu_refresh();
    return true;
}


bool settings::flag(object::id name, bool value)
// ----------------------------------------------------------------------------
//   Setting a named flag
// ----------------------------------------------------------------------------
{
    switch(name)
    {
        // For all settings, 'store' is much like running it
#define ID(n)
#define SETTING_VALUE(Name, Alias, Base, Value) \
    case ID_##Name:                             \
        if (value)                              \
            Settings.Base(Value);               \
        break;
#define SETTING(Name, Low, High, Init)
#define FLAG(Enable, Disable)                   \
    case ID_##Enable:                           \
        Settings.Enable(value);                 \
        break;                                  \
    case ID_##Disable:                          \
        Settings.Disable(value);                \
        break;
#include "ids.tbl"

    default:
        return false;
    }
    ui.menu_refresh();
    return true;
}


bool settings::flag(object::id name, bool *value)
// ----------------------------------------------------------------------------
//   Reading a named flag
// ----------------------------------------------------------------------------
{
    switch(name)
    {
        // For all settings, 'store' is much like running it
#define ID(n)
#define SETTING(Name, Low, High, Init)
#define SETTING_VALUE(Name, Alias, Base, Value) \
    case ID_##Name:                             \
        *value = Settings.Base() == Value;      \
        return true;
#define FLAG(Enable, Disable)                   \
    case ID_##Enable:                           \
        *value = Settings.Enable();             \
        return true;                            \
    case ID_##Disable:                          \
        *value = Settings.Disable();            \
        return true;
#include "ids.tbl"

    default:
        break;
    }
    return false;
}


cstring setting::printf(cstring format, ...)
// ----------------------------------------------------------------------------
//   Render a setting using some specific format
// ----------------------------------------------------------------------------
{
    va_list va;
    va_start(va, format);

    char   buf[80];
    size_t size = vsnprintf(buf, sizeof(buf), format, va);
    va_end(va);
    symbol_p sym = symbol::make(utf8(buf), size);
    return cstring(sym);
}


static cstring disp_name(object::id ty)
// ----------------------------------------------------------------------------
//   Avoid capitalizing the Std/Fix/Sig differently in menu
// ----------------------------------------------------------------------------
{
    switch(ty)
    {
    default:
    case object::ID_Std:        return "Std";
    case object::ID_Sig:        return "Sig";
    case object::ID_Fix:        return "Fix";
    case object::ID_Sci:        return "Sci";
    case object::ID_Eng:        return "Eng";
    }
}


cstring setting::label(object::id ty)
// ----------------------------------------------------------------------------
//   Render the label for the given type
// ----------------------------------------------------------------------------
{
    settings &s = Settings;
    switch(ty)
    {
    case ID_Sig:
        if (s.DisplayMode() == ID_Std)
            return printf("%s %u", disp_name(ty), s.DisplayDigits());
        // fallthrough
        [[fallthrough]];
    case ID_Fix:
    case ID_Sci:
    case ID_Eng:
        if (ty == s.DisplayMode())
            return printf("%s %u", disp_name(ty), s.DisplayDigits());
        return disp_name(ty);

    case ID_Base:
        return printf("Base %u", s.Base());
    case ID_WordSize:
        return printf("%u bits", s.WordSize());
    case ID_FractionIterations:
        return printf("→QIt %u", s.FractionIterations());
    case ID_FractionLargestPrime:
        return printf("→QπP %u", s.FractionLargestPrime());
    case ID_FractionDigits:
        return printf("→QPr %u", s.FractionDigits());
    case ID_Precision:
        return printf("Prec %u", s.Precision());
    case ID_MantissaSpacing:
        return printf("Mant %u", s.MantissaSpacing());
    case ID_FractionSpacing:
        return printf("Frac %u", s.FractionSpacing());
    case ID_BasedSpacing:
        return printf("Based %u", s.BasedSpacing());
    case ID_StandardExponent:
        return printf("Exp %u", s.StandardExponent());
    case ID_MinimumSignificantDigits:
        return printf("Dig %d", s.MinimumSignificantDigits());
#if DBxxxx || DBX_FONTS
    // DBxxxx : font height in pixels (setting value), M prefix for Iosevka
    case ID_ResultFont:
        return printf("Result %s", dbx_font_label(s.ResultFont()));
    case ID_StackFont:
        return printf("Stack %s", dbx_font_label(s.StackFont()));
    case ID_EditorFont:
        return printf("Edit %s", dbx_font_label(s.EditorFont()));
    case ID_MultilineEditorFont:
        return printf("MLEd %s", dbx_font_label(s.MultilineEditorFont()));
    case ID_MenuFont:
        return printf("Menu %s", dbx_font_label(s.MenuFont()));
    case ID_HeaderFont:
        return printf("Header %s", dbx_font_label(s.HeaderFont()));
    case ID_HelpFont:
        return printf("Help %s", dbx_font_label(s.HelpFont()));
#else
    case ID_ResultFont:
        return printf("Result %u", s.ResultFont());
    case ID_StackFont:
        return printf("Stack %u", s.StackFont());
    case ID_EditorFont:
        return printf("Edit %u", s.EditorFont());
    case ID_MultilineEditorFont:
        return printf("MLEd %u", s.MultilineEditorFont());
#endif // DBxxxx
    case ID_CursorBlinkRate:
        return printf("Blink %u", s.CursorBlinkRate());
    case ID_Speed:
        return printf("Speed %u", s.Speed());
    case ID_MaxNumberBits:
        return printf("Bits %u", s.MaxNumberBits());
    case ID_MaxRewrites:
        return printf("Rwr %u", s.MaxRewrites());
    case ID_MaximumShowHeight:
        return printf("ShowH %u", s.MaximumShowHeight());
    case ID_MaximumShowWidth:
        return printf("ShowW %u", s.MaximumShowWidth());
    case ID_EditorWrapColumn:
        return printf("EdWrap %u", s.EditorWrapColumn());
    case ID_TabWidth:
        return printf("Tab %u", s.TabWidth());
    case ID_ErrorBeepFrequency:
        return printf("Freq %u", s.ErrorBeepFrequency());
    case ID_ErrorBeepDuration:
        return printf("Dur %u", s.ErrorBeepDuration());
    case ID_RandomGeneratorBits:
        return printf("R# %u bits", s.RandomGeneratorBits());
    case ID_RandomGeneratorOrder:
        return printf("R# %u iter", s.RandomGeneratorOrder());
    case ID_SolverImprecision:
        return printf("Slv~%u", s.SolverImprecision());
    case ID_SolverIterations:
        return printf("Slv#%u", s.SolverIterations());
    case ID_MaxFactorIterations:
        return printf("Fac#%u", s.MaxFactorIterations());
    case ID_CustomHeaderRefresh:
        return printf("HdrRefrsh %ums", s.CustomHeaderRefresh());
    case ID_BusyIndicatorRefresh:
        return printf("Busy %u", s.BusyIndicatorRefresh());
    case ID_MinimumBatteryVoltage:
        return printf("%u mV", s.MinimumBatteryVoltage());
    case ID_GraphingTimeLimit:
        return printf("Grph%ums", s.GraphingTimeLimit());
    case ID_ShowTimeLimit:
        return printf("Show%ums", s.ShowTimeLimit());
    case ID_ResultGraphingTimeLimit:
        return printf("Rslt%ums", s.ResultGraphingTimeLimit());
    case ID_StackGraphingTimeLimit:
        return printf("Stck%ums", s.StackGraphingTimeLimit());
    case ID_TextRenderingSizeLimit:
        return printf("Txt%uB", s.TextRenderingSizeLimit());
    case ID_GraphRenderingSizeLimit:
        return printf("Grph%uB", s.GraphRenderingSizeLimit());
    case ID_XYPlotBins:
        return printf("XYBins %u", s.XYPlotBins());
    case ID_StatsPlotBins:
        return printf("StBins %u", s.StatsPlotBins());
    case ID_PlotRefreshRate:
        return printf("Plot%ums", s.PlotRefreshRate());

    case ID_PoffTime:
        return printf("Poff%us", s.PoffTime());
 #if (DBxxxx == 1)
    case ID_TMzone:
        return printf("TZ %s", cities[s.TMzone()].city );
 #endif
        case ID_CpuFreq:
        return printf("Cpu%uMhz", s.CpuFreq());
    case ID_FCPU:
    {
        // fx-CG50 CPU clock of the Ptune levels F1 .. F5 (gint clock.h)
        static const uint mhz[] = { 116, 58, 94, 232, 189 };
        uint level = s.FCPU();
        if (level < 1 || level > 5)
            level = 1;
        return printf("F%u %uMhz", level, mhz[level - 1]);
    }
    case ID_BLlevel:
        return printf("BL %u", s.BLlevel());
    case ID_BLTime:
        return printf("BL %us", s.BLTime());


    default:
        break;
    }
    return cstring(object::fancy(ty));
}


COMMAND_BODY(RecallWordSize)
// ----------------------------------------------------------------------------
//   There is a dedicated rcws command
// ----------------------------------------------------------------------------
{
    integer_p ws = integer::make(Settings.WordSize());
    return (ws && rt.push(ws)) ? OK : ERROR;
}
