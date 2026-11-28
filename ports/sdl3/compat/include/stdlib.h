








#ifndef LUMINA_COMPAT_STDLIB_H
#define LUMINA_COMPAT_STDLIB_H

#include <stddef.h>

void *malloc(size_t size);
void *calloc(size_t nmemb, size_t size);
void *realloc(void *ptr, size_t size);
void free(void *ptr);
void abort(void) __attribute__((noreturn));
void exit(int status) __attribute__((noreturn));
long int strtol(const char *nptr, char **endptr, int base);
unsigned long int strtoul(const char *nptr, char **endptr, int base);
int abs(int j);
long labs(long j);

int mkostemp(char *template, int flags);
char *getenv(const char *name);

#endif
