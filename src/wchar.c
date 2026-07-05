#include "wchar.h"

size_t wcslen(const wchar_t *s) { size_t n = 0; while (s[n]) n++; return n; }

wchar_t *wcscpy(wchar_t *dst, const wchar_t *src)
{
	wchar_t *d = dst;
	while ((*d++ = *src++));
	return dst;
}

int wcscmp(const wchar_t *a, const wchar_t *b)
{
	while (*a && *a == *b) { a++; b++; }
	return *a - *b;
}

/* decode one UTF-8 sequence at s (up to n bytes available) into *pwc.
 * Returns byte length consumed, 0 for NUL, -1 on invalid/truncated input. */
int mbtowc(wchar_t *pwc, const char *s, size_t n)
{
	if (n == 0) return -1;
	unsigned char c = (unsigned char)s[0];
	if (c == 0) { if (pwc) *pwc = 0; return 0; }
	int len; wchar_t cp;
	if ((c & 0x80) == 0)      { len = 1; cp = c; }
	else if ((c & 0xE0) == 0xC0) { len = 2; cp = c & 0x1F; }
	else if ((c & 0xF0) == 0xE0) { len = 3; cp = c & 0x0F; }
	else if ((c & 0xF8) == 0xF0) { len = 4; cp = c & 0x07; }
	else return -1;
	if ((size_t)len > n) return -1;
	for (int i = 1; i < len; i++) {
		unsigned char cc = (unsigned char)s[i];
		if ((cc & 0xC0) != 0x80) return -1;
		cp = (cp << 6) | (cc & 0x3F);
	}
	if (pwc) *pwc = cp;
	return len;
}

/* encode one codepoint as UTF-8 into s (caller guarantees >=4 bytes room) */
int wctomb(char *s, wchar_t wc)
{
	unsigned int cp = (unsigned int)wc;
	if (cp < 0x80) { s[0] = (char)cp; return 1; }
	if (cp < 0x800) {
		s[0] = (char)(0xC0 | (cp >> 6));
		s[1] = (char)(0x80 | (cp & 0x3F));
		return 2;
	}
	if (cp < 0x10000) {
		s[0] = (char)(0xE0 | (cp >> 12));
		s[1] = (char)(0x80 | ((cp >> 6) & 0x3F));
		s[2] = (char)(0x80 | (cp & 0x3F));
		return 3;
	}
	s[0] = (char)(0xF0 | (cp >> 18));
	s[1] = (char)(0x80 | ((cp >> 12) & 0x3F));
	s[2] = (char)(0x80 | ((cp >> 6) & 0x3F));
	s[3] = (char)(0x80 | (cp & 0x3F));
	return 4;
}

size_t mbstowcs(wchar_t *dst, const char *src, size_t n)
{
	size_t count = 0;
	while (count < n || dst == NULL) {
		wchar_t wc;
		int len = mbtowc(&wc, src, 4);
		if (len < 0) return (size_t)-1;
		if (dst) dst[count] = wc;
		if (wc == 0) break;
		src += len;
		count++;
	}
	return count;
}

size_t wcstombs(char *dst, const wchar_t *src, size_t n)
{
	size_t pos = 0;
	while (src[pos]) {
		char buf[4];
		int len = wctomb(buf, src[pos]);
		if (dst) {
			if (pos + (size_t)len > n) break;
			for (int i = 0; i < len; i++) dst[pos + i] = buf[i];
		}
		pos += len;
		if (!dst && n && pos >= n) break;
	}
	if (dst && pos < n) dst[pos] = 0;
	return pos;
}
