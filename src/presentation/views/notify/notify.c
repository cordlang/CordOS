#include "notify.h"
#include "draw.h"
#include "font.h"
#include "fb.h"
#include "string.h"
#include "time.h"

#define TOAST_MAX 96u

static char toast_os[TOAST_MAX];
static u32 toast_until;
static bool toast_was;

void notify_init(void)
{
    toast_os[0] = '\0';
    toast_until = 0;
    toast_was = false;
}

void notify_show(const char *text, u32 ms)
{
    u32 i = 0;

    if (text == NULL) {
        toast_os[0] = '\0';
        toast_until = 0;
        return;
    }
    while (text[i] != '\0' && i + 1u < TOAST_MAX) {
        toast_os[i] = text[i];
        ++i;
    }
    toast_os[i] = '\0';
    toast_until = time_uptime_ms() + (ms == 0u ? 2200u : ms);
}

bool notify_visible(void)
{
    if (toast_os[0] == '\0') {
        return false;
    }
    if (time_uptime_ms() >= toast_until) {
        toast_os[0] = '\0';
        return false;
    }
    return true;
}

bool notify_changed(void)
{
    bool now = notify_visible();
    bool changed = now != toast_was;

    toast_was = now;
    return changed;
}

void notify_draw(void)
{
    u32 sw;
    u32 tw;
    u32 x;
    u32 y;
    u32 w;
    u32 h;

    if (!notify_visible()) {
        return;
    }
    sw = fb_width();
    tw = draw_text_width(toast_os, 1);
    w = tw + 40u;
    if (w < 160u) {
        w = 160u;
    }
    if (w + 24u > sw) {
        w = sw > 24u ? sw - 24u : sw;
    }
    h = FONT_LINE + 16u;
    x = sw > w ? (sw - w) / 2u : 8u;
    y = 64u;
    draw_surface(x, y, w, h, 14u, true);
    draw_round_fill(x + 9u, y + h / 2u - 2u, 5u, 5u, 2u, THEME_ACCENT, 255u);
    draw_text_clip(x + 20u, y + 8u, x + w - 12u, toast_os, THEME_FG, 1);
}
