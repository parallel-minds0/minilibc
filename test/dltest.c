#include <stdio.h>
#include <dl.h>

int main(void)
{
	void *h = dlopen("libc.so", RTLD_NOW);
	if (!h) { printf("dlopen FAILED\n"); return 1; }
	printf("dlopen ok, handle=%p\n", h);

	typedef unsigned long (*strlen_fn)(const char *);
	strlen_fn my_strlen = (strlen_fn)dlsym(h, "strlen");
	if (!my_strlen) { printf("dlsym(strlen) FAILED\n"); return 1; }
	unsigned long len = my_strlen("hello from a dynamically loaded function");
	printf("dlsym'd strlen(...) = %lu (expect 40)\n", len);

	typedef int (*atoi_fn)(const char *);
	atoi_fn my_atoi = (atoi_fn)dlsym(h, "atoi");
	if (!my_atoi) { printf("dlsym(atoi) FAILED\n"); return 1; }
	int v = my_atoi("4242");
	printf("dlsym'd atoi(\"4242\") = %d (expect 4242)\n", v);

	typedef unsigned short (*htons_fn)(unsigned short);
	htons_fn my_htons = (htons_fn)dlsym(h, "htons");
	unsigned short hv = my_htons(0x1234);
	printf("dlsym'd htons(0x1234) = 0x%04x (expect 0x3412)\n", hv);

	void *missing = dlsym(h, "this_symbol_does_not_exist");
	printf("dlsym(nonexistent) = %p (expect (nil))\n", missing);

	return (len == 40 && v == 4242 && hv == 0x3412 && !missing) ? 0 : 1;
}
