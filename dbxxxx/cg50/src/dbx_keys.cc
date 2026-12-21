// ****************************************************************************
//  dbx_keys.cc                                                 DB48X on CG50
// ****************************************************************************
//
//   File Description:
//
//     gint key codes -> DB48x KBD_CASIO_50 key codes, and key descriptions
//     for the key test screen.
//
// ****************************************************************************

#include "dbx_keys.h"

extern "C" {
#include <gint/keyboard.h>
}

#include <stdio.h>


static uint8_t gint_to_dbx[256];        // gint key code -> dbx_key, 0 = none

// Indexed by dbx_key. DB48x roles from the KEY_xxx defines of KBD_CASIO_50
static const dbx_key_info infos[KC_LAST + 1] =
{
    /* KC_NONE */ { 0, 0, "",      ""      },
    /* KC_B1 */   { 1, 0, "SHIFT", "shift" },
    /* KC_B2 */   { 1, 1, "OPTN",  "STO"   },
    /* KC_B3 */   { 1, 2, "VARS",  "RCL"   },
    /* KC_B4 */   { 1, 3, "MENU",  "shift2"},
    /* KC_B5 */   { 1, 4, "<",     ""      },
    /* KC_B6 */   { 1, 5, "^",     ""      },
    /* KC_C1 */   { 2, 0, "ALPHA", "alpha" },
    /* KC_C2 */   { 2, 1, "x2",    "Sigma" },
    /* KC_C3 */   { 2, 2, "pow",   ""      },
    /* KC_C4 */   { 2, 3, "EXIT",  ""      },
    /* KC_C5 */   { 2, 4, "v",     ""      },
    /* KC_C6 */   { 2, 5, ">",     ""      },
    /* KC_D1 */   { 3, 0, "X,T",   ""      },
    /* KC_D2 */   { 3, 1, "log",   "LOG"   },
    /* KC_D3 */   { 3, 2, "ln",    "LN"    },
    /* KC_D4 */   { 3, 3, "sin",   "sqrt"  },
    /* KC_D5 */   { 3, 4, "cos",   ""      },
    /* KC_D6 */   { 3, 5, "tan",   "1/x"   },
    /* KC_E1 */   { 4, 0, "ab/c",  ""      },
    /* KC_E2 */   { 4, 1, "F<>D",  ""      },
    /* KC_E3 */   { 4, 2, "(",     "STK"   },
    /* KC_E4 */   { 4, 3, ")",     ""      },
    /* KC_E5 */   { 4, 4, ",",     "SWAP"  },
    /* KC_E6 */   { 4, 5, "->",    "'"     },
    /* KC_F1 */   { 5, 0, "7",     "7"     },
    /* KC_F2 */   { 5, 1, "8",     "8"     },
    /* KC_F3 */   { 5, 2, "9",     "9"     },
    /* KC_F4 */   { 5, 3, "DEL",   "BSP"   },
    /* KC_F5 */   { 5, 4, "AC/ON", "ENTER" },
    /* KC_G1 */   { 6, 0, "4",     "4"     },
    /* KC_G2 */   { 6, 1, "5",     "5"     },
    /* KC_G3 */   { 6, 2, "6",     "6"     },
    /* KC_G4 */   { 6, 3, "x",     "MUL"   },
    /* KC_G5 */   { 6, 4, "/",     "DIV"   },
    /* KC_H1 */   { 7, 0, "1",     "1"     },
    /* KC_H2 */   { 7, 1, "2",     "2"     },
    /* KC_H3 */   { 7, 2, "3",     "3"     },
    /* KC_H4 */   { 7, 3, "+",     "ADD"   },
    /* KC_H5 */   { 7, 4, "-",     "SUB"   },
    /* KC_I1 */   { 8, 0, "0",     "0"     },
    /* KC_I2 */   { 8, 1, ".",     "DOT"   },
    /* KC_I3 */   { 8, 2, "x10^x", "EEX"   },
    /* KC_I4 */   { 8, 3, "(-)",   "CHS"   },
    /* KC_I5 */   { 8, 4, "EXE",   "R/S"   },
    /* KC_A1 */   { 0, 0, "F1",    "F1"    },
    /* KC_A2 */   { 0, 1, "F2",    "F2"    },
    /* KC_A3 */   { 0, 2, "F3",    "F3"    },
    /* KC_A4 */   { 0, 3, "F4",    "F4"    },
    /* KC_A5 */   { 0, 4, "F5",    "F5"    },
    /* KC_A6 */   { 0, 5, "F6",    "F6"    },
};


void dbx_keys_init()
// ----------------------------------------------------------------------------
//   Fill the gint -> DB48x table, row by row as on the keyboard
// ----------------------------------------------------------------------------
{
    static const struct { int gint; dbx_key dbx; } pairs[] =
    {
        { KEY_F1,    KC_A1 }, { KEY_F2,    KC_A2 }, { KEY_F3,     KC_A3 },
        { KEY_F4,    KC_A4 }, { KEY_F5,    KC_A5 }, { KEY_F6,     KC_A6 },
        { KEY_SHIFT, KC_B1 }, { KEY_OPTN,  KC_B2 }, { KEY_VARS,   KC_B3 },
        { KEY_MENU,  KC_B4 }, { KEY_LEFT,  KC_B5 }, { KEY_UP,     KC_B6 },
        { KEY_ALPHA, KC_C1 }, { KEY_SQUARE,KC_C2 }, { KEY_POWER,  KC_C3 },
        { KEY_EXIT,  KC_C4 }, { KEY_DOWN,  KC_C5 }, { KEY_RIGHT,  KC_C6 },
        { KEY_XOT,   KC_D1 }, { KEY_LOG,   KC_D2 }, { KEY_LN,     KC_D3 },
        { KEY_SIN,   KC_D4 }, { KEY_COS,   KC_D5 }, { KEY_TAN,    KC_D6 },
        { KEY_FRAC,  KC_E1 }, { KEY_FD,    KC_E2 }, { KEY_LEFTP,  KC_E3 },
        { KEY_RIGHTP,KC_E4 }, { KEY_COMMA, KC_E5 }, { KEY_ARROW,  KC_E6 },
        { KEY_7,     KC_F1 }, { KEY_8,     KC_F2 }, { KEY_9,      KC_F3 },
        { KEY_DEL,   KC_F4 }, { KEY_ACON,  KC_F5 },
        { KEY_4,     KC_G1 }, { KEY_5,     KC_G2 }, { KEY_6,      KC_G3 },
        { KEY_MUL,   KC_G4 }, { KEY_DIV,   KC_G5 },
        { KEY_1,     KC_H1 }, { KEY_2,     KC_H2 }, { KEY_3,      KC_H3 },
        { KEY_ADD,   KC_H4 }, { KEY_SUB,   KC_H5 },
        { KEY_0,     KC_I1 }, { KEY_DOT,   KC_I2 }, { KEY_EXP,    KC_I3 },
        { KEY_NEG,   KC_I4 }, { KEY_EXE,   KC_I5 },
    };
    for (unsigned i = 0; i < sizeof(pairs) / sizeof(pairs[0]); i++)
        gint_to_dbx[pairs[i].gint & 0xFF] = pairs[i].dbx;
}


dbx_key dbx_key_from_gint(int gint_key)
// ----------------------------------------------------------------------------
//   DB48x code of a gint key, KC_NONE if the key is not on the keyboard
// ----------------------------------------------------------------------------
{
    return dbx_key(gint_to_dbx[gint_key & 0xFF]);
}


const dbx_key_info *dbx_key_info_of(dbx_key k)
// ----------------------------------------------------------------------------
//   Position and labels of a DB48x key
// ----------------------------------------------------------------------------
{
    return k > KC_NONE && k <= KC_LAST ? &infos[k] : &infos[KC_NONE];
}


const char *dbx_key_name(dbx_key k)
// ----------------------------------------------------------------------------
//   "A1" .. "I5" (static buffer)
// ----------------------------------------------------------------------------
{
    static char buf[8];
    const dbx_key_info *i = dbx_key_info_of(k);
    if (k == KC_NONE)
        return "--";
    snprintf(buf, sizeof(buf), "%c%d", 'A' + i->row, i->col + 1);
    return buf;
}
