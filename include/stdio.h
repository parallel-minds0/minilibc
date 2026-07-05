#ifndef MINILIBC_STDIO_H
#define MINILIBC_STDIO_H
#include <stddef.h>
#include <stdarg.h>

#define EOF (-1)
#define BUFSIZ 4096

typedef struct FILE {
	int fd;
	unsigned char *buf;
	size_t buf_size;
	size_t buf_pos;   /* write: bytes filled. read: current read offset */
	size_t buf_len;   /* read: bytes valid in buffer */
	int is_write;     /* 1 = write-buffered, 0 = read-buffered */
	int eof;
	int err;
} FILE;

extern FILE *stdin, *stdout, *stderr;

FILE *fopen(const char *path, const char *mode);
int fclose(FILE *f);
size_t fread(void *ptr, size_t size, size_t nmemb, FILE *f);
size_t fwrite(const void *ptr, size_t size, size_t nmemb, FILE *f);
int fflush(FILE *f);
int fputc(int c, FILE *f);
int fputs(const char *s, FILE *f);
int fgetc(FILE *f);
char *fgets(char *s, int size, FILE *f);
int putchar(int c);
int puts(const char *s);
int feof(FILE *f);
int ferror(FILE *f);

int printf(const char *fmt, ...);
int fprintf(FILE *f, const char *fmt, ...);
int sprintf(char *buf, const char *fmt, ...);
int snprintf(char *buf, size_t n, const char *fmt, ...);
int vprintf(const char *fmt, va_list ap);
int vfprintf(FILE *f, const char *fmt, va_list ap);
int vsnprintf(char *buf, size_t n, const char *fmt, va_list ap);

#endif
