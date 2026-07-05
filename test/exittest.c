#include <stdio.h>
#include <pthread.h>

static void *worker(void *arg) {
	long id = (long)arg;
	if (id == 2) pthread_exit((void *)(long)999); /* early exit, not via return */
	return (void *)(id * 10);
}

int main(void) {
	pthread_t t[4];
	for (long i = 0; i < 4; i++) pthread_create(&t[i], NULL, worker, (void*)i);
	for (long i = 0; i < 4; i++) {
		void *ret;
		pthread_join(t[i], &ret);
		long expect = (i == 2) ? 999 : i * 10;
		printf("thread %ld ret=%ld (expect %ld) %s\n", i, (long)ret, expect,
		       (long)ret == expect ? "OK" : "MISMATCH");
	}
	return 0;
}
