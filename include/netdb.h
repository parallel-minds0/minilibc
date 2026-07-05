#ifndef MINILIBC_NETDB_H
#define MINILIBC_NETDB_H
#include "sys/socket.h"

struct addrinfo {
	int ai_flags;
	int ai_family;
	int ai_socktype;
	int ai_protocol;
	socklen_t ai_addrlen;
	struct sockaddr *ai_addr;
	char *ai_canonname;
	struct addrinfo *ai_next;
};

#define EAI_NONAME  -2
#define EAI_FAIL    -4
#define EAI_SYSTEM  -11

/* Resolution order: /etc/hosts, then (if not found and the name isn't
 * already a dotted IPv4 literal) a single synchronous DNS query built
 * from /etc/resolv.conf's first nameserver. No NSS plugin architecture,
 * no IPv6, no retry/multi-server fallback, no caching -- that's the
 * "stub resolver" scope, matching musl's approach rather than glibc's
 * NSS. */
int getaddrinfo(const char *node, const char *service,
                 const struct addrinfo *hints, struct addrinfo **res);
void freeaddrinfo(struct addrinfo *res);
const char *gai_strerror(int errcode);

#endif
