#include "pthread.h"
#include "stdlib.h"
#include "tls.h"
#include "syscall.h"

struct pthread {
	void *tp;              /* this thread's TLS block, or NULL if the
	                         * binary has no __thread variables */
	void *stack;
	size_t stack_size;
	void *(*start_routine)(void *);
	void *arg;
	void *retval;
	int done;               /* explicit release-store completion flag,
	                          * set by trampoline after retval is
	                          * written -- join() waits on THIS via
	                          * acquire/release, rather than trusting
	                          * CLONE_CHILD_CLEARTID's kernel-side
	                          * futex-wake to be correctly ordered
	                          * relative to the retval write */
	int ctid;               /* still used for CLONE_CHILD_SETTID/CLEARTID
	                          * bookkeeping, but no longer the join gate */
};

extern long __clone(int (*fn)(void *), void *stack_top, int flags,
                     void *arg, int *ptid, void *tls, int *ctid);

#define CLONE_VM             0x00000100
#define CLONE_FS             0x00000200
#define CLONE_FILES          0x00000400
#define CLONE_SIGHAND        0x00000800
#define CLONE_THREAD         0x00010000
#define CLONE_SYSVSEM        0x00040000
#define CLONE_SETTLS         0x00080000
#define CLONE_PARENT_SETTID  0x00100000
#define CLONE_CHILD_CLEARTID 0x00200000
#define CLONE_CHILD_SETTID   0x01000000

#define FUTEX_WAIT 0
#define FUTEX_WAKE 1

#define STACK_SIZE (2 * 1024 * 1024)

static int trampoline(void *p)
{
	struct pthread *pt = p;
	pt->retval = pt->start_routine(pt->arg);
	__atomic_store_n(&pt->done, 1, __ATOMIC_RELEASE);
	syscall(SYS_futex, &pt->done, FUTEX_WAKE, 0x7fffffff, 0, 0, 0);
	return 0;
}

int pthread_create(pthread_t *thread, const pthread_attr_t *attr,
                    void *(*start_routine)(void *), void *arg)
{
	(void)attr;
	struct pthread *pt = malloc(sizeof(*pt));
	if (!pt) return -1;
	pt->stack_size = STACK_SIZE;
	pt->stack = malloc(pt->stack_size); /* mmap-backed, page aligned enough */
	pt->start_routine = start_routine;
	pt->arg = arg;
	pt->retval = NULL;
	pt->done = 0;
	pt->ctid = 0;
	pt->tp = __tls_image.memsz ? __tls_new_block() : NULL;
	__tls_set_current_pthread(pt->tp, pt);

	void *stack_top = (char *)pt->stack + pt->stack_size;
	long flags = CLONE_VM | CLONE_FS | CLONE_FILES | CLONE_SIGHAND |
	             CLONE_THREAD | CLONE_SYSVSEM | CLONE_CHILD_CLEARTID |
	             CLONE_CHILD_SETTID | (pt->tp ? CLONE_SETTLS : 0);

	long ret = __clone(trampoline, stack_top, flags, pt, NULL, pt->tp,
	                    &pt->ctid);
	if (ret < 0) {
		free(pt->stack);
		free(pt);
		return -1;
	}
	*thread = pt;
	return 0;
}

int pthread_join(pthread_t thread, void **retval)
{
	struct pthread *pt = thread;
	while (!__atomic_load_n(&pt->done, __ATOMIC_ACQUIRE))
		syscall(SYS_futex, &pt->done, FUTEX_WAIT, 0, 0, 0, 0);
	if (retval) *retval = pt->retval;
	free(pt->stack);
	free(pt);
	return 0;
}

pthread_t pthread_self(void)
{
	void *pt = __tls_current_pthread();
	if (pt) return (pthread_t)pt;
	/* main thread has no struct pthread -- fall back to its TLS
	 * pointer as a stable, unique-enough identity for comparisons */
	void *tp;
	__asm__("mov %%fs:0, %0" : "=r"(tp));
	return (pthread_t)tp;
}

void pthread_exit(void *retval)
{
	struct pthread *pt = __tls_current_pthread();
	if (pt) {
		pt->retval = retval;
		__atomic_store_n(&pt->done, 1, __ATOMIC_RELEASE);
		syscall(SYS_futex, &pt->done, FUTEX_WAKE, 0x7fffffff, 0, 0, 0);
	}
	/* main thread has no struct pthread (nothing joins it), or the
	 * binary has no TLS image at all -- either way, just terminate */
	syscall(SYS_exit_thread, 0);
	__builtin_unreachable();
}

int pthread_mutex_init(pthread_mutex_t *m, void *attr)
{
	(void)attr;
	m->state = 0;
	return 0;
}

int pthread_mutex_lock(pthread_mutex_t *m)
{
	int zero = 0;
	if (__atomic_compare_exchange_n(&m->state, &zero, 1, 0,
	                                 __ATOMIC_ACQUIRE, __ATOMIC_RELAXED))
		return 0;
	for (;;) {
		int old = __atomic_exchange_n(&m->state, 2, __ATOMIC_ACQUIRE);
		if (old == 0) return 0;
		syscall(SYS_futex, &m->state, FUTEX_WAIT, 2, 0, 0, 0);
	}
}

int pthread_mutex_trylock(pthread_mutex_t *m)
{
	int zero = 0;
	return __atomic_compare_exchange_n(&m->state, &zero, 1, 0,
	         __ATOMIC_ACQUIRE, __ATOMIC_RELAXED) ? 0 : -1;
}

int pthread_mutex_unlock(pthread_mutex_t *m)
{
	int old = __atomic_exchange_n(&m->state, 0, __ATOMIC_RELEASE);
	if (old == 2)
		syscall(SYS_futex, &m->state, FUTEX_WAKE, 1, 0, 0, 0);
	return 0;
}

int pthread_mutex_destroy(pthread_mutex_t *m) { (void)m; return 0; }

/* condvars: minimal seq-counter design. Not robust against the ABA-ish
 * race where the counter wraps exactly one full 2^32 cycle between wait
 * and wake, which is exactly what real implementations use a generation
 * counter with a bound wait to avoid -- acceptable for a minimal libc. */
int pthread_cond_init(pthread_cond_t *c, void *attr) { (void)attr; c->seq = 0; return 0; }

int pthread_cond_wait(pthread_cond_t *c, pthread_mutex_t *m)
{
	int seq = __atomic_load_n(&c->seq, __ATOMIC_ACQUIRE);
	pthread_mutex_unlock(m);
	syscall(SYS_futex, &c->seq, FUTEX_WAIT, seq, 0, 0, 0);
	pthread_mutex_lock(m);
	return 0;
}

int pthread_cond_signal(pthread_cond_t *c)
{
	__atomic_fetch_add(&c->seq, 1, __ATOMIC_ACQ_REL);
	syscall(SYS_futex, &c->seq, FUTEX_WAKE, 1, 0, 0, 0);
	return 0;
}

int pthread_cond_broadcast(pthread_cond_t *c)
{
	__atomic_fetch_add(&c->seq, 1, __ATOMIC_ACQ_REL);
	syscall(SYS_futex, &c->seq, FUTEX_WAKE, 0x7fffffff, 0, 0, 0);
	return 0;
}
