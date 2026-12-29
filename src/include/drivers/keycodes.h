#ifndef CORDOS_KEYCODES_H
#define CORDOS_KEYCODES_H

#include "types.h"

/* Beyond Unicode scalar values; keyboard pushes these for UI navigation. */
#define KEY_UP    0x110001u
#define KEY_DOWN  0x110002u
#define KEY_LEFT  0x110003u
#define KEY_RIGHT 0x110004u
#define KEY_F1    0x110010u
#define KEY_FILES   0x110011u
#define KEY_MONITOR 0x110012u
#define KEY_THEME   0x110013u
#define KEY_BENCH   0x110014u
#define KEY_ROWS    0x110015u
#define KEY_HOME  0x110020u
#define KEY_END   0x110021u
#define KEY_SPOTLIGHT 0x110030u
#define KEY_PRINTSCR  0x110031u
#define KEY_VOL_UP    0x110032u
#define KEY_VOL_DOWN  0x110033u
#define KEY_MUTE      0x110034u
#define KEY_LOCK      0x110035u

static inline bool key_is_special(u32 code)
{
    return code >= 0x110000u;
}

#endif
