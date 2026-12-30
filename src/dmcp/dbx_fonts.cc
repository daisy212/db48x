// ****************************************************************************
//  dbx_fonts.cc  --  PART 2 : db48x fonts, from /fonts into RAM or from ROM
// ****************************************************************************
//  Font settings (ResultFont, StackFont, EditorFont, MultilineEditorFont,
//  MenuFont, HeaderFont, HelpFont, CursorFont, MultilineCursorFont) hold a
//  FogSans line height in pixels, or settings::MONO + h for Iosevka Fixed h px
//  (20/23). fx-CG50 (DBX_TERMINUS_FONT) : MONO + 16 = Terminus 16,
//  MONO + 17 = Unifont 16, MONO + 23 = Iosevka 23, nothing else in ROM.
//
//  DBX_FONT_RAM_KB > 0 (board_cfg.h) : the FogSans fonts are pre-rendered
//  files /fonts/FogNN.dbf (NN = line height) loaded into a static RAM arena
//  of DBX_FONT_RAM_KB KB. The arena is reloaded whole when the set of needed
//  heights changes. Needed :
//    - hard : 20 (help, menus) and every font setting that is not Iosevka
//    - soft : smaller steps of the stack/result fonts (expressions reduce
//             their font), help titles, 36 and 27 ; loaded if they fit
//  A hard font missing -> nearest height in /fonts, else in ROM (the setting
//  keeps its value). Fonts too large -> previous settings kept, error shown.
//  Only the two Iosevka fonts stay in STM32 flash.
//
//  DBX_FONT_RAM_KB == 0 : same logic, the FogSans fonts are the ROM fonts
//  compiled in db48x/fonts (20, 24, 27, 32, 36 px).
//
//  .dbf file (little endian) : "DBXF", version 1, height, 2 reserved,
//  object size, CRC32 (zlib) of the object, then the db48x sparse_font
//  object whose 2 first bytes (LEB128 id) are 0 : written here.
//
//  Old font numbers 0..14 (state files, DISP, ->GROB) : dbx_font_from_index.
// ****************************************************************************

#if DBxxxx
// STM32: api/dbx_api.h through the include path, not the simulator's copy
// next to this file (quoted includes search this directory first)
#include <dbx_api.h>
#else // !DBxxxx
#include "dbx_api.h"
#endif // DBxxxx

#include "font.h"
#include "runtime.h"
#include "settings.h"
#include "user_interface.h"

#include <stdio.h>
#include <string.h>

extern settings Settings;

#if !DBX_TERMINUS_FONT
extern const byte IosevkaFixed20Font_sparse_font_data[];
#endif // !DBX_TERMINUS_FONT
extern const byte IosevkaFixed23Font_sparse_font_data[];
#if DBX_TERMINUS_FONT                   // fx-CG50 : 16 px ROM fonts
extern const byte Ter16PropFont_sparse_font_data[]; // number 7, status bar
extern const byte Uni16Font_sparse_font_data[];     // number 10, menus, help
#endif // DBX_TERMINUS_FONT

#define FONT_HELP_H     20              // help text font, always needed
#ifndef DBX_FONT_MIN_H
#define DBX_FONT_MIN_H  FONT_HELP_H     // smallest height a font setting may use
#endif
#define FONT_MIN_H      DBX_FONT_MIN_H
#define FONT_MAX_H      54              // largest /fonts/FogNN.dbf
#define FONT_MAX_WANT   20              // heights wanted at most
#define FONT_ROLES      9               // font settings


// ============================================================================
//
//   Font sources : ROM table or /fonts files
//
// ============================================================================

#ifndef DBX_FONT_ROM_FALLBACK
#define DBX_FONT_ROM_FALLBACK   0       // 1 : ROM font when /fonts/FogNN.dbf is missing
#endif

#if DBX_FONT_RAM_KB == 0 || DBX_FONT_ROM_FALLBACK

extern const byte HelpFont_sparse_font_data[];
extern const byte Fog24Font_sparse_font_data[];
extern const byte ReducedFont_sparse_font_data[];
extern const byte Fog32Font_sparse_font_data[];
extern const byte StackFont_sparse_font_data[];

static const struct
{
    uint8_t     height;
    const byte *data;
} rom_fonts[] =
{
    { 20, HelpFont_sparse_font_data    },
    { 24, Fog24Font_sparse_font_data   },
    { 27, ReducedFont_sparse_font_data  },
    { 32, Fog32Font_sparse_font_data   },
    { 36, StackFont_sparse_font_data    },
};                                      // 54 px : /fonts/Fog54.dbf only


static bool rom_probe(uint h, uint32_t *size)
// ----------------------------------------------------------------------------
//   Check that a ROM font of that height exists (no RAM used)
// ----------------------------------------------------------------------------
{
    for (uint i = 0; i < sizeof(rom_fonts) / sizeof(rom_fonts[0]); i++)
    {
        if (rom_fonts[i].height == h)
        {
            *size = 0;
            return true;
        }
    }
    return false;
}


static font_p rom_read(uint h, byte *dst, uint32_t size)
// ----------------------------------------------------------------------------
//   Return the ROM font of that height
// ----------------------------------------------------------------------------
{
    (void) dst;
    (void) size;
    for (uint i = 0; i < sizeof(rom_fonts) / sizeof(rom_fonts[0]); i++)
        if (rom_fonts[i].height == h)
            return (font_p) rom_fonts[i].data;
    return nullptr;
}

#endif // DBX_FONT_RAM_KB == 0 || DBX_FONT_ROM_FALLBACK

#if DBX_FONT_RAM_KB == 0

#define ARENA_SIZE      0xFFFFFFFFu
#define ARENA_AT(off)   ((byte *) nullptr)
#define font_probe      rom_probe
#define font_read       rom_read

#else // DBX_FONT_RAM_KB

#if CG50
// fx-CG50: arena allocated by the platform (OS heap), size 0 if it failed
extern byte    *dbx_cg_font_arena;
extern uint32_t dbx_cg_font_arena_size;
#define ARENA_SIZE      dbx_cg_font_arena_size
#define ARENA_AT(off)   (dbx_cg_font_arena + (off))
#else // !CG50
#define ARENA_SIZE      (uint32_t(DBX_FONT_RAM_KB) * 1024u)
static byte arena[ARENA_SIZE] __attribute__((aligned(4)));
#define ARENA_AT(off)   (arena + (off))
#endif // CG50

struct dbf_header
{
    char     magic[4];                  // "DBXF"
    uint8_t  version;                   // 1
    uint8_t  height;                    // line height in px
    uint16_t reserved;
    uint32_t size;                      // object size
    uint32_t crc;                       // CRC32 of the object
};


static uint32_t le32(const byte *p)
// ----------------------------------------------------------------------------
//   Read a little endian 32-bit value (the .dbf file), on any CPU
// ----------------------------------------------------------------------------
{
    return uint32_t(p[0]) | uint32_t(p[1]) << 8 |
           uint32_t(p[2]) << 16 | uint32_t(p[3]) << 24;
}


static bool header_read(dbx_file_t f, dbf_header *hdr)
// ----------------------------------------------------------------------------
//   Read the 16-byte .dbf header field by field (big endian CPUs : fx-CG50)
// ----------------------------------------------------------------------------
{
    byte raw[16];
    if (dbx_fread(raw, 1, sizeof(raw), f) != sizeof(raw))
        return false;
    memcpy(hdr->magic, raw, 4);
    hdr->version  = raw[4];
    hdr->height   = raw[5];
    hdr->reserved = uint16_t(raw[6] | raw[7] << 8);
    hdr->size     = le32(raw + 8);
    hdr->crc      = le32(raw + 12);
    return true;
}


static uint32_t crc32_update(uint32_t crc, const byte *p, uint32_t n)
// ----------------------------------------------------------------------------
//   CRC32 (zlib polynomial), nibble table
// ----------------------------------------------------------------------------
{
    static const uint32_t tab[16] =
    {
        0x00000000, 0x1DB71064, 0x3B6E20C8, 0x26D930AC,
        0x76DC4190, 0x6B6B51F4, 0x4DB26158, 0x5005713C,
        0xEDB88320, 0xF00F9344, 0xD6D6A3E8, 0xCB61B38C,
        0x9B64C2B0, 0x86D3D2D4, 0xA00AE278, 0xBDBDF21C,
    };
    crc = ~crc;
    while (n--)
    {
        crc ^= *p++;
        crc = (crc >> 4) ^ tab[crc & 15];
        crc = (crc >> 4) ^ tab[crc & 15];
    }
    return ~crc;
}


static bool font_open(uint h, dbx_file_t *f, dbf_header *hdr)
// ----------------------------------------------------------------------------
//   Open /fonts/FogNN.dbf and read and check its header
// ----------------------------------------------------------------------------
{
    char name[32];
    snprintf(name, sizeof(name), "\\fonts\\Fog%u.dbf", h);
    if (dbx_fopen(name, "r", f) != 0 || !*f)
        return false;
    if (header_read(*f, hdr) &&
        memcmp(hdr->magic, "DBXF", 4) == 0 &&
        hdr->version == 1 &&
        hdr->height == h &&
        hdr->size > 16 && hdr->size <= ARENA_SIZE)
        return true;
    dbx_fclose(*f);
    return false;
}


static bool file_probe(uint h, uint32_t *size)
// ----------------------------------------------------------------------------
//   Check that /fonts/FogNN.dbf exists and is valid, return its RAM size
// ----------------------------------------------------------------------------
{
    dbx_file_t f;
    dbf_header hdr;
    if (!font_open(h, &f, &hdr))
        return false;
    dbx_fclose(f);
    *size = (hdr.size + 3u) & ~3u;
    return true;
}


static font_p file_read(uint h, byte *dst, uint32_t size)
// ----------------------------------------------------------------------------
//   Read /fonts/FogNN.dbf into dst (size from font_probe), check its CRC
// ----------------------------------------------------------------------------
{
    dbx_file_t f;
    dbf_header hdr;
    if (!font_open(h, &f, &hdr))
        return nullptr;
    bool ok = hdr.size <= size &&
              dbx_fread(dst, 1, hdr.size, f) == hdr.size &&
              crc32_update(0, dst, hdr.size) == hdr.crc;
    dbx_fclose(f);
    if (!ok)
        return nullptr;
    // LEB128 id, 2 bytes, as in the generated FONT_QSPI arrays
    dst[0] = byte(object::ID_sparse_font) | 0x80;
    dst[1] = byte(uint(object::ID_sparse_font) >> 7);
    return (font_p) dst;
}


#if DBX_FONT_ROM_FALLBACK
static bool font_probe(uint h, uint32_t *size)
// ----------------------------------------------------------------------------
//   /fonts/FogNN.dbf if present (RAM size), else the ROM font (no RAM)
// ----------------------------------------------------------------------------
{
    return file_probe(h, size) || rom_probe(h, size);
}


static font_p font_read(uint h, byte *dst, uint32_t size)
// ----------------------------------------------------------------------------
//   Size 0 from font_probe : ROM font, else read the file into dst
// ----------------------------------------------------------------------------
{
    return size ? file_read(h, dst, size) : rom_read(h, dst, size);
}
#else
#define font_probe      file_probe
#define font_read       file_read
#endif // DBX_FONT_ROM_FALLBACK

#endif // DBX_FONT_RAM_KB


// ============================================================================
//
//   Loaded fonts and wanted heights
//
// ============================================================================

struct font_slot
{
    uint8_t height;
    font_p  font;
};

struct font_subst
{
    uint8_t height;                     // height of the setting, no such font
    uint8_t nearest;                    // height loaded in its place
};

static font_slot slots[FONT_MAX_WANT];  // loaded FogSans fonts
static uint      nslots;
static font_subst substs[FONT_MAX_WANT];
static uint      nsubsts;
static uint32_t  arena_used;            // bytes, for the RTT log
static uint8_t   loaded_roles[FONT_ROLES];
static uint8_t   loaded_want[FONT_MAX_WANT];
static uint      loaded_nwant;
static bool      loaded_once;
static bool      arena_touched;         // last fonts_load reached pass 2
static bool      lenient;               // state load : one load at its end, no error
static char      font_error[48];        // rt.error keeps the pointer

struct font_want
{
    uint8_t height;
    bool    hard;
    bool    asked;                      // by the setting being modified
};


static font_p iosevka(uint h)
// ----------------------------------------------------------------------------
//   Font in ROM : Iosevka Fixed 20 or 23 px (fx-CG50 : see below)
// ----------------------------------------------------------------------------
{
#if DBX_TERMINUS_FONT
    // Three ROM fonts : Terminus 16 (id 16), Unifont 16 (id 17 .. 22), Iosevka 23
    if (h == 16)
        return (font_p) Ter16PropFont_sparse_font_data;
    return h >= 23 ? (font_p) IosevkaFixed23Font_sparse_font_data
                   : (font_p) Uni16Font_sparse_font_data;
#else
    return h >= 23 ? (font_p) IosevkaFixed23Font_sparse_font_data
                   : (font_p) IosevkaFixed20Font_sparse_font_data;
#endif // DBX_TERMINUS_FONT
}


uint dbx_font_from_index(uint index)
// ----------------------------------------------------------------------------
//   Font number -> FogSans height, or MONO + h for Iosevka Fixed h px
// ----------------------------------------------------------------------------
//   0 .. 12 : DB48X font numbers (HELP .. FREE42)
//   13 .. 99 : FogSans line height (13 and 14 : the smallest loaded font)
//   100 .. 127 : Iosevka (older states)
//   Results are 13 or more: applying it again changes nothing.
{
    static const uint8_t fonts[] =
    {
        20,  27,  36,  36,                       // HELP REDUCED STACK EDITOR
#if DBX_TERMINUS_FONT
        123, 123, 123, 116, 123, 116,            // 7, 9 : Terminus 16
        117, 123,                                // 10 : Unifont 16
        123,                                     // FREE42
#else
        123, 123, 123, 120, 120, 120,            // LIB28 .. LIB17
        123, 120,                                // SKR24 SKR18
        120,                                     // FREE42
#endif // DBX_TERMINUS_FONT
    };
    if (index < sizeof(fonts))
        return fonts[index];
#if DBX_TERMINUS_FONT
    if (index == settings::MONO + 16 || index == settings::MONO + 17)
        return index;
    if (index >= settings::MONO)
        return settings::MONO + 23;
#endif // DBX_TERMINUS_FONT
    if (index >= settings::MONO)        // Iosevka : 20 or 23 px only
        return index < settings::MONO + 23 ? settings::MONO + 20
                                           : settings::MONO + 23;
    return index;
}


static font_p loaded(uint h)
// ----------------------------------------------------------------------------
//   Loaded FogSans font of exactly that height
// ----------------------------------------------------------------------------
{
    for (uint i = 0; i < nslots; i++)
        if (slots[i].height == h)
            return slots[i].font;
    return nullptr;
}


static uint effective_height(uint id)
// ----------------------------------------------------------------------------
//   Height of the font dbx_font(id) returns, 0 if Iosevka
// ----------------------------------------------------------------------------
{
    id = dbx_font_from_index(id);
    if (id >= settings::MONO)
        return 0;
    for (uint i = 0; i < nsubsts; i++)
        if (substs[i].height == id && loaded(substs[i].nearest))
            return substs[i].nearest;
    uint best = 0, smallest = 0;
    for (uint i = 0; i < nslots; i++)
    {
        uint h = slots[i].height;
        if (h == id)
            return h;
        if (h < id && h > best)
            best = h;
        if (!smallest || h < smallest)
            smallest = h;
    }
    return best ? best : smallest;
}


font_p dbx_font(uint id)
// ----------------------------------------------------------------------------
//   Font for a font_id : exact height, else its substitute, else a smaller one
// ----------------------------------------------------------------------------
{
    id = dbx_font_from_index(id);
    if (id >= settings::MONO)
        return iosevka(id - settings::MONO);
    if (uint h = effective_height(id))
        return loaded(h);
    return iosevka(id < 20 ? 20 : id);  // no FogSans font loaded
}


uint dbx_font_smaller(uint id)
// ----------------------------------------------------------------------------
//   Next smaller loaded font, id itself when there is none (end of reduce)
// ----------------------------------------------------------------------------
{
    id = dbx_font_from_index(id);
#if DBX_TERMINUS_FONT
    if (id >= settings::MONO)
        return id == settings::MONO + 16 ? id : settings::MONO + 17;
#endif // DBX_TERMINUS_FONT
    if (id >= settings::MONO)
        return settings::MONO + 20;
    uint eff  = effective_height(id);
    uint best = 0;
    for (uint i = 0; i < nslots; i++)
    {
        uint h = slots[i].height;
        if (h < eff && h > best)
            best = h;
    }
    return best ? best : id;
}


font_p dbx_font_cursor(uint id)
// ----------------------------------------------------------------------------
//   Cursor font : one size smaller than the setting (20 px stays 20 px)
// ----------------------------------------------------------------------------
{
    id = dbx_font_from_index(id);
    if (id >= settings::MONO)
        return iosevka(20);
    if (id <= FONT_HELP_H)
        return dbx_font(id < FONT_MIN_H ? FONT_MIN_H : id);
    return dbx_font(dbx_font_smaller(id));
}


cstring dbx_font_label(uint id)
// ----------------------------------------------------------------------------
//   Text for the Modes menu : the font number, as typed
// ----------------------------------------------------------------------------
{
    static char buf[8];
    snprintf(buf, sizeof(buf), "%u", id);
    return buf;
}


static uint role_get(uint r)
// ----------------------------------------------------------------------------
//   Read one of the font settings
// ----------------------------------------------------------------------------
{
    switch (r)
    {
    case 0:  return Settings.ResultFont();
    case 1:  return Settings.StackFont();
    case 2:  return Settings.EditorFont();
    case 3:  return Settings.MultilineEditorFont();
    case 4:  return Settings.MenuFont();
    case 5:  return Settings.HeaderFont();
    case 6:  return Settings.HelpFont();
    case 7:  return Settings.CursorFont();
    default: return Settings.MultilineCursorFont();
    }
}


static void role_set(uint r, uint v)
// ----------------------------------------------------------------------------
//   Write one of the font settings
// ----------------------------------------------------------------------------
{
    settings::font_id f = settings::font_id(v);
    switch (r)
    {
    case 0:  Settings.ResultFont(f);          break;
    case 1:  Settings.StackFont(f);           break;
    case 2:  Settings.EditorFont(f);          break;
    case 3:  Settings.MultilineEditorFont(f); break;
    case 4:  Settings.MenuFont(f);            break;
    case 5:  Settings.HeaderFont(f);          break;
    case 6:  Settings.HelpFont(f);            break;
    case 7:  Settings.CursorFont(f);          break;
    default: Settings.MultilineCursorFont(f); break;
    }
}


static void roles_normalize()
// ----------------------------------------------------------------------------
//   Font numbers are kept as typed (0 .. 14 are DB48X font numbers)
// ----------------------------------------------------------------------------
{
}


static void want_add(font_want *w, uint *n, uint h, bool hard)
// ----------------------------------------------------------------------------
//   Add a height to the wanted list (no duplicate, hard wins)
// ----------------------------------------------------------------------------
{
    if (h < FONT_MIN_H || h >= settings::MONO)
        return;
    for (uint i = 0; i < *n; i++)
    {
        if (w[i].height == h)
        {
            w[i].hard |= hard;
            return;
        }
    }
    if (*n < FONT_MAX_WANT)
    {
        w[*n].height = h;
        w[*n].hard   = hard;
        w[*n].asked  = false;
        (*n)++;
    }
}


static void want_chain(font_want *w, uint *n, uint h)
// ----------------------------------------------------------------------------
//   Smaller steps (3/4) used when an expression reduces its font
// ----------------------------------------------------------------------------
{
    if (h >= settings::MONO)
        return;
    while (h > FONT_HELP_H)
    {
        h = h * 3 / 4;
        if (h < FONT_HELP_H)
            h = FONT_HELP_H;
        want_add(w, n, h, false);
    }
}


static uint help_height(uint num, uint den)
// ----------------------------------------------------------------------------
//   Height of the help titles, from the HelpFont setting
// ----------------------------------------------------------------------------
{
    uint h = dbx_font_from_index(Settings.HelpFont());
    if (h >= settings::MONO)
        h = iosevka(h - settings::MONO)->height();
    h = h * num / den;
    return h > FONT_MAX_H ? FONT_MAX_H : h;
}

#define HELP_TITLE_H    help_height(36, 20)
#define HELP_SUBTITLE_H help_height(27, 20)


static uint want_build(font_want *w)
// ----------------------------------------------------------------------------
//   Heights needed by the current settings, hard ones first
// ----------------------------------------------------------------------------
{
    uint n = 0;
    want_add(w, &n, FONT_HELP_H, true);             // messages, menus
    for (uint r = 0; r <= 6; r++)                   // result .. help
        want_add(w, &n, dbx_font_from_index(role_get(r)), true);
    want_chain(w, &n, dbx_font_from_index(Settings.StackFont()));
    want_chain(w, &n, dbx_font_from_index(Settings.ResultFont()));
    want_add(w, &n, HELP_TITLE_H, false);
    want_add(w, &n, HELP_SUBTITLE_H, false);
    want_add(w, &n, dbx_font_from_index(settings::STACK), false);
    want_add(w, &n, dbx_font_from_index(settings::REDUCED), false);
    return n;
}


static void globals_refresh()
// ----------------------------------------------------------------------------
//   Point the core font variables to the loaded fonts
// ----------------------------------------------------------------------------
{
    HelpFont         = dbx_font(settings::HELP);
    ReducedFont      = dbx_font(settings::REDUCED);
    StackFont        = dbx_font(settings::STACK);
    EditorFont       = dbx_font(settings::EDITOR);
    Fog24Font        = dbx_font(24);
    Fog32Font        = dbx_font(32);
    HelpTextFont     = dbx_font(Settings.HelpFont());
    HelpBoldFont     = HelpTextFont;
    HelpItalicFont   = HelpTextFont;
    HelpTitleFont    = dbx_font(HELP_TITLE_H);
    HelpSubTitleFont = dbx_font(HELP_SUBTITLE_H);
#if DBX_TERMINUS_FONT                   // 16 px : Unifont, else Iosevka 23
    HelpCodeFont     = iosevka(HelpTextFont->height() < 23 ? 17 : 23);
#else
    HelpCodeFont     = iosevka(HelpTextFont->height());
#endif // DBX_TERMINUS_FONT
    MenuFont         = dbx_font(Settings.MenuFont());
    font_cache_clear();
}


static uint font_search(uint h, bool (*probe)(uint h, uint32_t *size))
// ----------------------------------------------------------------------------
//   Available height nearest to h (the smaller one if equal), 0 if none
// ----------------------------------------------------------------------------
{
    uint32_t size = 0;
    if (probe(h, &size))
        return h;
    for (uint d = 1; d < settings::MONO; d++)
    {
        if (h >= FONT_MIN_H + d && h - d <= FONT_MAX_H && probe(h - d, &size))
            return h - d;
        if (h + d >= FONT_MIN_H && h + d <= FONT_MAX_H && probe(h + d, &size))
            return h + d;
    }
    return 0;
}


static uint font_nearest(uint h)
// ----------------------------------------------------------------------------
//   Height to load for h : nearest one in /fonts, else in ROM, 0 if none
// ----------------------------------------------------------------------------
//   With 0, dbx_font() returns Iosevka, always in ROM
{
#if DBX_FONT_RAM_KB == 0
    return font_search(h, rom_probe);
#else
    uint nearest = font_search(h, file_probe);
#if DBX_FONT_ROM_FALLBACK
    if (!nearest)
        nearest = font_search(h, rom_probe);
#endif // DBX_FONT_ROM_FALLBACK
    return nearest;
#endif // DBX_FONT_RAM_KB
}


static bool role_changed(uint h)
// ----------------------------------------------------------------------------
//   Height asked by a setting modified since the last load
// ----------------------------------------------------------------------------
{
    for (uint r = 0; r <= 6; r++)                   // result .. help
        if (role_get(r) != loaded_roles[r] &&
            dbx_font_from_index(role_get(r)) == h)
            return true;
    return false;
}


static bool fonts_load(const font_want *want, uint nwant, bool strict)
// ----------------------------------------------------------------------------
//   Load the wanted heights ; strict : fail before touching the arena
// ----------------------------------------------------------------------------
//   A missing font is replaced by the nearest one, never an error
//   strict == false (boot, restore) : too large or bad fonts skipped
//   strict == true : they are an error for the setting being modified only
{
    font_want  w[FONT_MAX_WANT];
    font_subst sub[FONT_MAX_WANT];
    uint32_t   sizes[FONT_MAX_WANT];
    bool       use[FONT_MAX_WANT];
    uint32_t   total = 0;
    uint       n     = 0;
    uint       nsub  = 0;

    // Missing hard fonts : nearest height
    for (uint i = 0; i < nwant; i++)
    {
        uint h     = want[i].height;
        bool asked = want[i].hard && role_changed(h);
        if (want[i].hard)
        {
            uint nearest = font_nearest(h);
            if (!nearest)                           // no font at all
                break;
            if (nearest != h)
            {
                sub[nsub].height  = h;
                sub[nsub].nearest = nearest;
                nsub++;
                h = nearest;
            }
        }
        want_add(w, &n, h, want[i].hard);
        for (uint j = 0; j < n; j++)
            if (w[j].height == h)
                w[j].asked |= asked;
    }

    // Pass 1 : files present and sizes, hard fonts must all fit
    for (uint i = 0; i < n; i++)
    {
        use[i] = font_probe(w[i].height, &sizes[i]);
        if (use[i] && w[i].hard)
        {
            if (total + sizes[i] > ARENA_SIZE)
            {
                if (strict && (w[i].asked || loaded(w[i].height)))
                {
                    snprintf(font_error, sizeof(font_error),
                             "Fonts too large (%u KB max)",
                             (uint) (ARENA_SIZE >> 10));
                    return false;
                }
                use[i] = false;
                continue;
            }
            total += sizes[i];
        }
    }
    for (uint i = 0; i < n; i++)                    // soft ones if they fit
    {
        if (use[i] && !w[i].hard)
        {
            if (total + sizes[i] > ARENA_SIZE)
                use[i] = false;
            else
                total += sizes[i];
        }
    }

    // Pass 2 : read (arena overwritten from here)
    arena_touched = true;
    uint32_t off = 0;
    nslots  = 0;
    nsubsts = nsub;
    for (uint i = 0; i < nsub; i++)
        substs[i] = sub[i];
    for (uint i = 0; i < n; i++)
    {
        if (!use[i])
            continue;
        font_p f = font_read(w[i].height, ARENA_AT(off), sizes[i]);
        if (!f)
        {
            if (w[i].asked && strict)
            {
                snprintf(font_error, sizeof(font_error),
                         "Font %u read error", w[i].height);
                return false;
            }
            continue;                               // space reused
        }
        slots[nslots].height = w[i].height;
        slots[nslots].font   = f;
        nslots++;
        off += sizes[i];
    }
    arena_used = off;
    return true;
}


static void loaded_save(const font_want *w, uint n)
// ----------------------------------------------------------------------------
//   Remember the settings and wanted heights of the fonts in the arena
// ----------------------------------------------------------------------------
{
    for (uint r = 0; r < FONT_ROLES; r++)
        loaded_roles[r] = role_get(r);
    for (uint i = 0; i < n; i++)
        loaded_want[i] = w[i].height;
    loaded_nwant = n;
    loaded_once  = true;
}


static void log_fonts(cstring what, uint32_t start)
// ----------------------------------------------------------------------------
//   RTT trace of the loaded heights
// ----------------------------------------------------------------------------
{
    char buf[3 * FONT_MAX_WANT + 1];
    uint p = 0;
    for (uint i = 0; i < nslots && p + 4 < sizeof(buf); i++)
        p += snprintf(buf + p, sizeof(buf) - p, " %u", slots[i].height);
    buf[p] = 0;
    RTT_vprintf_cr_time("Fonts %s :%s, %u KB, %u ms", what, buf,
                        (uint) ((arena_used + 1023) >> 10),
                        (uint) (sys_current_ms() - start));
}


static bool fonts_apply(bool strict)
// ----------------------------------------------------------------------------
//   Reload if the font settings changed ; on error restore the previous ones
// ----------------------------------------------------------------------------
//   strict == false : too large or bad fonts skipped, never an error
{
    roles_normalize();
    if (lenient)                                    // loaded at the end
        return true;

    font_want w[FONT_MAX_WANT];
    uint      n = want_build(w);
    bool      same = loaded_once && n == loaded_nwant;
    for (uint i = 0; same && i < n; i++)            // hard ones in RAM too
        same = loaded_want[i] == w[i].height && (!w[i].hard || loaded(effective_height(w[i].height)));
    if (same)                                       // e.g. cursor font only
    {
        loaded_save(w, n);
        globals_refresh();
        return true;
    }

    uint32_t start = sys_current_ms();
    arena_touched  = false;
    if (fonts_load(w, n, strict))
    {
        loaded_save(w, n);
        globals_refresh();
        log_fonts("loaded", start);
        return true;
    }

    // Error : previous settings back, arena reloaded if it was touched
    for (uint r = 0; r < FONT_ROLES; r++)
        role_set(r, loaded_roles[r]);
    if (arena_touched)
    {
        n = want_build(w);
        fonts_load(w, n, false);
        loaded_save(w, n);
        log_fonts("restored", start);
    }
    globals_refresh();
    RTT_vprintf_cr_time("Fonts error : %s", font_error);
    rt.error(font_error);
    return false;
}


bool dbx_fonts_setting(object::id ty)
// ----------------------------------------------------------------------------
//   Called by setting::update() : reload after a font setting command
// ----------------------------------------------------------------------------
{
    switch (ty)
    {
    case object::ID_ResultFont:
    case object::ID_StackFont:
    case object::ID_EditorFont:
    case object::ID_MultilineEditorFont:
    case object::ID_MenuFont:
    case object::ID_HeaderFont:
    case object::ID_HelpFont:
    case object::ID_CursorFont:
    case object::ID_MultilineCursorFont:
        return fonts_apply(true);
    default:
        return true;
    }
}


void dbx_fonts_check()
// ----------------------------------------------------------------------------
//   After each key : font settings changed another way (ResetModes, purge...)
// ----------------------------------------------------------------------------
{
    for (uint r = 0; r < FONT_ROLES; r++)
    {
        if (role_get(r) != loaded_roles[r])
        {
            fonts_apply(true);
            return;
        }
    }
}


bool dbx_fonts_lenient(bool on)
// ----------------------------------------------------------------------------
//   Around the state load : fonts loaded once at its end, missing ones skipped
// ----------------------------------------------------------------------------
//   Return the previous mode
{
    bool previous = lenient;
    lenient = on;
    if (!on)
        fonts_apply(false);
    return previous;
}


void dbx_fonts_init()
// ----------------------------------------------------------------------------
//   Boot (font_defaults) : Iosevka in ROM, default FogSans set, no error
// ----------------------------------------------------------------------------
{
    font_p iosevka20 = iosevka(20);
    font_p iosevka23 = iosevka(23);
    ErrorFont        = iosevka20;

    uint32_t  start = sys_current_ms();
    font_want w[FONT_MAX_WANT];
    roles_normalize();
    uint n = want_build(w);
    fonts_load(w, n, false);
    loaded_save(w, n);
    globals_refresh();
    log_fonts("boot", start);
}
