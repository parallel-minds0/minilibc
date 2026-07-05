#include "sys/socket.h"
#include "syscall.h"
#include "../arch/x86_64/net_syscalls.h"

int socket(int domain, int type, int protocol)
{
	return (int)__syscall_ret(syscall(SYS_socket, domain, type, protocol));
}
int bind(int fd, const struct sockaddr *addr, socklen_t len)
{
	return (int)__syscall_ret(syscall(SYS_bind, fd, addr, len));
}
int connect(int fd, const struct sockaddr *addr, socklen_t len)
{
	return (int)__syscall_ret(syscall(SYS_connect, fd, addr, len));
}
int listen(int fd, int backlog)
{
	return (int)__syscall_ret(syscall(SYS_listen, fd, backlog));
}
int accept(int fd, struct sockaddr *addr, socklen_t *len)
{
	return (int)__syscall_ret(syscall(SYS_accept, fd, addr, len));
}
ssize_t send(int fd, const void *buf, size_t n, int flags)
{
	return __syscall_ret(syscall(SYS_sendto, fd, buf, n, flags, 0, 0));
}
ssize_t recv(int fd, void *buf, size_t n, int flags)
{
	return __syscall_ret(syscall(SYS_recvfrom, fd, buf, n, flags, 0, 0));
}
ssize_t sendto(int fd, const void *buf, size_t n, int flags,
               const struct sockaddr *addr, socklen_t len)
{
	return __syscall_ret(syscall(SYS_sendto, fd, buf, n, flags, addr, len));
}
ssize_t recvfrom(int fd, void *buf, size_t n, int flags,
                  struct sockaddr *addr, socklen_t *len)
{
	return __syscall_ret(syscall(SYS_recvfrom, fd, buf, n, flags, addr, len));
}
int setsockopt(int fd, int level, int optname, const void *val, socklen_t len)
{
	return (int)__syscall_ret(syscall(SYS_setsockopt, fd, level, optname, val, len));
}
int shutdown(int fd, int how)
{
	return (int)__syscall_ret(syscall(SYS_shutdown, fd, how));
}

unsigned short htons(unsigned short v) { return (unsigned short)((v << 8) | (v >> 8)); }
unsigned short ntohs(unsigned short v) { return htons(v); }
unsigned int htonl(unsigned int v)
{
	return ((v & 0xff) << 24) | ((v & 0xff00) << 8) |
	       ((v >> 8) & 0xff00) | ((v >> 24) & 0xff);
}
unsigned int ntohl(unsigned int v) { return htonl(v); }
