





#ifndef LUMINA_COMPAT_STDIO_H
#define LUMINA_COMPAT_STDIO_H

#include <stddef.h>
#include <stdarg.h>

#define EOF     (-1)
#define SEEK_SET 0
#define SEEK_CUR 1
#define SEEK_END 2

typedef struct lumina_compat_file FILE;

int snprintf(char *str, size_t size, const char *format, ...);
int vsnprintf(char *str, size_t size, const char *format, va_list ap);
int printf(const char *format, ...);
int fprintf(FILE *stream, const char *format, ...);

#endif
