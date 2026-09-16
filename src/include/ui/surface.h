#ifndef CORDOS_SURFACE_H
#define CORDOS_SURFACE_H

#include "types.h"

/*
 * Minimal per-window host surface (Fase 15 / per-process aspace).
 * Terminal uses console scrollback as the surface; this tracks a
 * damage rect the compositor can present without Wayland.
 */
struct ui_surface {
    u32 win_id;
    u32 width;
    u32 height;
    u32 damage_x;
    u32 damage_y;
    u32 damage_w;
    u32 damage_h;
    u8 dirty;
};

void surface_init(void);
void surface_bind(u32 win_id, u32 w, u32 h);
void surface_unbind(u32 win_id);
void surface_damage(u32 win_id, u32 x, u32 y, u32 w, u32 h);
int surface_take_damage(u32 win_id, struct ui_surface *out);

#endif
