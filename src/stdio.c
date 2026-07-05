#include "stdio.h"
#include "stdlib.h"
#include "string.h"
#include "unistd.h"
#include "errno.h"

static FILE __stdin_f, __stdout_f, __stderr_f;
static unsigned char __stdout_buf[BUFSIZ], __stderr_buf[BUFSIZ];
static unsigned char __stdin_buf[BUFSIZ];

FILE *stdin = &__stdin_f, *stdout = &__stdout_f, *stderr = &__stderr_f;

#define MAX_OPEN_FILES 32
static FILE __file_pool[MAX_OPEN_FILES];
static int __file_pool_used[MAX_OPEN_FILES];

void __stdio_init(void)
{
	__stdin_f.fd = 0; __stdin_f.buf = __stdin_buf;
	__stdin_f.buf_size = BUFSIZ; __stdin_f.is_write = 0;

	__stdout_f.fd = 1; __stdout_f.buf = __stdout_buf;
	__stdout_f.buf_size = BUFSIZ; __stdout_f.is_write = 1;

	/* stderr intentionally unbuffered: flush on every write so errors
	 * appear immediately even if the process is about to crash */
	__stderr_f.fd = 2; __stderr_f.buf = __stderr_buf;
	__stderr_f.buf_size = 0; __stderr_f.is_write = 1;
}

static int raw_flush(FILE *f)
{
	size_t off = 0;
	while (off < f->buf_pos) {
		ssize_t n = write(f->fd, f->buf + off, f->buf_pos - off);
		if (n < 0) { f->err = 1; return EOF; }
		off += (size_t)n;
	}
	f->buf_pos = 0;
	return 0;
}

int fflush(FILE *f)
{
	if (!f) { /* flush all */
		fflush(stdout); fflush(stderr);
		return 0;
	}
	if (f->is_write) return raw_flush(f);
	return 0;
}

void __stdio_flush_all(void)
{
	fflush(NULL);
}

FILE *fopen(const char *path, const char *mode)
{
	int flags = 0;
	if (strcmp(mode, "r") == 0) flags = O_RDONLY;
	else if (strcmp(mode, "w") == 0) flags = O_WRONLY | O_CREAT | O_TRUNC;
	else if (strcmp(mode, "a") == 0) flags = O_WRONLY | O_CREAT | O_APPEND;
	else if (strcmp(mode, "r+") == 0) flags = O_RDWR;
	else if (strcmp(mode, "w+") == 0) flags = O_RDWR | O_CREAT | O_TRUNC;
	else { errno = EINVAL; return NULL; }

	int fd = open(path, flags, 0666);
	if (fd < 0) return NULL;

	int slot = -1;
	for (int i = 0; i < MAX_OPEN_FILES; i++)
		if (!__file_pool_used[i]) { slot = i; break; }
	if (slot < 0) { close(fd); errno = EMFILE; return NULL; }

	FILE *f = &__file_pool[slot];
	__file_pool_used[slot] = 1;
	memset(f, 0, sizeof(*f));
	f->fd = fd;
	f->buf = malloc(BUFSIZ);
	f->buf_size = BUFSIZ;
	f->is_write = (flags & (O_WRONLY | O_RDWR)) != 0 && strchr(mode, 'r') == NULL;
	return f;
}

int fclose(FILE *f)
{
	if (f->is_write) fflush(f);
	int ret = close(f->fd);
	for (int i = 0; i < MAX_OPEN_FILES; i++) {
		if (&__file_pool[i] == f) {
			free(f->buf);
			__file_pool_used[i] = 0;
			break;
		}
	}
	return ret;
}

size_t fwrite(const void *ptr, size_t size, size_t nmemb, FILE *f)
{
	size_t total = size * nmemb;
	const unsigned char *p = ptr;
	size_t written = 0;
	while (written < total) {
		if (f->buf_size == 0) { /* unbuffered, e.g. stderr */
			ssize_t n = write(f->fd, p + written, total - written);
			if (n < 0) { f->err = 1; break; }
			written += (size_t)n;
			continue;
		}
		size_t space = f->buf_size - f->buf_pos;
		size_t chunk = (total - written < space) ? total - written : space;
		memcpy(f->buf + f->buf_pos, p + written, chunk);
		f->buf_pos += chunk;
		written += chunk;
		if (f->buf_pos == f->buf_size)
			if (raw_flush(f) < 0) break;
	}
	return written / (size ? size : 1);
}

static int refill(FILE *f)
{
	f->buf_pos = 0;
	ssize_t n = read(f->fd, f->buf, f->buf_size);
	if (n <= 0) { f->eof = (n == 0); if (n < 0) f->err = 1; f->buf_len = 0; return EOF; }
	f->buf_len = (size_t)n;
	return 0;
}

size_t fread(void *ptr, size_t size, size_t nmemb, FILE *f)
{
	size_t total = size * nmemb;
	unsigned char *p = ptr;
	size_t got = 0;
	while (got < total) {
		if (f->buf_pos >= f->buf_len)
			if (refill(f) == EOF) break;
		size_t avail = f->buf_len - f->buf_pos;
		size_t chunk = (total - got < avail) ? total - got : avail;
		memcpy(p + got, f->buf + f->buf_pos, chunk);
		f->buf_pos += chunk;
		got += chunk;
	}
	return got / (size ? size : 1);
}

int fputc(int c, FILE *f)
{
	unsigned char b = (unsigned char)c;
	return (fwrite(&b, 1, 1, f) == 1) ? b : EOF;
}

int fputs(const char *s, FILE *f)
{
	size_t len = strlen(s);
	return (fwrite(s, 1, len, f) == len) ? 0 : EOF;
}

int fgetc(FILE *f)
{
	unsigned char b;
	return (fread(&b, 1, 1, f) == 1) ? b : EOF;
}

char *fgets(char *s, int size, FILE *f)
{
	int i = 0;
	int c;
	while (i < size - 1 && (c = fgetc(f)) != EOF) {
		s[i++] = (char)c;
		if (c == '\n') break;
	}
	if (i == 0 && f->eof) return NULL;
	s[i] = 0;
	return s;
}

int putchar(int c) { return fputc(c, stdout); }
int puts(const char *s) { fputs(s, stdout); return fputc('\n', stdout); }
int feof(FILE *f) { return f->eof; }
int ferror(FILE *f) { return f->err; }
