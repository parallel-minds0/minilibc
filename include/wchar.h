#ifndef MINILIBC_WCHAR_H
#define MINILIBC_WCHAR_H
#include <stddef.h>

typedef int wchar_t;
typedef unsigned mbstate_t; /* unused: this converter is stateless */

size_t wcslen(const wchar_t *s);
wchar_t *wcscpy(wchar_t *dst, const wchar_t *src);
int wcscmp(const wchar_t *a, const wchar_t *b);

/* UTF-8 <-> UTF-32 (wchar_t) conversions only -- no other multibyte
 * encodings supported, matching the "no locale switching" cut */
size_t mbstowcs(wchar_t *dst, const char *src, size_t n);
size_t wcstombs(char *dst, const wchar_t *src, size_t n);
int mbtowc(wchar_t *pwc, const char *s, size_t n);
int wctomb(char *s, wchar_t wc);

#endif
