#include "widget.h"
#include "compositor.h"
#include "draw.h"
#include "fb.h"
#include "font.h"
#include "mouse.h"
#include "theme.h"

#define UI_MAX 48u
#define UI_HOVER_MS 110u
#define UI_PRESS_MS 70u
#define UI_IDLE 40u

#define W_GLASS THEME_FIELD
#define W_WHITE THEME_FG
#define W_MUTED THEME_FG_DIM

struct ui_item {
    u32 id;
    u8 hover;
    u8 press;
    u8 target;
    bool used;
    bool shown;
};

static struct ui_item s_items[UI_MAX];
static u32 s_n;
static i32 s_mx;
static i32 s_my;
static u8 s_buttons;
static u8 s_prev_buttons;
static bool s_click;
static bool s_pointer;
static bool s_busy;
static bool s_want_full;
static bool s_begun;
static bool s_cursor_override;
static enum cursor_kind s_cursor_kind;
static u32 s_prev_ms;
static u32 s_dt_ms;

static u8 mix_u8(u8 a, u8 b, u8 t)
{
    return (u8)(((u32)a * (255u - (u32)t) + (u32)b * (u32)t) / 255u);
}

static bool in_rect(i32 px, i32 py, u32 x, u32 y, u32 w, u32 h)
{
    return px >= (i32)x && py >= (i32)y && px < (i32)(x + w) &&
           py < (i32)(y + h);
}

static struct ui_item *item_get(u32 id)
{
    u32 i;

    for (i = 0; i < s_n; ++i) {
        if (s_items[i].id == id) {
            s_items[i].used = true;
            return &s_items[i];
        }
    }
    if (s_n >= UI_MAX) {
        return &s_items[0];
    }
    s_items[s_n].id = id;
    s_items[s_n].hover = 0;
    s_items[s_n].press = 0;
    s_items[s_n].target = 0;
    s_items[s_n].used = true;
    s_items[s_n].shown = false;
    ++s_n;
    return &s_items[s_n - 1u];
}

static u8 approach_timed(u8 cur, u8 dest, u32 dur_ms)
{
    u32 step = s_dt_ms != 0u ? s_dt_ms : 16u;

    if (dur_ms == 0u) {
        dur_ms = 1u;
    }
    step = ((255u * step) + dur_ms - 1u) / dur_ms;
    if (step == 0u) {
        step = 1u;
    }
    if (step > 255u) {
        step = 255u;
    }
    if (cur < dest) {
        u8 d = (u8)(dest - cur);
        return (u8)(cur + (d > step ? (u8)step : d));
    }
    if (cur > dest) {
        u8 d = (u8)(cur - dest);
        return (u8)(cur - (d > step ? (u8)step : d));
    }
    return cur;
}

static void paint_glass(u32 x, u32 y, u32 w, u32 h, u8 focus, u8 press)
{
    u8 glass_a = mix_u8(182u, 236u, focus);
    u32 inset = ((u32)press * 2u) / 255u;
    u32 lift = ((u32)focus * 1u) / 255u;
    u32 sink = ((u32)press * 2u) / 255u;
    u32 px = x + inset;
    u32 py = (y + sink >= lift + inset) ? (y + sink - lift - inset) : 0u;
    u32 pw = (w > inset * 2u) ? (w - inset * 2u) : w;
    u32 ph = (h > inset * 2u) ? (h - inset * 2u) : h;
    u32 rad = ph / 2u < THEME_RAD_BTN ? ph / 2u : THEME_RAD_BTN;

    if (pw == 0u || ph == 0u) {
        return;
    }
    fb_compose_begin();
    draw_round_fill(px, py, pw, ph, rad, W_GLASS, glass_a);
    draw_round_fill(px, py, pw, ph, rad, THEME_ACCENT, mix_u8(0u, 42u, focus));
    if (press)
        draw_round_fill(px, py, pw, ph, rad, THEME_SHADOW, mix_u8(0u, 32u, press));
}

static void paint_label(u32 x, u32 y, u32 w, u32 h, const char *label, u8 press)
{
    if (w <= 16u) return;
    draw_fit(x + 8u, y + (((u32)press + 127u) / 255u), w - 16u, h, label, W_WHITE, true);
}

static bool widget_hot(u32 x, u32 y, u32 w, u32 h, bool enabled)
{
    return enabled && in_rect(s_mx, s_my, x, y, w, h);
}

static bool widget_click(bool hot, bool enabled)
{
    bool down = (s_buttons & MOUSE_LEFT) != 0;
    bool was = (s_prev_buttons & MOUSE_LEFT) != 0;

    if (!enabled || !hot || s_click) {
        return false;
    }
    if (down && !was) {
        s_click = true;
        return true;
    }
    return false;
}

static bool run_visual(struct ui_item *it, u32 x, u32 y, u32 w, u32 h,
                       bool hot, bool selected, bool down)
{
    u8 prev;
    u8 next;
    u8 prev_press;
    u8 next_press;

    it->target = selected ? (hot ? 255u : 220u) : (hot ? 175u : UI_IDLE);
    prev = it->hover;
    next = approach_timed(prev, it->target, UI_HOVER_MS);
    it->hover = next;
    prev_press = it->press;
    next_press = approach_timed(prev_press, down ? 255u : 0u, UI_PRESS_MS);
    it->press = next_press;
    if (next != it->target) {
        s_busy = true;
    }
    if (next_press != (down ? 255u : 0u)) {
        s_busy = true;
    }
    if (hot) {
        s_pointer = true;
    }
    if (it->shown && prev == next && prev_press == next_press &&
        next == it->target && next_press == (down ? 255u : 0u) &&
        !s_want_full) {
        return false;
    }
    it->shown = true;
    paint_glass(x, y, w, h, next, next_press);
    ui_comp_damage(x, y, w, h);
    return true;
}

void ui_begin(i32 mx, i32 my, u8 buttons, u32 now_ms)
{
    u32 i;

    s_mx = mx;
    s_my = my;
    if (!s_begun) {
        s_dt_ms = 16u;
    } else if (now_ms >= s_prev_ms) {
        s_dt_ms = now_ms - s_prev_ms;
        if (s_dt_ms < 8u) {
            s_dt_ms = 8u;
        } else if (s_dt_ms > 40u) {
            s_dt_ms = 40u;
        }
    } else {
        s_dt_ms = 16u;
    }
    s_prev_ms = now_ms;
    s_prev_buttons = s_begun ? s_buttons : buttons;
    s_buttons = buttons;
    s_click = false;
    s_pointer = false;
    s_busy = false;
    s_want_full = ui_comp_is_full();
    s_cursor_override = false;
    s_begun = true;
    for (i = 0; i < s_n; ++i) {
        s_items[i].used = false;
    }
}

void ui_tick(u32 dt_ms)
{
    if (dt_ms < 8u) {
        dt_ms = 8u;
    } else if (dt_ms > 40u) {
        dt_ms = 40u;
    }
    s_dt_ms = dt_ms;
}

u32 ui_dt_ms(void)
{
    return s_dt_ms != 0u ? s_dt_ms : 16u;
}

void ui_want_full(void)
{
    s_want_full = true;
    ui_comp_mark_full();
}

void ui_invalidate(void)
{
    u32 i;

    /* Reset widget paint cache without forcing another full LFB copy —
     * desktop_redraw already presented the scene. */
    for (i = 0; i < s_n; ++i) {
        s_items[i].shown = false;
    }
}

void ui_set_cursor_kind(enum cursor_kind kind)
{
    s_cursor_override = true;
    s_cursor_kind = kind;
}

void ui_end(void)
{
    u32 i;
    u32 w = 0;

    for (i = 0; i < s_n; ++i) {
        if (s_items[i].used) {
            s_items[w++] = s_items[i];
        }
    }
    s_n = w;
    if (s_cursor_override) {
        cursor_set_kind(s_cursor_kind);
    } else {
        cursor_set_kind(s_pointer ? CURSOR_KIND_POINTER : CURSOR_KIND_ARROW);
    }
    if (s_want_full || ui_comp_has_damage()) {
        ui_comp_present();
    } else {
        fb_compose_end();
        cursor_draw((u32)(s_mx < 0 ? 0 : s_mx), (u32)(s_my < 0 ? 0 : s_my));
    }
}

bool ui_busy(void)
{
    return s_busy;
}

bool ui_took_click(void)
{
    return s_click;
}

bool ui_button(u32 id, u32 x, u32 y, u32 w, u32 h, const char *label,
               bool selected, bool enabled)
{
    struct ui_item *it = item_get(id);
    bool hot = widget_hot(x, y, w, h, enabled);
    bool down = hot && enabled && (s_buttons & MOUSE_LEFT) != 0;
    bool painted;

    painted = run_visual(it, x, y, w, h, hot, selected, down);
    if (!enabled) {
        it->target = UI_IDLE / 2u;
    }
    if (painted) {
        if (selected && enabled && w > 16u) {
            draw_round_fill(x, y, w, h, THEME_RAD_BTN, THEME_ACCENT, 255u);
            if (hot)
                draw_round_fill(x, y, w, h, THEME_RAD_BTN, THEME_BG0, down ? 54u : 22u);
            draw_fit(x + 8u, y + (down ? 1u : 0u), w - 16u, h, label, THEME_BG0, true);
        } else if (!enabled && w > 16u) {
            draw_fit(x + 8u, y, w - 16u, h, label, W_MUTED, true);
        } else {
            paint_label(x, y, w, h, label, it->press);
        }
    }
    return widget_click(hot, enabled);
}

bool ui_pill(u32 id, u32 x, u32 y, u32 w, u32 h, const char *label,
             bool selected)
{
    struct ui_item *it = item_get(id);
    bool hot = widget_hot(x, y, w, h, true);
    bool down = hot && (s_buttons & MOUSE_LEFT) != 0;
    bool painted;

    painted = run_visual(it, x, y, w, h, hot, selected, down);
    if (painted && label != NULL) {
        draw_text_clip(x + 18u, y + 12u + (((u32)it->press + 127u) / 255u),
                       x + (w > 52u ? w - 52u : w), label, W_WHITE, 1);
    }
    return widget_click(hot, true);
}

bool ui_field(u32 id, u32 x, u32 y, u32 w, u32 h, const char *text,
              bool password, bool focused, const char *placeholder)
{
    struct ui_item *it = item_get(id);
    bool hot = widget_hot(x, y, w, h, true);
    bool down = hot && (s_buttons & MOUSE_LEFT) != 0;
    bool painted;
    bool has = text != NULL && text[0] != '\0';
    u32 ty = y + (h > 16u ? (h - 16u) / 2u : 0);

    painted = run_visual(it, x, y, w, h, hot, focused, down);
    if (painted) {
        if (focused && w > 6u && h > 6u) {
            draw_round_fill(x, y, w, h, THEME_RAD_FIELD, THEME_ACCENT, 220u);
            draw_round_fill(x+2u, y+2u, w-4u, h-4u, THEME_RAD_FIELD-2u, W_GLASS, 255u);
        }
        if (has && password) {
            u32 n = 0;
            u32 i;
            u32 start;
            const u32 max_dots = 18u;
            const u32 dot = 5u;
            const u32 gap = 6u;

            while (text[n] != '\0') {
                ++n;
            }
            start = (n > max_dots) ? (n - max_dots) : 0;
            for (i = start; i < n; ++i) {
                u32 dx = x + 14u + (i - start) * (dot + gap);
                draw_round_fill(dx, y + (h > dot ? (h - dot) / 2u : 0), dot, dot,
                                dot / 2u, W_WHITE, 230u);
            }
        } else if (has) {
            draw_text_h(x + 14u, ty, text, W_WHITE, 16u);
        } else if (placeholder != NULL) {
            draw_text_h(x + 14u, ty, placeholder, W_MUTED, 16u);
        }
        if (focused) {
            u32 cx = x + 14u;
            if (has && !password) {
                cx += draw_text_width_h(text, 16u) + 2u;
            }
            fb_fill_rect(cx, y + 8u, 2u, (h > 16u) ? (h - 16u) : h, W_WHITE.r,
                         W_WHITE.g, W_WHITE.b);
        }
    }
    return widget_click(hot, true);
}

bool ui_icon_btn(u32 id, u32 x, u32 y, u32 w, u32 h, enum ui_icon icon,
                 bool accent, bool running)
{
    struct ui_item *it = item_get(id);
    bool hot = widget_hot(x, y, w, h, true);
    bool down = hot && (s_buttons & MOUSE_LEFT) != 0;
    u8 prev;
    u8 next;
    u8 prev_press;
    u8 next_press;
    u32 ix;
    u32 iy;
    u32 isz = (h > 16u) ? (h - 16u) : h;
    struct rgb col;

    if (isz > 40u) {
        isz = 40u;
    }
    it->target = (hot || accent) ? 255u : UI_IDLE;
    prev = it->hover;
    next = approach_timed(prev, it->target, UI_HOVER_MS);
    it->hover = next;
    prev_press = it->press;
    next_press = approach_timed(prev_press, down ? 255u : 0u, UI_PRESS_MS);
    it->press = next_press;
    if (next != it->target) {
        s_busy = true;
    }
    if (next_press != (down ? 255u : 0u)) {
        s_busy = true;
    }
    if (hot) {
        s_pointer = true;
    }
    if (!it->shown || prev != next || prev_press != next_press || s_want_full) {
        it->shown = true;
        u8 a = (u8)(20u + ((u32)next * 150u) / 255u);
        i32 yoff = (i32)(((u32)next_press * 3u) / 255u) -
                   (i32)(((u32)next * 4u) / 255u);
        i32 bg_y = (i32)y + yoff;
        i32 icon_y = (i32)(y + (h > isz ? (h - isz) / 2u : 0)) + yoff;
        i32 dot_y = (i32)(y + h - 11u) + yoff;
        fb_compose_begin();
        if (next > 8u) {
            draw_round_fill(x + 6u, (u32)(bg_y + 8), w > 12u ? w - 12u : w,
                            h > 16u ? h - 16u : h, 14u, THEME_HOVER, a);
        }
        ix = x + (w > isz ? (w - isz) / 2u : 0);
        iy = (icon_y > 0) ? (u32)icon_y : 0u;
        col = (accent || next > 128u) ? THEME_ACCENT : THEME_FG;
        draw_icon(ix, iy, isz, icon, col);
        if (running) {
            u32 dot = x + (w > 6u ? (w - 6u) / 2u : 0);
            draw_round_fill(dot, (dot_y > 0) ? (u32)dot_y : 0u,
                            6u, 6u, 3u, THEME_ACCENT,
                            255u);
        }
        ui_comp_damage(x, y, w, h);
    }
    return widget_click(hot, true);
}

bool ui_clicked(u32 id, u32 x, u32 y, u32 w, u32 h)
{
    bool hot = widget_hot(x, y, w, h, true);

    (void)id;
    if (hot) {
        s_pointer = true;
    }
    return widget_click(hot, true);
}
