/* Houston - freestanding string/memory utilities */

#ifndef STRING_H
#define STRING_H

void *memset(void *dst, int c, unsigned int n);
void *memcpy(void *dst, const void *src, unsigned int n);

unsigned int strlen(const char *s);
int strncmp(const char *s1, const char *s2, unsigned int n);

#endif /* STRING_H */
