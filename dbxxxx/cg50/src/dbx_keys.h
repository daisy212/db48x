#ifndef DBX_KEYS_H
#define DBX_KEYS_H
// ****************************************************************************
//  dbx_keys.h                                                  DB48X on CG50
// ****************************************************************************
//
//   File Description:
//
//     The 50 keys of the fx-CG50 / Graph 90+E as DB48x key codes, with the
//     KBD_CASIO_50 layout of the DB48x simulator (src/dmcp/target.h):
//     rows A..I from the top, columns 1..6 (rows F..I have 5 keys).
//
//       A  F1     F2     F3     F4     F5     F6
//       B  SHIFT  OPTN   VARS   MENU   LEFT   UP
//       C  ALPHA  x^2    ^      EXIT   DOWN   RIGHT
//       D  X,T    log    ln     sin    cos    tan
//       E  a b/c  F<>D   (      )      ,      ->
//       F  7      8      9      DEL    AC/ON
//       G  4      5      6      x      /
//       H  1      2      3      +      -
//       I  0      .      x10^x  (-)    EXE
//
// ****************************************************************************

#include <stdint.h>

// DB48x key codes, the same values as K_A1..K_I5 of KBD_CASIO_50 in
// src/dmcp/target.h (free42 numbering: rows B..I are 1..44, the function keys
// of row A are 45..50); KC_ names, since target.h defines K_xx as macros
enum dbx_key
{
    KC_NONE = 0,
    KC_B1 = 1,  KC_B2,  KC_B3,  KC_B4,  KC_B5,  KC_B6,
    KC_C1,      KC_C2,  KC_C3,  KC_C4,  KC_C5,  KC_C6,
    KC_D1,      KC_D2,  KC_D3,  KC_D4,  KC_D5,  KC_D6,
    KC_E1,      KC_E2,  KC_E3,  KC_E4,  KC_E5,  KC_E6,
    KC_F1,      KC_F2,  KC_F3,  KC_F4,  KC_F5,
    KC_G1,      KC_G2,  KC_G3,  KC_G4,  KC_G5,
    KC_H1,      KC_H2,  KC_H3,  KC_H4,  KC_H5,
    KC_I1,      KC_I2,  KC_I3,  KC_I4,  KC_I5,
    KC_A1,      KC_A2,  KC_A3,  KC_A4,  KC_A5,  KC_A6,
    KC_LAST = KC_A6
};

struct dbx_key_info
{
    uint8_t     row;            // 0..8 for rows A..I
    uint8_t     col;            // 0..5
    const char *casio;          // label printed on the Casio key
    const char *db48x;          // role in the DB48x KBD_CASIO_50 layout, or ""
};

void                 dbx_keys_init();
dbx_key              dbx_key_from_gint(int gint_key);
const dbx_key_info  *dbx_key_info_of(dbx_key k);
const char          *dbx_key_name(dbx_key k);   // "A1" .. "I5"

#endif // DBX_KEYS_H
