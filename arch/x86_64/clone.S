/* long __clone(int (*fn)(void*), void *stack_top, int flags, void *arg,
 *              int *ptid, void *tls, int *ctid);
 * SysV regs on entry: rdi=fn rsi=stack_top rdx=flags rcx=arg r8=ptid
 * r9=tls, ctid=8(%rsp) (7th arg, passed on stack).
 *
 * After the clone syscall, the CHILD's rsp is switched by the kernel to
 * whatever we pass as newsp -- none of the parent's C stack (including
 * its local variables fn/arg) is reachable from there. So we stash fn
 * and arg on the new child stack ourselves before the syscall, and the
 * child branch below reads them back with plain pop instructions. */
	.text
	.global __clone
	.type __clone,@function
__clone:
	and $-16, %rsi
	sub $16, %rsi
	mov %rcx, 0(%rsi)      /* arg */
	mov %rdi, 8(%rsi)      /* fn */
	mov 8(%rsp), %r10      /* ctid (7th arg, from caller's stack) */
	mov %r8, %r11          /* save ptid (r8 about to be overwritten) */
	mov %rdx, %rdi          /* flags */
	mov %r9, %r8              /* tls */
	mov %r11, %rdx             /* ptid */
	mov $56, %eax                /* SYS_clone */
	syscall
	test %rax, %rax
	jnz 1f                        /* parent (or error): just return */

	/* child: fresh stack, no valid frame pointer chain above us */
	xor %ebp, %ebp
	pop %rdi               /* arg */
	pop %rax                /* fn */
	call *%rax
	mov %eax, %edi           /* fn's return value -> exit status */
	mov $60, %eax              /* SYS_exit: kill this thread only, not
	                             * the whole group (that's exit_group) */
	syscall
1:
	ret
