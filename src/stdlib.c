#include "stdlib.h"
#include "string.h"

extern char **environ;

static int is_space(int c) { return c==' '||c=='\t'||c=='\n'||c=='\v'||c=='\f'||c=='\r'; }
static int is_digit(int c) { return c >= '0' && c <= '9'; }

long strtol(const char *s, char **endptr, int base)
{
	while (is_space((unsigned char)*s)) s++;
	int neg = 0;
	if (*s == '+' || *s == '-') { neg = (*s == '-'); s++; }
	if ((base == 16 || base == 0) && s[0] == '0' && (s[1]=='x'||s[1]=='X')) {
		s += 2; base = 16;
	} else if (base == 0) {
		base = (s[0] == '0') ? 8 : 10;
	}
	long val = 0;
	const char *start = s;
	for (;; s++) {
		int c = (unsigned char)*s, d;
		if (is_digit(c)) d = c - '0';
		else if (c >= 'a' && c <= 'z') d = c - 'a' + 10;
		else if (c >= 'A' && c <= 'Z') d = c - 'A' + 10;
		else break;
		if (d >= base) break;
		val = val * base + d;
	}
	if (endptr) *endptr = (char *)(s == start ? start : s);
	return neg ? -val : val;
}

int atoi(const char *s) { return (int)strtol(s, NULL, 10); }
long atol(const char *s) { return strtol(s, NULL, 10); }

double strtod(const char *s, char **endptr)
{
	while (is_space((unsigned char)*s)) s++;
	const char *start = s;
	int neg = 0;
	if (*s == '+' || *s == '-') { neg = (*s == '-'); s++; }
	double val = 0;
	while (is_digit((unsigned char)*s)) val = val * 10 + (*s++ - '0');
	if (*s == '.') {
		s++;
		double frac = 0.1;
		while (is_digit((unsigned char)*s)) { val += (*s++ - '0') * frac; frac *= 0.1; }
	}
	if (*s == 'e' || *s == 'E') {
		const char *save = s;
		s++;
		int eneg = 0;
		if (*s == '+' || *s == '-') { eneg = (*s == '-'); s++; }
		if (is_digit((unsigned char)*s)) {
			int exp = 0;
			while (is_digit((unsigned char)*s)) exp = exp * 10 + (*s++ - '0');
			double scale = 1.0;
			for (int i = 0; i < exp; i++) scale *= 10.0;
			val = eneg ? val / scale : val * scale;
		} else {
			s = save; /* not actually an exponent, back off */
		}
	}
	if (endptr) *endptr = (char *)(s == start ? start : s);
	return neg ? -val : val;
}

double atof(const char *s) { return strtod(s, NULL); }

char *getenv(const char *name)
{
	if (!environ) return NULL;
	size_t len = strlen(name);
	for (char **e = environ; *e; e++) {
		if (strncmp(*e, name, len) == 0 && (*e)[len] == '=')
			return *e + len + 1;
	}
	return NULL;
}

/* simple recursive quicksort -- fine for a minimal libc; not introsort,
 * so worst case is O(n^2) on adversarial/sorted input like naive qsort */
static void swap_bytes(char *a, char *b, size_t size)
{
	while (size--) { char t = *a; *a++ = *b; *b++ = t; }
}

static void qsort_range(char *base, size_t lo, size_t hi, size_t size,
                         int (*cmp)(const void *, const void *))
{
	while (lo < hi) {
		char *pivot = base + hi * size;
		size_t i = lo;
		for (size_t j = lo; j < hi; j++) {
			if (cmp(base + j * size, pivot) < 0) {
				swap_bytes(base + i * size, base + j * size, size);
				i++;
			}
		}
		swap_bytes(base + i * size, pivot, size);
		/* recurse into the smaller side, loop over the larger to bound stack depth */
		if (i - lo < hi - i) {
			if (i > lo) qsort_range(base, lo, i - 1, size, cmp);
			lo = i + 1;
		} else {
			if (i + 1 < hi) qsort_range(base, i + 1, hi, size, cmp);
			if (i == lo) break;
			hi = i - 1;
		}
	}
}

void qsort(void *base, size_t nmemb, size_t size,
           int (*compar)(const void *, const void *))
{
	if (nmemb < 2) return;
	qsort_range(base, 0, nmemb - 1, size, compar);
}
