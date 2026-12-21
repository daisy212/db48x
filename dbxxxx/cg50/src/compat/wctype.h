#ifndef CG_WCTYPE_H
#define CG_WCTYPE_H
// ****************************************************************************
//  wctype.h                                                    DB48X on CG50
// ****************************************************************************
//
//   File Description:
//
//     fxlibc has no <wctype.h>: the case conversions DB48x uses (renderer,
//     user interface), for ASCII, Latin-1 and the basic Greek letters.
//
// ****************************************************************************

// fxlibc has no <wchar.h> either
typedef unsigned int wint_t;

static inline wint_t towlower(wint_t c)
// ----------------------------------------------------------------------------
//   Lower case of ASCII, Latin-1 (not the multiplication sign) and Greek
// ----------------------------------------------------------------------------
{
    if (c >= 'A' && c <= 'Z')
        return c + 32;
    if (c >= 0xC0 && c <= 0xDE && c != 0xD7)
        return c + 32;
    if (c >= 0x391 && c <= 0x3A9 && c != 0x3A2)
        return c + 32;
    return c;
}


static inline wint_t towupper(wint_t c)
// ----------------------------------------------------------------------------
//   Upper case of ASCII, Latin-1 (not the division sign nor y-diaeresis)
//   and Greek (final sigma becomes capital sigma)
// ----------------------------------------------------------------------------
{
    if (c >= 'a' && c <= 'z')
        return c - 32;
    if (c >= 0xE0 && c <= 0xFE && c != 0xF7)
        return c - 32;
    if (c == 0x3C2)
        return 0x3A3;
    if (c >= 0x3B1 && c <= 0x3C9)
        return c - 32;
    return c;
}

#endif // CG_WCTYPE_H
