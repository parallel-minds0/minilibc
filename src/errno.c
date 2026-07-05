#include "errno.h"
#include "syscall.h"

__thread int __errno_val;

/* Linux syscalls return -errno (a small negative number) on failure.
 * We can't just check "< 0" because valid pointers/offsets can look
 * negative when reinterpreted as signed -- but syscall errors are always
 * within -4095..-1, so that range check is the standard trick. */
long __syscall_ret(unsigned long r)
{
	if (r > -4096UL) {
		errno = -r;
		return -1;
	}
	return r;
}
