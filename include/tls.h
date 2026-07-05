#ifndef MINILIBC_TLS_H
#define MINILIBC_TLS_H
#include <stddef.h>

struct tls_image {
	void *vaddr;   /* PT_TLS p_vaddr: pointer to the .tdata initializer */
	size_t filesz; /* PT_TLS p_filesz: bytes to copy from vaddr */
	size_t memsz;  /* PT_TLS p_memsz: total .tdata+.tbss bytes */
	size_t align;  /* PT_TLS p_align */
};

/* Populated once at startup by scanning auxv/phdrs; zero memsz means
 * the binary has no __thread variables at all (image absent, not an
 * error -- errno's __thread var means this is never actually zero in
 * this libc, but keep the check anyway for robustness). */
extern struct tls_image __tls_image;

void __tls_scan_phdrs(void *auxv);

/* Allocates and initializes a fresh TLS block (variant II layout: the
 * thread pointer sits at the END of the block, .tdata/.tbss occupy the
 * negative-offset region below it, self-pointer word lives at *tp).
 * Returns the thread pointer value to hand to arch_prctl/CLONE_SETTLS. */
void *__tls_new_block(void);

/* Extra bookkeeping slot reserved alongside the ABI self-pointer, used
 * by pthread_create/pthread_exit so a thread can find its own
 * struct pthread from inside itself (needed for pthread_exit to know
 * where to write its return value). */
void __tls_set_current_pthread(void *tp, void *pt);
void *__tls_current_pthread(void);

#endif
