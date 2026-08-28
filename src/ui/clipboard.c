#include "clipboard.h"
#include "string.h"

static char clip_os[CLIPBOARD_MAX];

void clipboard_init(void)
{
    clip_os[0] = '\0';
}

void clipboard_set_text(const char *text)
{
    u32 i = 0;

    if (text == NULL) {
        clip_os[0] = '\0';
        return;
    }
    while (text[i] != '\0' && i + 1u < CLIPBOARD_MAX) {
        clip_os[i] = text[i];
        ++i;
    }
    clip_os[i] = '\0';
}

const char *clipboard_text(void)
{
    return clip_os;
}

bool clipboard_has_text(void)
{
    return clip_os[0] != '\0';
}
