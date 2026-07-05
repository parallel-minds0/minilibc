#ifndef MINILIBC_SOCKET_H
#define MINILIBC_SOCKET_H
#include <stddef.h>
#include "../unistd.h"

typedef unsigned int socklen_t;
typedef unsigned short sa_family_t;

struct sockaddr {
	sa_family_t sa_family;
	char sa_data[14];
};

/* IPv4 */
struct in_addr { unsigned int s_addr; };
struct sockaddr_in {
	sa_family_t sin_family;
	unsigned short sin_port;   /* network byte order */
	struct in_addr sin_addr;
	char sin_zero[8];
};

/* IPv6 -- literal/hosts-file/AAAA support only, no scope-id handling,
 * no multicast/flow-label use beyond zeroing them */
struct in6_addr { unsigned char s6_addr[16]; };
struct sockaddr_in6 {
	sa_family_t sin6_family;
	unsigned short sin6_port;
	unsigned int sin6_flowinfo;
	struct in6_addr sin6_addr;
	unsigned int sin6_scope_id;
};

#define AF_INET  2
#define AF_UNIX  1
#define AF_INET6 10
#define AF_UNSPEC 0
#define SOCK_STREAM 1
#define SOCK_DGRAM  2
#define SOL_SOCKET  1
#define SO_REUSEADDR 2
#define SO_RCVTIMEO 20

struct timeval { long tv_sec; long tv_usec; };

int socket(int domain, int type, int protocol);
int bind(int fd, const struct sockaddr *addr, socklen_t len);
int connect(int fd, const struct sockaddr *addr, socklen_t len);
int listen(int fd, int backlog);
int accept(int fd, struct sockaddr *addr, socklen_t *len);
ssize_t send(int fd, const void *buf, size_t n, int flags);
ssize_t recv(int fd, void *buf, size_t n, int flags);
ssize_t sendto(int fd, const void *buf, size_t n, int flags,
               const struct sockaddr *addr, socklen_t len);
ssize_t recvfrom(int fd, void *buf, size_t n, int flags,
                  struct sockaddr *addr, socklen_t *len);
int setsockopt(int fd, int level, int optname, const void *val, socklen_t len);
int shutdown(int fd, int how);

unsigned short htons(unsigned short v);
unsigned short ntohs(unsigned short v);
unsigned int htonl(unsigned int v);
unsigned int ntohl(unsigned int v);

#endif
