#ifndef MINILIBC_STDLIB_H
#define MINILIBC_STDLIB_H
#include <stddef.h>

void _exit(int status) __attribute__((noreturn));
void exit(int status) __attribute__((noreturn));
int atexit(void (*fn)(void));

void *malloc(size_t size);
void *calloc(size_t nmemb, size_t size);
void *realloc(void *ptr, size_t size);
void free(void *ptr);

int atoi(const char *s);
long atol(const char *s);
double atof(const char *s);
long strtol(const char *s, char **endptr, int base);
double strtod(const char *s, char **endptr);

char *getenv(const char *name);

void qsort(void *base, size_t nmemb, size_t size,
           int (*compar)(const void *, const void *));
void abort(void) __attribute__((noreturn));

#endif
