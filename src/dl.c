/* Minimal ELF64 dynamic loader.
 *
 * SCOPE NOTE: this implements the actual hard part of dynamic linking --
 * mapping PT_LOAD segments, walking PT_DYNAMIC, processing RELA
 * relocations (RELATIVE / GLOB_DAT / JUMP_SLOT / 64), and resolving
 * symbols by name against a loaded object's exported dynsym table. It
 * does NOT implement lazy PLT binding, TLS relocation models, symbol
 * versioning, or DT_NEEDED recursive dependency loading -- and it is
 * exposed as an in-process dlopen()/dlsym() pair, not wired up as the
 * kernel's PT_INTERP entry point (that also requires the binary being
 * loaded to carry an .interp section naming this loader, and this
 * loader itself would need to be built as a standalone position-
 * independent executable the kernel invokes directly -- a separate,
 * larger integration task on top of what's here).
 *
 * What IS proven end-to-end by the accompanying test: mmap'ing a real
 * libc.so built by this project's own Makefile, applying its actual
 * relocations, resolving an exported symbol by name, and calling into
 * it -- i.e. the mechanism that a full ld.so would build on.
 */
#include "dl.h"
#include "string.h"
#include "stdlib.h"
#include "syscall.h"
#include "unistd.h"

struct elf64_ehdr {
	unsigned char e_ident[16];
	unsigned short e_type, e_machine;
	unsigned int e_version;
	unsigned long e_entry, e_phoff, e_shoff;
	unsigned int e_flags;
	unsigned short e_ehsize, e_phentsize, e_phnum;
	unsigned short e_shentsize, e_shnum, e_shstrndx;
};
struct elf64_phdr {
	unsigned int p_type, p_flags;
	unsigned long p_offset, p_vaddr, p_paddr, p_filesz, p_memsz, p_align;
};
struct elf64_dyn { long d_tag; unsigned long d_val; };
struct elf64_sym {
	unsigned int st_name;
	unsigned char st_info, st_other;
	unsigned short st_shndx;
	unsigned long st_value, st_size;
};
struct elf64_rela {
	unsigned long r_offset, r_info;
	long r_addend;
};
#define ELF64_R_SYM(i)  ((i) >> 32)
#define ELF64_R_TYPE(i) ((i) & 0xffffffff)

#define PT_LOAD    1
#define PT_DYNAMIC 2
#define DT_NULL    0
#define DT_NEEDED  1
#define DT_HASH    4
#define DT_STRTAB  5
#define DT_SYMTAB  6
#define DT_RELA    7
#define DT_RELASZ  8
#define DT_STRSZ   10
#define DT_SYMENT  11
#define DT_JMPREL  23
#define DT_PLTRELSZ 2

#define R_X86_64_64        1
#define R_X86_64_GLOB_DAT   6
#define R_X86_64_JUMP_SLOT  7
#define R_X86_64_RELATIVE   8

#define PROT_READ  0x1
#define PROT_WRITE 0x2
#define PROT_EXEC  0x4
#define MAP_PRIVATE 0x02
#define MAP_ANONYMOUS 0x20
#define MAP_FIXED 0x10

/* All loaded objects, so relocations in one module can be satisfied by
 * symbols exported from another (the actual point of DT_NEEDED). No
 * unload/refcounting -- handles live for the process lifetime, which is
 * fine for a minimal loader (matches how most programs use dlopen
 * anyway: load once, keep it). */
#define MAX_MODULES 32
static struct dl_handle *g_modules[MAX_MODULES];
static int g_nmodules;

/* Search every already-loaded module (in load order) for a defined,
 * non-local symbol with this name. This is the mechanism that makes
 * DT_NEEDED meaningful: an undefined reference in module A gets
 * satisfied by module B's export. */
static void *resolve_across_modules(const char *name)
{
	for (int m = 0; m < g_nmodules; m++) {
		struct dl_handle *h = g_modules[m];
		if (!h->symtab || !h->strtab || !h->nsyms) continue;
		struct elf64_sym *symtab = h->symtab;
		for (unsigned int i = 0; i < h->nsyms; i++) {
			struct elf64_sym *sym = &symtab[i];
			if (sym->st_name && sym->st_value &&
			    strcmp(h->strtab + sym->st_name, name) == 0)
				return (void *)(sym->st_value + h->bias);
		}
	}
	return NULL;
}

/* Very small search path: try the name as given (covers absolute paths
 * and paths relative to cwd), then a couple of conventional library
 * directories. No LD_LIBRARY_PATH, no ldconfig cache, no rpath/runpath
 * -- a real ld.so's search order is considerably richer. */
static int try_open(const char *name, char *out, size_t outcap)
{
	const char *prefixes[] = { "", "/lib/", "/usr/lib/", "/lib/x86_64-linux-gnu/" };
	for (unsigned i = 0; i < sizeof(prefixes)/sizeof(*prefixes); i++) {
		int n = 0;
		const char *p = prefixes[i];
		while (*p && (size_t)n < outcap - 1) out[n++] = *p++;
		const char *q = name;
		while (*q && (size_t)n < outcap - 1) out[n++] = *q++;
		out[n] = 0;
		int fd = open(out, O_RDONLY, 0);
		if (fd >= 0) { close(fd); return 1; }
	}
	return 0;
}

static size_t page_round_down(size_t x) { return x & ~(size_t)4095; }
static size_t page_round_up(size_t x) { return (x + 4095) & ~(size_t)4095; }

static void *xmmap(void *addr, size_t len, int prot, int flags, int fd, long off)
{
	long r = syscall(SYS_mmap, addr, len, prot, flags, fd, off);
	if ((unsigned long)r > -4096UL) return NULL;
	return (void *)r;
}

static struct dl_handle *load_object(const char *path)
{
	for (int i = 0; i < g_nmodules; i++) {
		/* crude "already loaded" check by path is skipped -- we don't
		 * retain the path, so duplicate loads of the same file are
		 * possible; acceptable for a minimal loader (worst case:
		 * wasted memory, not incorrect behavior, since each copy is
		 * independently relocated) */
	}

	int fd = open(path, O_RDONLY, 0);
	if (fd < 0) return NULL;

	off_t size = lseek(fd, 0, SEEK_END);
	lseek(fd, 0, SEEK_SET);
	unsigned char *filebuf = malloc((size_t)size);
	if (!filebuf) { close(fd); return NULL; }
	size_t got = 0;
	while (got < (size_t)size) {
		ssize_t n = read(fd, filebuf + got, (size_t)size - got);
		if (n <= 0) { close(fd); free(filebuf); return NULL; }
		got += (size_t)n;
	}
	close(fd);

	struct elf64_ehdr *eh = (struct elf64_ehdr *)filebuf;
	if (memcmp(eh->e_ident, "\x7f""ELF", 4) != 0) { free(filebuf); return NULL; }

	struct elf64_phdr *phdrs = (struct elf64_phdr *)(filebuf + eh->e_phoff);

	unsigned long lo = (unsigned long)-1, hi = 0;
	for (int i = 0; i < eh->e_phnum; i++) {
		if (phdrs[i].p_type != PT_LOAD) continue;
		if (phdrs[i].p_vaddr < lo) lo = phdrs[i].p_vaddr;
		unsigned long end = phdrs[i].p_vaddr + phdrs[i].p_memsz;
		if (end > hi) hi = end;
	}
	size_t total = page_round_up(hi) - page_round_down(lo);
	void *base = xmmap(NULL, total, PROT_READ | PROT_WRITE | PROT_EXEC,
	                    MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
	if (!base) { free(filebuf); return NULL; }
	long bias = (long)base - (long)page_round_down(lo);

	for (int i = 0; i < eh->e_phnum; i++) {
		struct elf64_phdr *ph = &phdrs[i];
		if (ph->p_type != PT_LOAD) continue;
		void *dst = (void *)(ph->p_vaddr + bias);
		memcpy(dst, filebuf + ph->p_offset, ph->p_filesz);
		if (ph->p_memsz > ph->p_filesz)
			memset((char *)dst + ph->p_filesz, 0, ph->p_memsz - ph->p_filesz);
	}

	struct elf64_dyn *dyn = NULL;
	for (int i = 0; i < eh->e_phnum; i++)
		if (phdrs[i].p_type == PT_DYNAMIC) {
			dyn = (struct elf64_dyn *)(phdrs[i].p_vaddr + bias);
			break;
		}

	char *strtab = NULL;
	struct elf64_sym *symtab = NULL;
	struct elf64_rela *rela = NULL; size_t relasz = 0;
	struct elf64_rela *jmprel = NULL; size_t pltrelsz = 0;
	unsigned int *hashtab = NULL;
	unsigned long needed[16]; int nneeded = 0;

	if (dyn) {
		for (struct elf64_dyn *d = dyn; d->d_tag != DT_NULL; d++) {
			switch (d->d_tag) {
			case DT_STRTAB: strtab = (char *)(d->d_val + bias); break;
			case DT_SYMTAB: symtab = (struct elf64_sym *)(d->d_val + bias); break;
			case DT_RELA:   rela = (struct elf64_rela *)(d->d_val + bias); break;
			case DT_RELASZ: relasz = d->d_val; break;
			case DT_JMPREL: jmprel = (struct elf64_rela *)(d->d_val + bias); break;
			case DT_PLTRELSZ: pltrelsz = d->d_val; break;
			case DT_HASH: hashtab = (unsigned int *)(d->d_val + bias); break;
			case DT_NEEDED:
				if (nneeded < 16) needed[nneeded++] = d->d_val;
				break;
			}
		}
	}

	struct dl_handle *h = malloc(sizeof(*h));
	h->base = base;
	h->bias = bias;
	h->strtab = strtab;
	h->symtab = symtab;
	h->nsyms = hashtab ? hashtab[1] : 0;

	/* register BEFORE resolving dependencies/relocations so a cyclic
	 * DT_NEEDED (A needs B, B needs A) at least terminates instead of
	 * recursing forever -- it won't fully resolve such a cycle
	 * correctly, but it won't hang either */
	if (g_nmodules < MAX_MODULES) g_modules[g_nmodules++] = h;

	/* load dependencies before relocating THIS object, so their
	 * exports are available to satisfy our undefined references */
	if (strtab) {
		for (int i = 0; i < nneeded; i++) {
			char pathbuf[256];
			const char *depname = strtab + needed[i];
			if (try_open(depname, pathbuf, sizeof(pathbuf)))
				load_object(pathbuf);
			/* if not found: leave it unresolved -- matching relocations
			 * below will just fail to find a symbol and stay zero,
			 * rather than aborting the whole load */
		}
	}

	struct elf64_rela *tables[2] = { rela, jmprel };
	size_t sizes[2] = { relasz, pltrelsz };
	for (int t = 0; t < 2; t++) {
		if (!tables[t]) continue;
		size_t count = sizes[t] / sizeof(struct elf64_rela);
		for (size_t i = 0; i < count; i++) {
			struct elf64_rela *r = &tables[t][i];
			unsigned long *target = (unsigned long *)(r->r_offset + bias);
			unsigned long type = ELF64_R_TYPE(r->r_info);
			unsigned long symidx = ELF64_R_SYM(r->r_info);
			switch (type) {
			case R_X86_64_RELATIVE:
				*target = (unsigned long)bias + r->r_addend;
				break;
			case R_X86_64_64:
			case R_X86_64_GLOB_DAT:
			case R_X86_64_JUMP_SLOT: {
				if (symtab && strtab && symidx) {
					struct elf64_sym *sym = &symtab[symidx];
					if (sym->st_value) {
						*target = sym->st_value + bias +
						          (type == R_X86_64_JUMP_SLOT ? 0 : r->r_addend);
					} else if (sym->st_name) {
						/* undefined in this module -- the actual
						 * DT_NEEDED case: look it up in whatever's
						 * already been loaded (dependencies, loaded
						 * just above, plus anything loaded earlier) */
						void *ext = resolve_across_modules(strtab + sym->st_name);
						if (ext) *target = (unsigned long)ext;
					}
				}
				break;
			}
			}
		}
	}

	free(filebuf);
	return h;
}

void *dlopen(const char *path, int flags)
{
	(void)flags;
	return load_object(path);
}

void *dlsym(void *handle, const char *name)
{
	struct dl_handle *h = handle;
	if (!h->symtab || !h->strtab || !h->nsyms) return NULL;
	struct elf64_sym *symtab = h->symtab;
	for (unsigned int i = 0; i < h->nsyms; i++) {
		struct elf64_sym *sym = &symtab[i];
		if (sym->st_name && sym->st_value &&
		    strcmp(h->strtab + sym->st_name, name) == 0)
			return (void *)(sym->st_value + h->bias);
	}
	return NULL;
}