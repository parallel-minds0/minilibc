#ifndef MINILIBC_PTHREAD_H
#define MINILIBC_PTHREAD_H
#include <stddef.h>

typedef struct pthread pthread_t_struct;
typedef pthread_t_struct *pthread_t;

typedef struct { int state; } pthread_mutex_t;
#define PTHREAD_MUTEX_INITIALIZER { 0 }

typedef struct { int seq; } pthread_cond_t;
#define PTHREAD_COND_INITIALIZER { 0 }

typedef struct { int unused; } pthread_attr_t;

int pthread_create(pthread_t *thread, const pthread_attr_t *attr,
                    void *(*start_routine)(void *), void *arg);
int pthread_join(pthread_t thread, void **retval);
pthread_t pthread_self(void);
void pthread_exit(void *retval) __attribute__((noreturn));

int pthread_mutex_init(pthread_mutex_t *m, void *attr);
int pthread_mutex_lock(pthread_mutex_t *m);
int pthread_mutex_unlock(pthread_mutex_t *m);
int pthread_mutex_trylock(pthread_mutex_t *m);
int pthread_mutex_destroy(pthread_mutex_t *m);

int pthread_cond_init(pthread_cond_t *c, void *attr);
int pthread_cond_wait(pthread_cond_t *c, pthread_mutex_t *m);
int pthread_cond_signal(pthread_cond_t *c);
int pthread_cond_broadcast(pthread_cond_t *c);

#endif
