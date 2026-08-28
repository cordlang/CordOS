#ifndef CORDOS_CAMERA_H
#define CORDOS_CAMERA_H

#include "types.h"

#define CAMERA_W 160u
#define CAMERA_H 120u

void camera_init(void);
void camera_poll(void);
/* Drop a stale bind after EHCI re-enumeration. */
void camera_reset(void);
bool camera_present(void);
bool camera_live(void);
const u8 *camera_rgb(void); /* CAMERA_W * CAMERA_H * 3 RGB */
int camera_save_bmp(void);

#endif
