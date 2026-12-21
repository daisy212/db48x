// ****************************************************************************
//  cg_printf.c                                                 DB48X on CG50
// ****************************************************************************
//
//   File Description:
//
//     fxlibc's printf does not handle '*' as width or precision: "%.*s"
//     reads the length as the string pointer (garbage or a crash) and "%*d"
//     prints the width. DB48x uses "%.*s" for names and help topics.
//
//     snprintf and vsnprintf are wrapped (link option --wrap): a format with
//     '*' is formatted one conversion at a time, each '*' replaced by its
//     value; other formats go straight to fxlibc.
//
// ****************************************************************************

#include <stdarg.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>

int __real_snprintf(char *buf, size_t size, const char *fmt, ...);
int __real_vsnprintf(char *buf, size_t size, const char *fmt, va_list ap);
int __wrap_vsnprintf(char *buf, size_t size, const char *fmt, va_list ap);


static void put(char *buf, size_t size, size_t *pos, const char *s, size_t n)
// ----------------------------------------------------------------------------
//   Append n bytes, counting what does not fit
// ----------------------------------------------------------------------------
{
    for (size_t i = 0; i < n; i++, (*pos)++)
        if (*pos + 1 < size)
            buf[*pos] = s[i];
}


static void put_int(char *spec, size_t *len, size_t max, int value)
// ----------------------------------------------------------------------------
//   Write a '*' value into the conversion being built
// ----------------------------------------------------------------------------
{
    char digits[16];
    int  n = __real_snprintf(digits, sizeof(digits), "%d", value);
    for (int i = 0; i < n && *len + 1 < max; i++)
        spec[(*len)++] = digits[i];
}


int __wrap_vsnprintf(char *buf, size_t size, const char *fmt, va_list ap)
// ----------------------------------------------------------------------------
//   vsnprintf with '*' width and precision
// ----------------------------------------------------------------------------
{
    if (!strchr(fmt, '*'))
        return __real_vsnprintf(buf, size, fmt, ap);

    size_t pos = 0;
    while (*fmt)
    {
        if (*fmt != '%')
        {
            const char *lit = fmt;
            while (*fmt && *fmt != '%')
                fmt++;
            put(buf, size, &pos, lit, fmt - lit);
            continue;
        }
        if (fmt[1] == '%')
        {
            put(buf, size, &pos, "%", 1);
            fmt += 2;
            continue;
        }

        // One conversion: % flags width .precision length type
        char   spec[32];
        size_t len = 0;
        spec[len++] = *fmt++;
        while (*fmt && strchr("-+ #0", *fmt) && len + 1 < sizeof(spec))
            spec[len++] = *fmt++;
        if (*fmt == '*')
        {
            put_int(spec, &len, sizeof(spec), va_arg(ap, int));
            fmt++;
        }
        while (*fmt >= '0' && *fmt <= '9' && len + 1 < sizeof(spec))
            spec[len++] = *fmt++;
        if (*fmt == '.')
        {
            spec[len++] = *fmt++;
            if (*fmt == '*')
            {
                int prec = va_arg(ap, int);
                if (prec < 0)           // Negative precision: as if omitted
                    len--;
                else
                    put_int(spec, &len, sizeof(spec), prec);
                fmt++;
            }
            while (*fmt >= '0' && *fmt <= '9' && len + 1 < sizeof(spec))
                spec[len++] = *fmt++;
        }
        int longs = 0;                  // 1: long, 2: long long
        while (*fmt && strchr("hlLqjzt", *fmt) && len + 1 < sizeof(spec))
        {
            if (*fmt == 'l' || *fmt == 'z' || *fmt == 't')
                longs++;
            if (*fmt == 'q' || *fmt == 'j' || *fmt == 'L')
                longs = 2;
            spec[len++] = *fmt++;
        }
        char type = *fmt;
        if (!type)
            break;
        spec[len++] = *fmt++;
        spec[len] = 0;

        static char full[2];            // Output already full: count only
        char  *out  = pos < size ? buf + pos : full;
        size_t room = pos < size ? size - pos : sizeof(full);
        int    n    = 0;
        switch (type)
        {
        case 'd': case 'i': case 'o': case 'u': case 'x': case 'X': case 'c':
            if (longs >= 2)
                n = __real_snprintf(out, room, spec, va_arg(ap, long long));
            else if (longs == 1)
                n = __real_snprintf(out, room, spec, va_arg(ap, long));
            else
                n = __real_snprintf(out, room, spec, va_arg(ap, int));
            break;
        case 'f': case 'F': case 'e': case 'E':
        case 'g': case 'G': case 'a': case 'A':
            n = __real_snprintf(out, room, spec, va_arg(ap, double));
            break;
        case 's': case 'p':
            n = __real_snprintf(out, room, spec, va_arg(ap, void *));
            break;
        case 'n':
            *va_arg(ap, int *) = (int) pos;
            break;
        default:
            put(buf, size, &pos, spec, len);
            break;
        }
        if (n > 0)
            pos += n;
    }
    if (size)
        buf[pos < size ? pos : size - 1] = 0;
    return (int) pos;
}


int __wrap_snprintf(char *buf, size_t size, const char *fmt, ...)
// ----------------------------------------------------------------------------
//   snprintf with '*' width and precision
// ----------------------------------------------------------------------------
{
    va_list ap;
    va_start(ap, fmt);
    int n = __wrap_vsnprintf(buf, size, fmt, ap);
    va_end(ap);
    return n;
}
