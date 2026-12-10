/* Houston - freestanding string/memory utilities */

#include "string.h"

/* Set n bytes of dst to value c */
void *memset(void *dst, int c, unsigned int n) {
    unsigned char *p = (unsigned char *)dst;
    unsigned int i;
    for (i = 0; i < n; i++) {
        p[i] = (unsigned char)c;
    }
    return dst;
}

/* Copy n bytes from src to dst, returns dst */
void *memcpy(void *dst, const void *src, unsigned int n) {
    const unsigned char *s = (const unsigned char *)src;
    unsigned char *d = (unsigned char *)dst;
    unsigned int i;
    for (i = 0; i < n; i++) {
        d[i] = s[i];
    }
    return dst;
}

/* Return length of string s */
unsigned int strlen(const char *s) {
    unsigned int len = 0;
    while (s[len] != '\0') {
        len++;
    }
    return len;
}

/* Compare s1 and s2 up to n bytes. Return <0, 0, or >0 */
int strncmp(const char *s1, const char *s2, unsigned int n) {
    unsigned int i;
    for (i = 0; i < n; i++) {
        unsigned char c1 = (unsigned char)s1[i];
        unsigned char c2 = (unsigned char)s2[i];
        if (c1 != c2) {
            return (int)c1 - (int)c2;
        }
        if (c1 == '\0') {
            return 0;
        }
    }
    return 0;
}
