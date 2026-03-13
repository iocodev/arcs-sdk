/*
 * printk.c - Kernel debug output
 *
 * printk/vprintk output through stdout (same backend as printf).
 * The underlying output goes through console_write() via newlib _write_r().
 */

#include <stdio.h>
#include <stdarg.h>

int vprintk(const char *format, va_list args)
{
    vprintf(format, args);
    return 0;
}

int printk(const char *format, ...)
{
    va_list args;
    va_start(args, format);
    vprintf(format, args);
    va_end(args);
    return 0;
}

void tfp_vprintf(const char *fmt, va_list ap)
{
    vprintf(fmt, ap);
}

void tfp_printf(const char *fmt, ...)
{
    va_list args;
    va_start(args, fmt);
    vprintf(fmt, args);
    va_end(args);
}
