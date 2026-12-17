/* Native semantic controls for the exact freestanding stub source. */
#include <stddef.h>
#include <string.h>

int main(void)
{
    unsigned char source[] = {0xa1, 0x10, 0x20, 0x30, 0x40, 0xe2};
    unsigned char target[] = {0xb1, 0, 0, 0, 0, 0xf2};
    if (memcpy(target + 1, source + 1, 4) != target + 1)
        return 1;
    if (target[0] != 0xb1 || target[5] != 0xf2 || target[1] != 0x10 ||
        target[2] != 0x20 || target[3] != 0x30 || target[4] != 0x40)
        return 2;
    if (memcmp(source + 1, target + 1, 4) != 0 || memcmp(source + 1, target + 2, 1) >= 0 ||
        memcmp(source + 3, target + 2, 1) <= 0)
        return 3;
    if (memset(target + 1, 0x5a, 3) != target + 1 || target[0] != 0xb1 || target[4] != 0x40 ||
        target[1] != 0x5a || target[2] != 0x5a || target[3] != 0x5a)
        return 4;
    if (memmove(target + 2, target + 1, 3) != target + 2 || target[2] != 0x5a ||
        target[3] != 0x5a || target[4] != 0x5a)
        return 5;
    if (memmove(target + 1, target + 2, 3) != target + 1 || target[1] != 0x5a ||
        target[2] != 0x5a || target[3] != 0x5a || target[0] != 0xb1 || target[5] != 0xf2)
        return 6;

    char text[12] = "ab";
    const char search[] = "aba";
    const char haystack[] = "abcde";
    if (strlen(text) != 2 || strcmp(text, "ab") != 0 || strcmp("aa", "ab") >= 0 ||
        strcmp("ac", "ab") <= 0 || strncmp("abcd", "abce", 3) != 0 ||
        strncmp("abcd", "abce", 4) >= 0)
        return 7;
    if (strcpy(text + 3, "xy") != text + 3 || text[3] != 'x' || text[4] != 'y' || text[5] != '\0')
        return 8;
    if (strncpy(text + 7, "q", 3) != text + 7 || text[7] != 'q' || text[8] != '\0' || text[9] != '\0')
        return 9;
    if (strcat(text, "z") != text || text[2] != 'z' || text[3] != '\0')
        return 10;
    if (strncat(text, "wxyz", 2) != text || text[3] != 'w' || text[4] != 'x' || text[5] != '\0')
        return 11;
    if (strchr(text, 'w') != text + 3 || strrchr(search, 'a') != search + 2 ||
        strstr(haystack, "cd") != haystack + 2)
        return 12;
    return 0;
}
