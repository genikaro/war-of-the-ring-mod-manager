/* The DLL has no C runtime; the compiler may still emit calls to these two. */
#include <stddef.h>

void *memset(void *dst, int value, size_t len)
{
    unsigned char *d = dst;
    while (len--)
        *d++ = (unsigned char)value;
    return dst;
}

void *memcpy(void *dst, const void *src, size_t len)
{
    unsigned char *d = dst;
    const unsigned char *s = src;
    while (len--)
        *d++ = *s++;
    return dst;
}
