#ifndef CORDOS_THEME_H
#define CORDOS_THEME_H

#include "types.h"

struct rgb {
    u8 r;
    u8 g;
    u8 b;
};

/* Use one palette for the session, including the shell and overlays. */
extern bool ui_light;
#define THEME_BG0 (ui_light ? (struct rgb){0xff, 0xff, 0xff} : (struct rgb){0x18, 0x1c, 0x24})
#define THEME_BG1 (ui_light ? (struct rgb){0xf2, 0xf4, 0xf8} : (struct rgb){0x23, 0x29, 0x33})
#define THEME_BG2 (ui_light ? (struct rgb){0xf7, 0xf8, 0xfb} : (struct rgb){0x1c, 0x20, 0x29})
#define THEME_FG (ui_light ? (struct rgb){0x17, 0x1c, 0x26} : (struct rgb){0xf3, 0xf5, 0xfa})
#define THEME_FG_DIM (ui_light ? (struct rgb){0x52, 0x5e, 0x70} : (struct rgb){0xb8, 0xc2, 0xd2})
#define THEME_INK (ui_light ? (struct rgb){0x17, 0x1c, 0x26} : (struct rgb){0xf3, 0xf5, 0xfa})
#define THEME_INK_DIM (ui_light ? (struct rgb){0x52, 0x5e, 0x70} : (struct rgb){0xb8, 0xc2, 0xd2})
#define THEME_ACCENT (ui_light ? (struct rgb){0x21, 0x5a, 0xc2} : (struct rgb){0x85, 0xbc, 0xff})
#define THEME_DANGER (ui_light ? (struct rgb){0xb4, 0x25, 0x37} : (struct rgb){0xff, 0x87, 0x87})
#define THEME_BORDER (ui_light ? (struct rgb){0xc8, 0xcf, 0xda} : (struct rgb){0x45, 0x4e, 0x5e})
#define THEME_FIELD (ui_light ? (struct rgb){0xf0, 0xf3, 0xf8} : (struct rgb){0x14, 0x18, 0x20})
#define THEME_SHADOW (ui_light ? (struct rgb){0x27, 0x30, 0x44} : (struct rgb){0x05, 0x08, 0x0e})
#define THEME_TITLE (ui_light ? (struct rgb){0xff, 0xff, 0xff} : (struct rgb){0x1b, 0x20, 0x29})
#define THEME_HOVER (ui_light ? (struct rgb){0xdc, 0xe8, 0xff} : (struct rgb){0x30, 0x42, 0x5c})
#define THEME_GRID (ui_light ? (struct rgb){0xe2, 0xe6, 0xee} : (struct rgb){0x34, 0x3c, 0x48})
#define THEME_GLASS (ui_light ? (struct rgb){0xff, 0xff, 0xff} : (struct rgb){0x1b, 0x20, 0x29})

#define THEME_RAD_WIN   12u
#define THEME_RAD_CARD  18u
#define THEME_RAD_BTN   12u
#define THEME_RAD_FIELD 10u
#define THEME_RAD_DOCK  16u
#define THEME_RAD_TILE  14u
#define THEME_GLASS_A   218u
#define THEME_SHADOW_A  90u

#endif
