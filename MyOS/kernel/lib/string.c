
#include <stdint.h>
#include <stddef.h>

#include "string.h"

size_t strlen(const char *str)
{
    const char *end = str;

    while (*end != '\0')
        end++;

    return (size_t)(end - str);
}

int strcmp(const char *str1, const char *str2)
{
    while (*str1 != '\0' && *str1 == *str2)
    {
        str1++;
        str2++;
    }

    return (unsigned char)*str1 -
           (unsigned char)*str2;
}

char *strcpy(char *dest, const char *src)
{
    char *result = dest;

    while ((*dest++ = *src++) != '\0')
    {
    }

    return result;
}

char *strcat(char *dest, const char *src)
{
    char *result = dest;

    while (*dest != '\0')
        dest++;

    while ((*dest++ = *src++) != '\0')
    {
    }

    return result;
}

void *memcpy(void *dest, const void *src, size_t n)
{
    unsigned char *destination = dest;
    const unsigned char *source = src;

    for (size_t i = 0; i < n; i++)
        destination[i] = source[i];

    return dest;
}

void *memmove(void *dest, const void *src, size_t n)
{
    unsigned char *destination = dest;
    const unsigned char *source = src;

    uintptr_t dest_address = (uintptr_t)destination;
    uintptr_t src_address = (uintptr_t)source;

    if (dest_address < src_address)
    {
        for (size_t i = 0; i < n; i++)
            destination[i] = source[i];
    }
    else if (dest_address > src_address)
    {
        for (size_t i = n; i > 0; i--)
            destination[i - 1] = source[i - 1];
    }

    return dest;
}

void *memset(void *dest, int value, size_t n)
{
    unsigned char *destination = dest;
    unsigned char byte = (unsigned char)value;

    for (size_t i = 0; i < n; i++)
        destination[i] = byte;

    return dest;
}

int memcmp(const void *ptr1, const void *ptr2, size_t n)
{
    const unsigned char *bytes1 = ptr1;
    const unsigned char *bytes2 = ptr2;

    for (size_t i = 0; i < n; i++)
    {
        if (bytes1[i] != bytes2[i])
            return (int)bytes1[i] - (int)bytes2[i];
    }

    return 0;
}
