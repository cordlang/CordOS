#ifndef CORDOS_CLIPBOARD_H
#define CORDOS_CLIPBOARD_H

#include "types.h"

#define CLIPBOARD_MAX 512u

void clipboard_init(void);
void clipboard_set_text(const char *text);
const char *clipboard_text(void);
bool clipboard_has_text(void);

#endif
