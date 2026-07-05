#ifndef MINILIBC_SETJMP_H
#define MINILIBC_SETJMP_H

/* rbx, rbp, r12-r15, rsp, return address = 7 slots */
typedef unsigned long jmp_buf[8];

int setjmp(jmp_buf env);
void longjmp(jmp_buf env, int val) __attribute__((noreturn));

#endif
