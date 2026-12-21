// ****************************************************************************
//  cg_string.c                                                 DB48X on CG50
// ****************************************************************************
//
//   File Description:
//
//     fxlibc compares strcasecmp / strncasecmp operands as signed chars, so
//     UTF-8 bytes (0x80..0xFF) sort below ASCII. DB48x sorts command names
//     with utf8_compare (unsigned) and searches them with strncasecmp: names
//     like →Num, √ or the · of units were then never found. These versions
//     compare unsigned bytes, as POSIX requires, and replace fxlibc's.
//
// ****************************************************************************

#include <stddef.h>

static inline int lower(unsigned char c)
// ----------------------------------------------------------------------------
//   ASCII lower case, other bytes unchanged
// ----------------------------------------------------------------------------
{
    return c >= 'A' && c <= 'Z' ? c + 32 : c;
}


int strncasecmp(const char *s1, const char *s2, size_t n)
// ----------------------------------------------------------------------------
//   Case-insensitive comparison of at most n bytes, unsigned
// ----------------------------------------------------------------------------
{
    const unsigned char *a = (const unsigned char *) s1;
    const unsigned char *b = (const unsigned char *) s2;
    for (; n; n--, a++, b++)
    {
        int d = lower(*a) - lower(*b);
        if (d || !*a)
            return d;
    }
    return 0;
}


int strcasecmp(const char *s1, const char *s2)
// ----------------------------------------------------------------------------
//   Case-insensitive comparison, unsigned
// ----------------------------------------------------------------------------
{
    return strncasecmp(s1, s2, (size_t) -1);
}
