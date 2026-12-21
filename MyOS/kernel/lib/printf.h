
#ifndef PRINTF_H
#define PRINTF_H

#include <stdarg.h>

int kprintf(const char *format, ...);
int kvprintf(const char *format, va_list args);

#endif
