#include "multiboot2.h"

int main(void)
{
    u32 words[] = {32, 0, MULTIBOOT2_TAG_TYPE_CMDLINE, 10, 'a', 0, 0, 8};
    if (!multiboot2_find_tag(words, MULTIBOOT2_TAG_TYPE_CMDLINE)) return 1;
    words[3] = 9; /* missing terminator */
    if (multiboot2_find_tag(words, MULTIBOOT2_TAG_TYPE_CMDLINE)) return 2;
    words[2] = MULTIBOOT2_TAG_TYPE_MMAP;
    if (multiboot2_find_tag(words, MULTIBOOT2_TAG_TYPE_MMAP)) return 3;
    words[3] = ~0u;
    if (multiboot2_find_tag(words, MULTIBOOT2_TAG_TYPE_MMAP)) return 4;
    return 0;
}
