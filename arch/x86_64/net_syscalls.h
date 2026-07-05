#ifndef MINILIBC_NET_SYSCALLS_H
#define MINILIBC_NET_SYSCALLS_H
/* x86_64 has dedicated syscall numbers for socket ops (unlike i386's
 * single socketcall multiplexer) */
#define SYS_socket   41
#define SYS_connect  42
#define SYS_accept   43
#define SYS_sendto   44
#define SYS_recvfrom 45
#define SYS_sendmsg  46
#define SYS_recvmsg  47
#define SYS_shutdown 48
#define SYS_bind     49
#define SYS_listen   50
#define SYS_setsockopt 54
#define SYS_getsockopt 55
#endif
