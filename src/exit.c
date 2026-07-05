#include "stdlib.h"
#include "syscall.h"

#define MAX_ATEXIT 32
static void (*atexit_fns[MAX_ATEXIT])(void);
static int atexit_count;

void __stdio_flush_all(void); /* defined in stdio.c */

int atexit(void (*fn)(void))
{
	if (atexit_count >= MAX_ATEXIT)
		return -1;
	atexit_fns[atexit_count++] = fn;
	return 0;
}

void _exit(int status)
{
	syscall(SYS_exit_group, status);
	__builtin_unreachable();
}

void exit(int status)
{
	while (atexit_count > 0)
		atexit_fns[--atexit_count]();
	__stdio_flush_all();
	_exit(status);
}

void abort(void)
{
	syscall(SYS_kill, syscall(SYS_getpid), 6 /* SIGABRT */);
	_exit(134);
}
