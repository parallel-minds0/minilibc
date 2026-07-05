#include "tls.h"
#include "stdlib.h"
#include "string.h"
#include "syscall.h"

struct tls_image __tls_image;

/* minimal ELF64 program header fields we need -- avoids pulling in a
 * full <elf.h> */
struct elf_phdr {
	unsigned int p_type;
	unsigned int p_flags;
	unsigned long p_offset;
	unsigned long p_vaddr;
	unsigned long p_paddr;
	unsigned long p_filesz;
	unsigned long p_memsz;
	unsigned long p_align;
};
#define PT_TLS 7

#define AT_NULL   0
#define AT_PHDR   3
#define AT_PHENT  4
#define AT_PHNUM  5

void __tls_scan_phdrs(void *auxv)
{
	unsigned long *av = auxv;
	unsigned long phdr = 0, phent = 0, phnum = 0;
	for (; av[0] != AT_NULL; av += 2) {
		if (av[0] == AT_PHDR) phdr = av[1];
		else if (av[0] == AT_PHENT) phent = av[1];
		else if (av[0] == AT_PHNUM) phnum = av[1];
	}
	if (!phdr || !phent) return;
	for (unsigned long i = 0; i < phnum; i++) {
		struct elf_phdr *ph = (struct elf_phdr *)(phdr + i * phent);
		if (ph->p_type == PT_TLS) {
			/* non-PIE static binary: p_vaddr is already the real
			 * runtime address, no load-bias adjustment needed */
			__tls_image.vaddr = (void *)ph->p_vaddr;
			__tls_image.filesz = ph->p_filesz;
			__tls_image.memsz = ph->p_memsz;
			__tls_image.align = ph->p_align ? ph->p_align : 8;
			return;
		}
	}
}

static size_t align_up(size_t v, size_t a)
{
	return (v + a - 1) & ~(a - 1);
}

void *__tls_new_block(void)
{
	size_t memsz = __tls_image.memsz;
	size_t align = __tls_image.align ? __tls_image.align : 8;
	/* variant II layout: [ .tdata/.tbss | tp -> self-ptr | current-pthread-ptr ] */
	size_t tls_area = align_up(memsz, align);
	size_t total = tls_area + 2 * sizeof(void *);
	long ret = syscall(SYS_mmap, 0, total, 0x1 | 0x2 /* PROT_READ|WRITE */,
	                    0x02 | 0x20 /* MAP_PRIVATE|ANONYMOUS */, -1, 0);
	if ((unsigned long)ret > -4096UL) return NULL;
	char *block = (char *)ret;
	void *tp = block + tls_area;
	if (__tls_image.memsz) {
		memcpy(block, __tls_image.vaddr, __tls_image.filesz);
		memset(block + __tls_image.filesz, 0,
		       __tls_image.memsz - __tls_image.filesz);
	}
	*(void **)tp = tp;                          /* ABI-required self-pointer */
	*(void **)((char *)tp + sizeof(void *)) = NULL; /* current-pthread slot */
	return tp;
}

void __tls_set_current_pthread(void *tp, void *pt)
{
	if (tp) *(void **)((char *)tp + sizeof(void *)) = pt;
}

void *__tls_current_pthread(void)
{
	void *tp;
	__asm__("mov %%fs:0, %0" : "=r"(tp));
	return *(void **)((char *)tp + sizeof(void *));
}
