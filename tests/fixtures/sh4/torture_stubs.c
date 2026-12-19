/* Narrow freestanding memory and string stubs for the GCC torture lane. */
#include <stddef.h>
#include <stdint.h>
#include <string.h>

void *memcpy(void *destination, const void *source, size_t count)
{
    unsigned char *out = destination;
    const unsigned char *in = source;
    size_t i;
    for (i = 0; i < count; ++i)
        out[i] = in[i];
    return destination;
}

void *memmove(void *destination, const void *source, size_t count)
{
    unsigned char *out = destination;
    const unsigned char *in = source;
    size_t i;
    if ((uintptr_t)out <= (uintptr_t)in) {
        for (i = 0; i < count; ++i)
            out[i] = in[i];
    } else {
        while (count != 0) {
            --count;
            out[count] = in[count];
        }
    }
    return destination;
}

void *memset(void *destination, int value, size_t count)
{
    unsigned char *out = destination;
    size_t i;
    for (i = 0; i < count; ++i)
        out[i] = (unsigned char)value;
    return destination;
}

int memcmp(const void *left, const void *right, size_t count)
{
    const unsigned char *a = left;
    const unsigned char *b = right;
    size_t i;
    for (i = 0; i < count; ++i) {
        if (a[i] != b[i])
            return (int)a[i] - (int)b[i];
    }
    return 0;
}

size_t strlen(const char *text)
{
    size_t length = 0;
    while (text[length] != '\0')
        ++length;
    return length;
}

int strcmp(const char *left, const char *right)
{
    while (*left != '\0' && *left == *right) {
        ++left;
        ++right;
    }
    return (int)(unsigned char)*left - (int)(unsigned char)*right;
}

int strncmp(const char *left, const char *right, size_t count)
{
    size_t i;
    for (i = 0; i < count; ++i) {
        unsigned char a = (unsigned char)left[i];
        unsigned char b = (unsigned char)right[i];
        if (a != b || a == '\0')
            return (int)a - (int)b;
    }
    return 0;
}

char *strcpy(char *destination, const char *source)
{
    char *start = destination;
    while ((*destination++ = *source++) != '\0')
        ;
    return start;
}

char *strncpy(char *destination, const char *source, size_t count)
{
    char *start = destination;
    size_t i = 0;
    for (; i < count && source[i] != '\0'; ++i)
        destination[i] = source[i];
    for (; i < count; ++i)
        destination[i] = '\0';
    return start;
}

char *strcat(char *destination, const char *source)
{
    strcpy(destination + strlen(destination), source);
    return destination;
}

char *strncat(char *destination, const char *source, size_t count)
{
    size_t offset = strlen(destination);
    size_t i = 0;
    for (; i < count && source[i] != '\0'; ++i)
        destination[offset + i] = source[i];
    destination[offset + i] = '\0';
    return destination;
}

char *strchr(const char *text, int value)
{
    unsigned char wanted = (unsigned char)value;
    do {
        if ((unsigned char)*text == wanted)
            return (char *)text;
    } while (*text++ != '\0');
    return NULL;
}

char *strrchr(const char *text, int value)
{
    const char *found = NULL;
    unsigned char wanted = (unsigned char)value;
    do {
        if ((unsigned char)*text == wanted)
            found = text;
    } while (*text++ != '\0');
    return (char *)found;
}

char *strstr(const char *text, const char *needle)
{
    if (*needle == '\0')
        return (char *)text;
    for (; *text != '\0'; ++text) {
        size_t i = 0;
        while (needle[i] != '\0' && text[i] == needle[i])
            ++i;
        if (needle[i] == '\0')
            return (char *)text;
    }
    return NULL;
}
