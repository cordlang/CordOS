#ifndef CORDOS_NOTIFY_H
#define CORDOS_NOTIFY_H

#include "types.h"

void notify_init(void);
void notify_show(const char *text, u32 ms);
bool notify_visible(void);
/* True when a toast appeared or expired since the last call. */
bool notify_changed(void);
void notify_draw(void);

#endif
