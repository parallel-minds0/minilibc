#include "string.h"
#include "stdlib.h"

void *memcpy(void *restrict dst, const void *restrict src, size_t n)
{
	unsigned char *d = dst;
	const unsigned char *s = src;
	/* word-at-a-time copy when aligned, byte copy otherwise */
	while (n >= sizeof(long) && ((size_t)d | (size_t)s) % sizeof(long) == 0) {
		*(long *)d = *(const long *)s;
		d += sizeof(long); s += sizeof(long); n -= sizeof(long);
	}
	while (n--) *d++ = *s++;
	return dst;
}

void *memmove(void *dst, const void *src, size_t n)
{
	unsigned char *d = dst;
	const unsigned char *s = src;
	if (d == s || n == 0) return dst;
	if (d < s) {
		while (n--) *d++ = *s++;
	} else {
		d += n; s += n;
		while (n--) *--d = *--s;
	}
	return dst;
}

void *memset(void *dst, int c, size_t n)
{
	unsigned char *d = dst;
	unsigned char b = (unsigned char)c;
	while (n--) *d++ = b;
	return dst;
}

int memcmp(const void *a, const void *b, size_t n)
{
	const unsigned char *pa = a, *pb = b;
	while (n--) {
		if (*pa != *pb) return *pa - *pb;
		pa++; pb++;
	}
	return 0;
}

void *memchr(const void *s, int c, size_t n)
{
	const unsigned char *p = s;
	while (n--) {
		if (*p == (unsigned char)c) return (void *)p;
		p++;
	}
	return NULL;
}

size_t strlen(const char *s)
{
	const char *p = s;
	while (*p) p++;
	return p - s;
}

char *strcpy(char *dst, const char *src)
{
	char *d = dst;
	while ((*d++ = *src++));
	return dst;
}

char *strncpy(char *dst, const char *src, size_t n)
{
	size_t i;
	for (i = 0; i < n && src[i]; i++) dst[i] = src[i];
	for (; i < n; i++) dst[i] = 0;
	return dst;
}

char *strcat(char *dst, const char *src)
{
	strcpy(dst + strlen(dst), src);
	return dst;
}

char *strncat(char *dst, const char *src, size_t n)
{
	char *d = dst + strlen(dst);
	size_t i;
	for (i = 0; i < n && src[i]; i++) d[i] = src[i];
	d[i] = 0;
	return dst;
}

int strcmp(const char *a, const char *b)
{
	while (*a && *a == *b) { a++; b++; }
	return (unsigned char)*a - (unsigned char)*b;
}

int strncmp(const char *a, const char *b, size_t n)
{
	while (n && *a && *a == *b) { a++; b++; n--; }
	if (n == 0) return 0;
	return (unsigned char)*a - (unsigned char)*b;
}

char *strchr(const char *s, int c)
{
	while (*s) {
		if (*s == (char)c) return (char *)s;
		s++;
	}
	return (c == 0) ? (char *)s : NULL;
}

char *strrchr(const char *s, int c)
{
	const char *last = NULL;
	while (*s) {
		if (*s == (char)c) last = s;
		s++;
	}
	if (c == 0) return (char *)s;
	return (char *)last;
}

char *strstr(const char *hay, const char *needle)
{
	size_t nlen = strlen(needle);
	if (nlen == 0) return (char *)hay;
	for (; *hay; hay++)
		if (memcmp(hay, needle, nlen) == 0) return (char *)hay;
	return NULL;
}

char *strdup(const char *s)
{
	size_t n = strlen(s) + 1;
	char *d = malloc(n);
	if (d) memcpy(d, s, n);
	return d;
}

size_t strspn(const char *s, const char *accept)
{
	const char *p = s;
	for (; *p; p++)
		if (!strchr(accept, *p)) break;
	return p - s;
}

size_t strcspn(const char *s, const char *reject)
{
	const char *p = s;
	for (; *p; p++)
		if (strchr(reject, *p)) break;
	return p - s;
}

char *strtok(char *s, const char *delim)
{
	static char *save;
	if (s) save = s;
	if (!save) return NULL;
	save += strspn(save, delim);
	if (!*save) { save = NULL; return NULL; }
	char *start = save;
	save += strcspn(save, delim);
	if (*save) *save++ = 0;
	else save = NULL;
	return start;
}

static const char *const errstrs[] = {
	[0] = "Success",
	[1] = "Operation not permitted", [2] = "No such file or directory",
	[3] = "No such process", [4] = "Interrupted system call",
	[5] = "I/O error", [9] = "Bad file descriptor",
	[11] = "Resource temporarily unavailable", [12] = "Out of memory",
	[13] = "Permission denied", [14] = "Bad address",
	[17] = "File exists", [20] = "Not a directory",
	[21] = "Is a directory", [22] = "Invalid argument",
	[28] = "No space left on device", [32] = "Broken pipe",
};

char *strerror(int errnum)
{
	if (errnum >= 0 && (size_t)errnum < sizeof(errstrs)/sizeof(*errstrs)
	    && errstrs[errnum])
		return (char *)errstrs[errnum];
	return "Unknown error";
}
