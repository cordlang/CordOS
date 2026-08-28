#ifndef CORDOS_SCREENSHOT_H
#define CORDOS_SCREENSHOT_H

#include "types.h"

#define SCREENSHOT_NAME "shot.bmp"
#define SCREENSHOT_W    240u
#define SCREENSHOT_H    135u

void screenshot_init(void);
/* Capture the visible framebuffer. Writes NosFS when a disk is mounted. */
int screenshot_capture(void);
bool screenshot_in_ram(void);
u32 screenshot_ram_size(void);

#endif
