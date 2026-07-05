#include "stdlib.h"
#include "tls.h"
#include "syscall.h"

char **environ;

extern int main(int argc, char **argv, char **envp);
void __stdio_init(void);

#define ARCH_SET_FS 0x1002

void __libc_start_main(long argc, char **argv, char **envp, void *auxv)
{
	environ = envp;
	__tls_scan_phdrs(auxv);
	if (__tls_image.memsz) {
		void *tp = __tls_new_block();
		if (tp) syscall(SYS_arch_prctl, ARCH_SET_FS, tp);
	}
	__stdio_init();
	int ret = main((int)argc, argv, envp);
	exit(ret);
}
