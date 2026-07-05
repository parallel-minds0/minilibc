#include "stdlib.h"
#include "string.h"
#include "syscall.h"

/* Deliberately simple: each allocation gets its own mmap region (rounded
 * up to a page), prefixed with a header. No free-list, no coalescing,
 * no sbrk/brk arena. This wastes memory on tiny allocations vs a real
 * bucketed allocator, but it's ~40 lines, never corrupts on double-free
 * patterns a bump allocator would, and munmap actually returns memory
 * to the OS. Good enough starting point; swap in a bucket allocator
 * later if you need small-alloc performance. */

#define PAGE_SIZE 4096
#define MAP_PRIVATE 0x02
#define MAP_ANONYMOUS 0x20
#define PROT_READ 0x1
#define PROT_WRITE 0x2

struct chunk_hdr {
	size_t size; /* total mmap'd size including this header */
};

static size_t round_up_page(size_t n)
{
	return (n + PAGE_SIZE - 1) & ~(size_t)(PAGE_SIZE - 1);
}

void *malloc(size_t size)
{
	if (size == 0) size = 1;
	size_t total = round_up_page(size + sizeof(struct chunk_hdr));
	long ret = syscall(SYS_mmap, 0, total, PROT_READ | PROT_WRITE,
	                    MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
	if (ret < 0 && (unsigned long)ret > -4096UL)
		return NULL; /* mmap failed */
	struct chunk_hdr *h = (struct chunk_hdr *)ret;
	h->size = total;
	return (void *)(h + 1);
}

void free(void *ptr)
{
	if (!ptr) return;
	struct chunk_hdr *h = (struct chunk_hdr *)ptr - 1;
	syscall(SYS_munmap, h, h->size);
}

void *calloc(size_t nmemb, size_t size)
{
	/* overflow check on nmemb*size */
	if (nmemb != 0 && size > (size_t)-1 / nmemb)
		return NULL;
	size_t total = nmemb * size;
	void *p = malloc(total);
	if (p) memset(p, 0, total);
	return p;
}

void *realloc(void *ptr, size_t size)
{
	if (!ptr) return malloc(size);
	if (size == 0) { free(ptr); return NULL; }
	struct chunk_hdr *h = (struct chunk_hdr *)ptr - 1;
	size_t old_usable = h->size - sizeof(struct chunk_hdr);
	if (size <= old_usable) return ptr; /* good enough, don't shrink */
	void *newp = malloc(size);
	if (!newp) return NULL;
	memcpy(newp, ptr, old_usable);
	free(ptr);
	return newp;
}
