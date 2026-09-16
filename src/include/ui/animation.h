#ifndef CORDOS_ANIMATION_H
#define CORDOS_ANIMATION_H

#include "types.h"

void ui_fade_in(void);
void ui_fade_out(void);
/* old_front is a full framebuffer capture; new scene must already be in the
 * compose backbuffer. Blends old → new onto the screen. */
void ui_crossfade_from(const u8 *old_front);
/* Same blend; steps is the number of in-between frames (clamped). */
void ui_crossfade_from_n(const u8 *old_front, u32 steps);

/* Non-blocking crossfade driven by the session/desktop tick. */
void ui_xfade_start(const u8 *old_front, u32 duration_ms);
bool ui_xfade_tick(u32 dt_ms);
bool ui_xfade_busy(void);
void ui_xfade_cancel(void);

u8 ui_ease_out_cubic(u8 t);
u8 ui_smoothstep(u8 t);

#endif
