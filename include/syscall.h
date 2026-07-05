#ifndef MINILIBC_SYSCALL_H
#define MINILIBC_SYSCALL_H

#include "../arch/x86_64/syscall_arch.h"

/* NARGS below counts the TOTAL arguments passed to syscall(...), i.e.
 * the syscall number plus however many real args follow. __SC_CALLn is
 * named to match that total, so syscall(SYS_write, fd, buf, len) has
 * 4 total args and dispatches to __SC_CALL4 -> __syscall3 (3 real args). */
#define __SC_NARG(_1,_2,_3,_4,_5,_6,_7,N,...) N
#define __SC_NARGS(...) __SC_NARG(__VA_ARGS__,7,6,5,4,3,2,1)

#define __SC_CALL1(n)                   __syscall0((long)(n))
#define __SC_CALL2(n,a)                 __syscall1((long)(n),(long)(a))
#define __SC_CALL3(n,a,b)               __syscall2((long)(n),(long)(a),(long)(b))
#define __SC_CALL4(n,a,b,c)             __syscall3((long)(n),(long)(a),(long)(b),(long)(c))
#define __SC_CALL5(n,a,b,c,d)           __syscall4((long)(n),(long)(a),(long)(b),(long)(c),(long)(d))
#define __SC_CALL6(n,a,b,c,d,e)         __syscall5((long)(n),(long)(a),(long)(b),(long)(c),(long)(d),(long)(e))
#define __SC_CALL7(n,a,b,c,d,e,f)       __syscall6((long)(n),(long)(a),(long)(b),(long)(c),(long)(d),(long)(e),(long)(f))

#define __SC_DISPATCH(N) __SC_CALL##N
#define __SC_DISPATCH2(N) __SC_DISPATCH(N)

/* syscall(SYS_write, fd, buf, len) style, arity inferred automatically */
#define syscall(...) __SC_DISPATCH2(__SC_NARGS(__VA_ARGS__))(__VA_ARGS__)

/* raw syscalls return -errno on failure; this helper turns that into
 * a -1 return + errno set, matching normal libc convention. */
long __syscall_ret(unsigned long r);

#endif
