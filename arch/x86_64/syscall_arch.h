/* x86_64 Linux syscall ABI: syscall number in rax, args in rdi, rsi, rdx,
 * r10, r8, r9. Return value in rax. rcx and r11 are clobbered by the
 * syscall instruction itself. This is the ONLY place that should contain
 * arch-specific asm for the syscall path -- everything above this layer
 * is portable C. */
#ifndef MINILIBC_SYSCALL_ARCH_H
#define MINILIBC_SYSCALL_ARCH_H

static inline long __syscall0(long n)
{
	unsigned long ret;
	__asm__ __volatile__("syscall" : "=a"(ret) : "a"(n)
	                      : "rcx", "r11", "memory");
	return ret;
}

static inline long __syscall1(long n, long a1)
{
	unsigned long ret;
	__asm__ __volatile__("syscall" : "=a"(ret) : "a"(n), "D"(a1)
	                      : "rcx", "r11", "memory");
	return ret;
}

static inline long __syscall2(long n, long a1, long a2)
{
	unsigned long ret;
	__asm__ __volatile__("syscall" : "=a"(ret)
	                      : "a"(n), "D"(a1), "S"(a2)
	                      : "rcx", "r11", "memory");
	return ret;
}

static inline long __syscall3(long n, long a1, long a2, long a3)
{
	unsigned long ret;
	__asm__ __volatile__("syscall" : "=a"(ret)
	                      : "a"(n), "D"(a1), "S"(a2), "d"(a3)
	                      : "rcx", "r11", "memory");
	return ret;
}

static inline long __syscall4(long n, long a1, long a2, long a3, long a4)
{
	unsigned long ret;
	register long r10 __asm__("r10") = a4;
	__asm__ __volatile__("syscall" : "=a"(ret)
	                      : "a"(n), "D"(a1), "S"(a2), "d"(a3), "r"(r10)
	                      : "rcx", "r11", "memory");
	return ret;
}

static inline long __syscall5(long n, long a1, long a2, long a3, long a4,
                               long a5)
{
	unsigned long ret;
	register long r10 __asm__("r10") = a4;
	register long r8 __asm__("r8") = a5;
	__asm__ __volatile__("syscall" : "=a"(ret)
	                      : "a"(n), "D"(a1), "S"(a2), "d"(a3), "r"(r10),
	                        "r"(r8)
	                      : "rcx", "r11", "memory");
	return ret;
}

static inline long __syscall6(long n, long a1, long a2, long a3, long a4,
                               long a5, long a6)
{
	unsigned long ret;
	register long r10 __asm__("r10") = a4;
	register long r8 __asm__("r8") = a5;
	register long r9 __asm__("r9") = a6;
	__asm__ __volatile__("syscall" : "=a"(ret)
	                      : "a"(n), "D"(a1), "S"(a2), "d"(a3), "r"(r10),
	                        "r"(r8), "r"(r9)
	                      : "rcx", "r11", "memory");
	return ret;
}

/* x86_64 Linux syscall numbers we actually use */
#define SYS_read         0
#define SYS_write        1
#define SYS_open         2
#define SYS_close        3
#define SYS_mmap         9
#define SYS_mprotect    10
#define SYS_munmap      11
#define SYS_brk         12
#define SYS_rt_sigaction 13
#define SYS_ioctl       16
#define SYS_writev      20
#define SYS_lseek        8
#define SYS_exit        60
#define SYS_exit_group  231
#define SYS_getpid      39
#define SYS_kill        62
#define SYS_fstat        5
#define SYS_getcwd      79
#define SYS_gettimeofday 96
#define SYS_clock_gettime 228
#define SYS_openat     257
#define SYS_unlinkat   263
#define SYS_arch_prctl 158
#define SYS_clone      56
#define SYS_futex      202
#define SYS_set_tid_address 218
#define SYS_exit_thread 60

#endif
