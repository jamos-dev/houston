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
