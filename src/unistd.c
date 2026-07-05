#include "unistd.h"
#include "syscall.h"
#include <stdarg.h>

ssize_t read(int fd, void *buf, size_t count)
{
	return __syscall_ret(syscall(SYS_read, fd, buf, count));
}

ssize_t write(int fd, const void *buf, size_t count)
{
	return __syscall_ret(syscall(SYS_write, fd, buf, count));
}

int open(const char *path, int flags, ...)
{
	int mode = 0;
	if (flags & O_CREAT) {
		va_list ap;
		va_start(ap, flags);
		mode = va_arg(ap, int);
		va_end(ap);
	}
	return __syscall_ret(syscall(SYS_open, path, flags, mode));
}

int close(int fd)
{
	return __syscall_ret(syscall(SYS_close, fd));
}

off_t lseek(int fd, off_t offset, int whence)
{
	return __syscall_ret(syscall(SYS_lseek, fd, offset, whence));
}
