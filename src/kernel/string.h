/* Houston - freestanding string/memory utilities */

#ifndef STRING_H
#define STRING_H

#include <stdint.h>

void *memset(void *dst, int c, size_t n);
void *memcpy(void *dst, const void *src, size_t n);

size_t strlen(const char *s);
int strncmp(const char *s1, const char *s2, size_t n);

#endif /* STRING_H */
