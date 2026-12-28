#ifndef CORDOS_METRICS_H
#define CORDOS_METRICS_H

#include "types.h"

/* Design is authored at 1080p. Scale to the live framebuffer. */

u32 ui_px(u32 at_1080);
static inline u32 ui_at_least(u32 design, u32 minimum)
{
    u32 value = ui_px(design);
    return value < minimum ? minimum : value;
}

#define UI_TITLE_HEIGHT ui_at_least(48u, 40u)
#define UI_CLOSE_SIZE ui_at_least(28u, 26u)

u32 ui_margin(void);
u32 ui_content_w(void);
u32 ui_text_scale(void);
u32 ui_gap(void);

#endif
