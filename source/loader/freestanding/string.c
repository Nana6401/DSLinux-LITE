// SPDX-License-Identifier: GPL-2.0-only
#include <string.h>

void *memcpy(void *dst, const void *src, size_t size)
{
    unsigned char *out = dst;
    const unsigned char *in = src;
    while (size--)
        *out++ = *in++;
    return dst;
}

void *memset(void *dst, int value, size_t size)
{
    unsigned char *out = dst;
    while (size--)
        *out++ = value;
    return dst;
}

int memcmp(const void *left, const void *right, size_t size)
{
    const unsigned char *a = left, *b = right;
    while (size--) {
        if (*a != *b)
            return *a - *b;
        ++a;
        ++b;
    }
    return 0;
}

char *strchr(const char *text, int ch)
{
    do {
        if ((unsigned char)*text == (unsigned char)ch)
            return (char *)text;
    } while (*text++);
    return NULL;
}

size_t strlen(const char *text)
{
    const char *end = text;
    while (*end)
        ++end;
    return end - text;
}
