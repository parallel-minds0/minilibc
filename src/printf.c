#include "stdio.h"
#include "string.h"
#include <stdarg.h>

/* Output is routed through a single sink so printf/fprintf/sprintf/snprintf
 * all share one formatter core (vformat below). */
typedef struct {
	FILE *f;        /* if set, characters go to this FILE */
	char *buf;      /* if f is NULL, characters go here (may be NULL for
	                  * "count only", as vsnprintf(NULL,0,...) allows) */
	size_t cap;     /* buffer capacity including the room for '\0' */
	size_t pos;     /* total chars produced so far (for the return value) */
} out_t;

static void emit(out_t *o, char c)
{
	if (o->f) {
		fputc(c, o->f);
	} else if (o->buf && o->pos + 1 < o->cap) {
		o->buf[o->pos] = c;
	}
	o->pos++;
}

static void emit_str(out_t *o, const char *s, size_t n)
{
	while (n--) emit(o, *s++);
}

static void emit_pad(out_t *o, int n, char c)
{
	while (n-- > 0) emit(o, c);
}

/* ---- integer formatting ---- */

static void fmt_uint(out_t *o, unsigned long long val, int base, int upper,
                      int width, int prec, int left, int zero,
                      const char *prefix)
{
	char digits[32];
	const char *set = upper ? "0123456789ABCDEF" : "0123456789abcdef";
	int nd = 0;
	if (val == 0) {
		if (prec != 0) digits[nd++] = '0';
	} else {
		while (val) { digits[nd++] = set[val % base]; val /= base; }
	}
	while (nd < prec) digits[nd++] = '0'; /* precision = min digit count */

	int plen = prefix ? (int)strlen(prefix) : 0;
	int total = nd + plen;
	int pad = width - total;
	if (pad < 0) pad = 0;

	if (!left && zero && prec < 0) {
		if (prefix) emit_str(o, prefix, plen);
		emit_pad(o, pad, '0');
	} else {
		if (!left) emit_pad(o, pad, ' ');
		if (prefix) emit_str(o, prefix, plen);
	}
	while (nd) emit(o, digits[--nd]);
	if (left) emit_pad(o, pad, ' ');
}

static void fmt_int(out_t *o, long long val, int width, int prec, int left,
                     int zero, int plus, int space)
{
	unsigned long long uv;
	char sign = 0;
	if (val < 0) { sign = '-'; uv = (unsigned long long)(-(val + 1)) + 1; }
	else { uv = (unsigned long long)val; if (plus) sign = '+'; else if (space) sign = ' '; }

	char digits[32];
	int nd = 0;
	if (uv == 0) { if (prec != 0) digits[nd++] = '0'; }
	else while (uv) { digits[nd++] = '0' + (uv % 10); uv /= 10; }
	while (nd < prec) digits[nd++] = '0';

	int total = nd + (sign ? 1 : 0);
	int pad = width - total;
	if (pad < 0) pad = 0;

	if (!left && zero && prec < 0) {
		if (sign) emit(o, sign);
		emit_pad(o, pad, '0');
	} else {
		if (!left) emit_pad(o, pad, ' ');
		if (sign) emit(o, sign);
	}
	while (nd) emit(o, digits[--nd]);
	if (left) emit_pad(o, pad, ' ');
}

/* ---- float formatting ----
 * Not a correctly-rounded dtoa (no Grisu/Ryu table) -- uses repeated
 * multiply/divide by 10 to shift digits into range, which can be off by
 * a fraction of a ULP on adversarial inputs. Good enough for normal
 * logging/printing use; revisit if you need bit-exact round-tripping. */

static double fabs_(double v) { return v < 0 ? -v : v; }

/* produce `count` significant digits of v (v > 0, finite) into digits[],
 * plus decimal exponent such that value == 0.d1d2d3... * 10^exp10 */
static void sig_digits(double v, int count, char *digits, int *exp10)
{
	int e = 0;
	while (v >= 1.0) { v /= 10.0; e++; }
	while (v > 0.0 && v < 0.1) { v *= 10.0; e--; }
	for (int i = 0; i < count; i++) {
		v *= 10.0;
		int d = (int)v;
		if (d > 9) d = 9;
		digits[i] = (char)('0' + d);
		v -= d;
	}
	/* round based on next digit */
	if (v >= 0.5) {
		int i = count - 1;
		while (i >= 0) {
			if (digits[i] == '9') { digits[i] = '0'; i--; }
			else { digits[i]++; break; }
		}
		if (i < 0) { /* carried out of all digits, e.g. 9.99->10.0 */
			for (int j = count - 1; j > 0; j--) digits[j] = digits[j-1];
			digits[0] = '1';
			e++;
		}
	}
	*exp10 = e;
}

static void fmt_float_f(out_t *o, double v, int prec, int width, int left,
                         int zero, int plus, int space)
{
	if (prec < 0) prec = 6;
	char sign = 0;
	if (v < 0 || (v == 0 && 1.0/v < 0)) { sign = '-'; v = -v; }
	else if (plus) sign = '+'; else if (space) sign = ' ';

	char digits[48]; int exp10; int want = sizeof(digits);
	if (v == 0.0) {
		memset(digits, '0', sizeof(digits));
		exp10 = 1;
	} else {
		/* Rounding happens at whatever digit count we ask sig_digits
		 * for, so we must ask for exactly the digits that will be
		 * displayed (integer digits + prec), not a generous fixed
		 * count -- otherwise the displayed digits are silently
		 * truncated rather than rounded. First pass gets a exp10
		 * estimate (1 digit is enough, rounding-carry only ever
		 * pushes exp10 up, never down, so this is safe to size the
		 * real request against). */
		char tmp[2]; int exp_est;
		sig_digits(v, 1, tmp, &exp_est);
		want = exp_est + prec;
		if (want < 1) want = 1;
		if (want > (int)sizeof(digits)) want = sizeof(digits);
		sig_digits(v, want, digits, &exp10);
	}

	/* build "intpart.fracpart" from digits[]/exp10 */
	char out[64]; int op = 0;
	if (exp10 <= 0) {
		out[op++] = '0';
	} else {
		for (int i = 0; i < exp10 && i < want; i++) out[op++] = digits[i];
		for (int i = want; i < exp10; i++) out[op++] = '0';
	}
	int total_len = op + 1 + prec;
	if (total_len > (int)sizeof(out)) total_len = sizeof(out);
	if (prec > 0 || 0) {
		out[op++] = '.';
		for (int i = 0; i < prec; i++) {
			int idx = exp10 + i;
			out[op++] = (idx >= 0 && idx < want) ? digits[idx] : '0';
		}
	}

	int total = op + (sign ? 1 : 0);
	int pad = width - total;
	if (pad < 0) pad = 0;
	if (!left && zero) {
		if (sign) emit(o, sign);
		emit_pad(o, pad, '0');
	} else {
		if (!left) emit_pad(o, pad, ' ');
		if (sign) emit(o, sign);
	}
	emit_str(o, out, op);
	if (left) emit_pad(o, pad, ' ');
}

static void fmt_float_e(out_t *o, double v, int prec, int width, int left,
                         int zero, int plus, int space, int upper)
{
	if (prec < 0) prec = 6;
	char sign = 0;
	if (v < 0) { sign = '-'; v = -v; }
	else if (plus) sign = '+'; else if (space) sign = ' ';

	char digits[24]; int exp10;
	int want = prec + 1;
	if (want > (int)sizeof(digits)) want = sizeof(digits);
	if (v == 0.0) { memset(digits, '0', sizeof(digits)); exp10 = 1; }
	else sig_digits(v, want, digits, &exp10);

	char out[48]; int op = 0;
	out[op++] = digits[0];
	if (prec > 0) {
		out[op++] = '.';
		for (int i = 1; i <= prec; i++) out[op++] = (i < want) ? digits[i] : '0';
	}
	out[op++] = upper ? 'E' : 'e';
	int e = exp10 - 1; /* d.ddd * 10^(exp10-1) */
	out[op++] = (e < 0) ? '-' : '+';
	if (e < 0) e = -e;
	char ebuf[8]; int en = 0;
	if (e == 0) ebuf[en++] = '0';
	while (e) { ebuf[en++] = '0' + (e % 10); e /= 10; }
	while (en < 2) ebuf[en++] = '0'; /* at least 2 exponent digits */
	while (en) out[op++] = ebuf[--en];

	int total = op + (sign ? 1 : 0);
	int pad = width - total;
	if (pad < 0) pad = 0;
	if (!left && zero) {
		if (sign) emit(o, sign);
		emit_pad(o, pad, '0');
	} else {
		if (!left) emit_pad(o, pad, ' ');
		if (sign) emit(o, sign);
	}
	emit_str(o, out, op);
	if (left) emit_pad(o, pad, ' ');
}

/* ---- core formatter ---- */

static int vformat(out_t *o, const char *fmt, va_list ap)
{
	for (; *fmt; fmt++) {
		if (*fmt != '%') { emit(o, *fmt); continue; }
		fmt++;
		if (*fmt == '%') { emit(o, '%'); continue; }

		int left = 0, zero = 0, plus = 0, space = 0, alt = 0;
		for (;; fmt++) {
			if (*fmt == '-') left = 1;
			else if (*fmt == '0') zero = 1;
			else if (*fmt == '+') plus = 1;
			else if (*fmt == ' ') space = 1;
			else if (*fmt == '#') alt = 1;
			else break;
		}
		int width = 0;
		if (*fmt == '*') { width = va_arg(ap, int); fmt++; if (width < 0) { left = 1; width = -width; } }
		else while (*fmt >= '0' && *fmt <= '9') width = width * 10 + (*fmt++ - '0');

		int prec = -1;
		if (*fmt == '.') {
			fmt++;
			prec = 0;
			if (*fmt == '*') { prec = va_arg(ap, int); fmt++; }
			else while (*fmt >= '0' && *fmt <= '9') prec = prec * 10 + (*fmt++ - '0');
		}

		int lmod = 0; /* 0 normal, 1 long, 2 long long, -1 short, -2 char */
		while (*fmt == 'l' || *fmt == 'h' || *fmt == 'z') {
			if (*fmt == 'l') lmod = (lmod == 1) ? 2 : 1;
			else if (*fmt == 'h') lmod = (lmod == -1) ? -2 : -1;
			else if (*fmt == 'z') lmod = 1;
			fmt++;
		}

		switch (*fmt) {
		case 'd': case 'i': {
			long long v = (lmod == 2) ? va_arg(ap, long long)
			             : (lmod == 1) ? va_arg(ap, long)
			             : va_arg(ap, int);
			fmt_int(o, v, width, prec, left, zero, plus, space);
			break;
		}
		case 'u': case 'x': case 'X': case 'o': {
			unsigned long long v = (lmod == 2) ? va_arg(ap, unsigned long long)
			                      : (lmod == 1) ? va_arg(ap, unsigned long)
			                      : va_arg(ap, unsigned int);
			int base = (*fmt == 'o') ? 8 : (*fmt == 'u') ? 10 : 16;
			const char *prefix = NULL;
			if (alt && v != 0) {
				if (*fmt == 'x') prefix = "0x";
				else if (*fmt == 'X') prefix = "0X";
				else if (*fmt == 'o') prefix = "0";
			}
			fmt_uint(o, v, base, *fmt == 'X', width, prec, left, zero, prefix);
			break;
		}
		case 'c': {
			char c = (char)va_arg(ap, int);
			int pad = width - 1; if (pad < 0) pad = 0;
			if (!left) emit_pad(o, pad, ' ');
			emit(o, c);
			if (left) emit_pad(o, pad, ' ');
			break;
		}
		case 's': {
			const char *s = va_arg(ap, const char *);
			if (!s) s = "(null)";
			size_t len = strlen(s);
			if (prec >= 0 && (size_t)prec < len) len = prec;
			int pad = width - (int)len; if (pad < 0) pad = 0;
			if (!left) emit_pad(o, pad, ' ');
			emit_str(o, s, len);
			if (left) emit_pad(o, pad, ' ');
			break;
		}
		case 'p': {
			void *p = va_arg(ap, void *);
			fmt_uint(o, (unsigned long long)(size_t)p, 16, 0, width, -1, left, 0,
			         p ? "0x" : NULL);
			if (!p) emit_str(o, "(nil)", 5);
			break;
		}
		case 'f': case 'F':
			fmt_float_f(o, va_arg(ap, double), prec, width, left, zero, plus, space);
			break;
		case 'e': case 'E':
			fmt_float_e(o, va_arg(ap, double), prec, width, left, zero, plus,
			            space, *fmt == 'E');
			break;
		case 'g': case 'G': {
			double v = va_arg(ap, double);
			int p = (prec < 0) ? 6 : (prec == 0 ? 1 : prec);
			double av = fabs_(v);
			int exp10 = 0;
			if (av != 0.0) {
				double t = av;
				while (t >= 1.0) { t /= 10.0; exp10++; }
				while (t > 0.0 && t < 0.1) { t *= 10.0; exp10--; }
			}
			/* C99 rule uses standard exponent X where value =
			 * d.ddd*10^X; our exp10 = X+1 (0.ddd*10^exp10 form),
			 * so the boundary shifts by one to stay equivalent
			 * to "X < -4 || X >= P". */
			int use_e = (exp10 < -3 || exp10 >= p + 1);

			/* %g strips trailing fractional zeros (and a bare
			 * trailing '.') unless '#' was given, so render into
			 * a scratch buffer first (unpadded) and post-process
			 * before applying width/pad ourselves. */
			char scratch[64];
			out_t so = { .buf = scratch, .cap = sizeof(scratch) };
			if (use_e) fmt_float_e(&so, v, p - 1, 0, 0, 0, 0, 0, *fmt == 'G');
			else fmt_float_f(&so, v, p - exp10, 0, 0, 0, 0, 0);
			size_t len = so.pos < sizeof(scratch) ? so.pos : sizeof(scratch) - 1;
			scratch[len] = 0;

			if (!alt && strchr(scratch, '.')) {
				char *end = scratch + len - 1;
				/* skip past exponent suffix (e+NN) if present */
				char *epos = strchr(scratch, 'e');
				if (!epos) epos = strchr(scratch, 'E');
				char *stop = epos ? epos : scratch + len;
				char *e2 = stop - 1;
				while (e2 > scratch && *e2 == '0') *e2-- = 0;
				if (e2 > scratch && *e2 == '.') *e2 = 0;
				if (epos) { /* reattach exponent after stripping mantissa */
					char tail[16];
					strcpy(tail, epos);
					strcat(scratch, tail);
				}
				(void)end;
			}
			len = strlen(scratch);

			int pad = width - (int)len;
			if (pad < 0) pad = 0;
			if (!left) emit_pad(o, pad, ' ');
			emit_str(o, scratch, len);
			if (left) emit_pad(o, pad, ' ');
			break;
		}
		case 'n':
			*va_arg(ap, int *) = (int)o->pos;
			break;
		default:
			emit(o, '%'); emit(o, *fmt);
		}
	}
	return (int)o->pos;
}

int vsnprintf(char *buf, size_t n, const char *fmt, va_list ap)
{
	out_t o = { .buf = buf, .cap = n };
	int ret = vformat(&o, fmt, ap);
	if (buf && n) buf[o.pos < n ? o.pos : n - 1] = 0;
	return ret;
}

int vprintf(const char *fmt, va_list ap)
{
	out_t o = { .f = stdout };
	return vformat(&o, fmt, ap);
}

int vfprintf(FILE *f, const char *fmt, va_list ap)
{
	out_t o = { .f = f };
	return vformat(&o, fmt, ap);
}

int printf(const char *fmt, ...)
{
	va_list ap; va_start(ap, fmt);
	int r = vprintf(fmt, ap);
	va_end(ap);
	return r;
}

int fprintf(FILE *f, const char *fmt, ...)
{
	va_list ap; va_start(ap, fmt);
	int r = vfprintf(f, fmt, ap);
	va_end(ap);
	return r;
}

int snprintf(char *buf, size_t n, const char *fmt, ...)
{
	va_list ap; va_start(ap, fmt);
	int r = vsnprintf(buf, n, fmt, ap);
	va_end(ap);
	return r;
}

int sprintf(char *buf, const char *fmt, ...)
{
	va_list ap; va_start(ap, fmt);
	int r = vsnprintf(buf, (size_t)-1, fmt, ap);
	va_end(ap);
	return r;
}
