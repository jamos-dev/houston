/* Houston - freestanding string/memory utilities */

#ifndef STRING_H
#define STRING_H

#include <stdint.h>

/* Define size_t for freestanding environment */
typedef uintptr_t size_t;

void *memset(void *dst, int c, size_t n);
void *memcpy(void *dst, const void *src, size_t n);

size_t strlen(const char *s);
int strncmp(const char *s1, const char *s2, size_t n);

#endif /* STRING_H */
