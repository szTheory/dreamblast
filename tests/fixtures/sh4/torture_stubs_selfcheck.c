/* Project-authored guest checks for the memory stubs and startup exit bridge. */
#include <stdlib.h>
#include <string.h>

int main(void)
{
#if defined(DB_TORTURE_SELF_EXIT)
    exit(7);
#elif defined(DB_TORTURE_SELF_ABORT)
    abort();
#else
    unsigned char source[] = {0xa1, 0x10, 0x20, 0x30, 0x40, 0xe2};
    unsigned char target[] = {0xb1, 0, 0, 0, 0, 0xf2};
    if (memcpy(target + 1, source + 1, 4) != target + 1 ||
        memcmp(source + 1, target + 1, 4) != 0 || memcmp(source + 1, target + 2, 1) >= 0 ||
        memset(target + 1, 0x5a, 3) != target + 1 || target[0] != 0xb1 || target[4] != 0x40)
        abort();
    if (memmove(target + 2, target + 1, 3) != target + 2 || target[2] != 0x5a || target[4] != 0x5a)
        abort();
    if (strlen("dreamcast") != 9 || strcmp("Dreamblast", "Dreamblast") != 0 ||
        strncmp("abcd", "abce", 3) != 0 || strstr("abcdef", "cd") == NULL)
        abort();
    return 0;
#endif
}
