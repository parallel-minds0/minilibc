#include <stdio.h>
#include <dl.h>

int main(void) {
	void *h = dlopen("libmain.so", RTLD_NOW);
	if (!h) { printf("dlopen(libmain.so) FAILED\n"); return 1; }
	printf("dlopen ok\n");

	typedef int (*fn)(int);
	fn use_dep = (fn)dlsym(h, "use_dep");
	if (!use_dep) { printf("dlsym(use_dep) FAILED\n"); return 1; }

	int r = use_dep(10); /* should call dep_double(10)+1 = 21, requiring
	                       * a resolved cross-module DT_NEEDED call */
	printf("use_dep(10) = %d (expect 21)\n", r);
	return r == 21 ? 0 : 1;
}
