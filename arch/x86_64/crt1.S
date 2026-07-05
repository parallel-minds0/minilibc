/* Entry point. The kernel jumps here with the initial stack laid out as:
 *   [rsp+0]  = argc
 *   [rsp+8]  = argv[0]
 *   ...
 *   [rsp+8+8*argc] = NULL
 *   followed by envp[], NULL, then the auxv
 * No return address, no valid rbp -- this is not a normal C function.
 * We grab argc/argv/envp and hand off to __libc_start_main in C, which
 * does the rest (this keeps everything except this handoff portable). */
	.text
	.global _start
	.type _start,@function
_start:
	xor %ebp, %ebp
	mov (%rsp), %rdi        /* argc */
	lea 8(%rsp), %rsi       /* argv */
	lea 8(%rsi,%rdi,8), %rdx /* envp = argv + argc + 1 */
	mov %rdx, %rcx           /* walk envp to find its NULL terminator... */
1:	cmpq $0, (%rcx)
	je 2f
	add $8, %rcx
	jmp 1b
2:	add $8, %rcx             /* ...auxv starts right after it */
	and $-16, %rsp
	call __libc_start_main
	hlt
