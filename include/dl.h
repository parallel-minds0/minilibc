#ifndef MINILIBC_DL_H
#define MINILIBC_DL_H

struct dl_handle {
	void *base;
	long bias;
	char *strtab;
	void *symtab;      /* struct elf64_sym*, kept void* to avoid
	                     * exposing the ELF structs in the public header */
	unsigned int nsyms;
};

#define RTLD_NOW 2

void *dlopen(const char *path, int flags);
void *dlsym(void *handle, const char *name);

#endif
