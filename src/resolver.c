#include "netdb.h"
#include "stdio.h"
#include "stdlib.h"
#include "string.h"
#include "sys/socket.h"
#include "netinet/in.h"

static int parse_ipv4(const char *s, unsigned int *out)
{
	unsigned int parts[4]; int pi = 0, val = 0, digits = 0;
	for (const char *p = s; ; p++) {
		if (*p >= '0' && *p <= '9') { val = val * 10 + (*p - '0'); digits++; if (val > 255) return 0; }
		else if (*p == '.' || *p == 0) {
			if (digits == 0 || pi >= 4) return 0;
			parts[pi++] = (unsigned int)val;
			val = 0; digits = 0;
			if (*p == 0) break;
		} else return 0;
	}
	if (pi != 4) return 0;
	*out = (parts[0] << 24) | (parts[1] << 16) | (parts[2] << 8) | parts[3];
	return 1;
}

/* Parses a standard IPv6 literal, including "::" zero-compression
 * (at most one occurrence, per RFC 4291). No embedded-IPv4 ("::ffff:
 * 1.2.3.4") or zone-id ("%eth0") support -- deliberately scoped to the
 * common literal forms hosts files and DNS responses actually need. */
static int parse_ipv6(const char *s, unsigned char out[16])
{
	unsigned short groups[8] = {0};
	int ngroups = 0, gap = -1;
	const char *p = s;

	if (p[0] == ':' && p[1] == ':') { gap = 0; p += 2; if (*p == 0) goto assemble; }

	for (;;) {
		if (*p == ':' && *(p + 1) == ':' && gap < 0) {
			gap = ngroups; p += 2;
			if (*p == 0) break;
			continue;
		}
		unsigned int val = 0; int digits = 0;
		while (digits < 4 && ((*p >= '0' && *p <= '9') ||
		       (*p >= 'a' && *p <= 'f') || (*p >= 'A' && *p <= 'F'))) {
			int d = (*p <= '9') ? *p - '0' : (*p | 0x20) - 'a' + 10;
			val = (val << 4) | (unsigned)d;
			p++; digits++;
		}
		if (digits == 0 || ngroups >= 8) return 0;
		groups[ngroups++] = (unsigned short)val;
		if (*p == 0) break;
		if (*p == ':' && *(p + 1) == ':' && gap < 0) {
			gap = ngroups; p += 2;
			if (*p == 0) break;
			continue;
		}
		if (*p != ':') return 0;
		p++;
	}

assemble:
	if (gap < 0) {
		if (ngroups != 8) return 0;
	} else {
		int missing = 8 - ngroups;
		for (int i = ngroups - 1; i >= gap; i--) groups[i + missing] = groups[i];
		for (int i = gap; i < gap + missing; i++) groups[i] = 0;
	}
	for (int i = 0; i < 8; i++) {
		out[i * 2]     = (unsigned char)(groups[i] >> 8);
		out[i * 2 + 1] = (unsigned char)(groups[i] & 0xff);
	}
	return 1;
}

/* Looks up name in /etc/hosts. Tries the requested family; if family is
 * AF_UNSPEC, IPv4 is preferred when both are present (matches common
 * getaddrinfo behavior without implementing full RFC 6724 sorting). */
static int lookup_hosts_file(const char *name, int family,
                              unsigned int *v4, unsigned char v6[16], int *found_family)
{
	FILE *f = fopen("/etc/hosts", "r");
	if (!f) return 0;
	char line[256];
	int have4 = 0, have6 = 0;
	unsigned int a4 = 0; unsigned char a6[16] = {0};
	while (fgets(line, sizeof(line), f)) {
		char *hash = strchr(line, '#');
		if (hash) *hash = 0;
		char *p = line;
		while (*p == ' ' || *p == '\t') p++;
		if (!*p || *p == '\n') continue;
		char *ip = strtok(p, " \t\r\n");
		if (!ip) continue;
		unsigned int a4tmp; unsigned char a6tmp[16];
		int is4 = parse_ipv4(ip, &a4tmp);
		int is6 = !is4 && parse_ipv6(ip, a6tmp);
		if (!is4 && !is6) continue;
		char *host;
		while ((host = strtok(NULL, " \t\r\n"))) {
			if (strcmp(host, name) != 0) continue;
			if (is4 && !have4) { a4 = a4tmp; have4 = 1; }
			if (is6 && !have6) { memcpy(a6, a6tmp, 16); have6 = 1; }
		}
		if ((family == AF_INET && have4) || (family == AF_INET6 && have6))
			break;
	}
	fclose(f);
	if (family == AF_INET6 && have6) { memcpy(v6, a6, 16); *found_family = AF_INET6; return 1; }
	if (family == AF_INET && have4) { *v4 = a4; *found_family = AF_INET; return 1; }
	if (family == AF_UNSPEC) {
		if (have4) { *v4 = a4; *found_family = AF_INET; return 1; }
		if (have6) { memcpy(v6, a6, 16); *found_family = AF_INET6; return 1; }
	}
	return 0;
}

#define MAX_NAMESERVERS 3
static int get_nameservers(unsigned int out[MAX_NAMESERVERS])
{
	FILE *f = fopen("/etc/resolv.conf", "r");
	if (!f) return 0;
	char line[256];
	int n = 0;
	while (n < MAX_NAMESERVERS && fgets(line, sizeof(line), f)) {
		if (strncmp(line, "nameserver", 10) != 0) continue;
		char *p = line + 10;
		while (*p == ' ' || *p == '\t') p++;
		char *end = p;
		while (*end && *end != '\n' && *end != ' ' && *end != '\t') end++;
		*end = 0;
		unsigned int addr;
		if (parse_ipv4(p, &addr)) out[n++] = addr;
	}
	fclose(f);
	return n;
}

/* Sends one DNS query (A or AAAA) over UDP to `server`, with a receive
 * timeout so a silent/unreachable server doesn't hang the caller
 * forever, and returns the first matching answer. Still no TCP
 * fallback on truncation and no EDNS. */
static int dns_query(const char *name, unsigned int server, int qtype,
                      unsigned char *out, int outlen)
{
	int fd = socket(AF_INET, SOCK_DGRAM, 0);
	if (fd < 0) return 0;

	struct timeval tv = { .tv_sec = 2, .tv_usec = 0 };
	setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv));

	unsigned char pkt[512];
	int p = 0;
	unsigned short id = 0x1234;
	pkt[p++] = id >> 8; pkt[p++] = id & 0xff;
	pkt[p++] = 0x01; pkt[p++] = 0x00; /* recursion desired */
	pkt[p++] = 0; pkt[p++] = 1;       /* qdcount */
	pkt[p++] = 0; pkt[p++] = 0;
	pkt[p++] = 0; pkt[p++] = 0;
	pkt[p++] = 0; pkt[p++] = 0;

	const char *label = name;
	while (*label) {
		const char *dot = strchr(label, '.');
		int len = dot ? (int)(dot - label) : (int)strlen(label);
		pkt[p++] = (unsigned char)len;
		memcpy(pkt + p, label, len); p += len;
		label += len; if (*label == '.') label++;
	}
	pkt[p++] = 0;
	pkt[p++] = 0; pkt[p++] = (unsigned char)qtype;
	pkt[p++] = 0; pkt[p++] = 1; /* qclass = IN */

	struct sockaddr_in sa = {0};
	sa.sin_family = AF_INET;
	sa.sin_port = htons(53);
	sa.sin_addr.s_addr = htonl(server);

	if (sendto(fd, pkt, p, 0, (struct sockaddr *)&sa, sizeof(sa)) < 0) {
		close(fd); return 0;
	}

	unsigned char resp[512];
	ssize_t n = recvfrom(fd, resp, sizeof(resp), 0, NULL, NULL);
	close(fd);
	if (n < 12) return 0; /* includes the timeout case (-1) */

	unsigned short ancount = (resp[6] << 8) | resp[7];
	if (ancount == 0) return 0;

	int i = 12;
	while (i < n && resp[i] != 0) {
		if ((resp[i] & 0xC0) == 0xC0) { i += 2; goto qdone; }
		i += resp[i] + 1;
	}
	i += 1;
qdone:
	i += 4;

	for (unsigned short a = 0; a < ancount && i < n; a++) {
		if ((resp[i] & 0xC0) == 0xC0) i += 2;
		else { while (i < n && resp[i] != 0) i += resp[i] + 1; i += 1; }
		if (i + 10 > n) return 0;
		unsigned short rtype = (resp[i] << 8) | resp[i+1];
		unsigned short rdlen = (resp[i+8] << 8) | resp[i+9];
		i += 10;
		if (rtype == qtype && rdlen == outlen && i + outlen <= n) {
			memcpy(out, resp + i, outlen);
			return 1;
		}
		i += rdlen;
	}
	return 0;
}

/* Tries every configured nameserver (in order) before giving up, since
 * a single unreachable/misconfigured server shouldn't fail resolution
 * outright when a working one is listed after it. */
static int dns_resolve(const char *name, int family, unsigned int *v4,
                        unsigned char v6[16])
{
	unsigned int servers[MAX_NAMESERVERS];
	int n = get_nameservers(servers);
	if (n == 0) return 0;

	int qtype = (family == AF_INET6) ? 28 /* AAAA */ : 1 /* A */;
	int outlen = (family == AF_INET6) ? 16 : 4;
	unsigned char buf[16];

	for (int i = 0; i < n; i++) {
		if (dns_query(name, servers[i], qtype, buf, outlen)) {
			if (family == AF_INET6) memcpy(v6, buf, 16);
			else *v4 = ((unsigned)buf[0] << 24) | ((unsigned)buf[1] << 16) |
			           ((unsigned)buf[2] << 8) | buf[3];
			return 1;
		}
	}
	return 0;
}

int getaddrinfo(const char *node, const char *service,
                 const struct addrinfo *hints, struct addrinfo **res)
{
	if (!node) return EAI_NONAME;
	int family = hints ? hints->ai_family : AF_UNSPEC;

	unsigned int v4 = 0; unsigned char v6[16] = {0};
	int resolved_family = 0;

	if (family != AF_INET6 && parse_ipv4(node, &v4)) resolved_family = AF_INET;
	else if (family != AF_INET && parse_ipv6(node, v6)) resolved_family = AF_INET6;

	if (!resolved_family) {
		if (!lookup_hosts_file(node, family, &v4, v6, &resolved_family)) {
			if (family != AF_INET6 && dns_resolve(node, AF_INET, &v4, NULL))
				resolved_family = AF_INET;
			else if (family != AF_INET && dns_resolve(node, AF_INET6, NULL, v6))
				resolved_family = AF_INET6;
			else
				return EAI_NONAME;
		}
	}

	struct addrinfo *ai = malloc(sizeof(*ai));
	if (!ai) return EAI_SYSTEM;
	memset(ai, 0, sizeof(*ai));
	ai->ai_socktype = hints ? hints->ai_socktype : SOCK_STREAM;
	ai->ai_family = resolved_family;
	unsigned short port = service ? htons((unsigned short)atoi(service)) : 0;

	if (resolved_family == AF_INET6) {
		struct sockaddr_in6 *sa = malloc(sizeof(*sa));
		if (!sa) { free(ai); return EAI_SYSTEM; }
		memset(sa, 0, sizeof(*sa));
		sa->sin6_family = AF_INET6;
		sa->sin6_port = port;
		memcpy(sa->sin6_addr.s6_addr, v6, 16);
		ai->ai_addrlen = sizeof(*sa);
		ai->ai_addr = (struct sockaddr *)sa;
	} else {
		struct sockaddr_in *sa = malloc(sizeof(*sa));
		if (!sa) { free(ai); return EAI_SYSTEM; }
		memset(sa, 0, sizeof(*sa));
		sa->sin_family = AF_INET;
		sa->sin_port = port;
		sa->sin_addr.s_addr = htonl(v4);
		ai->ai_addrlen = sizeof(*sa);
		ai->ai_addr = (struct sockaddr *)sa;
	}

	*res = ai;
	return 0;
}

void freeaddrinfo(struct addrinfo *res)
{
	while (res) {
		struct addrinfo *next = res->ai_next;
		free(res->ai_addr);
		free(res);
		res = next;
	}
}

const char *gai_strerror(int errcode)
{
	switch (errcode) {
	case EAI_NONAME: return "Name or service not known";
	case EAI_FAIL: return "Non-recoverable resolution failure";
	case EAI_SYSTEM: return "System error";
	default: return "Unknown resolution error";
	}
}
