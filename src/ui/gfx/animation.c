#include "animation.h"
#include "draw.h"
#include "fb.h"
#include "mouse.h"
#include "time.h"

#define UI_FADE_STEPS 8u
#define UI_FADE_DELAY_MS 16u
#define UI_XFADE_STEPS 14u

static const u8 *s_xfade_from;
static u32 s_xfade_elapsed;
static u32 s_xfade_dur;
static bool s_xfade_on;

u8 ui_smoothstep(u8 t)
{
    u32 v = t;
    v = (v * v * (3u * 255u - 2u * v)) / (255u * 255u);
    if (v > 255u) {
        v = 255u;
    }
    return (u8)v;
}

u8 ui_ease_out_cubic(u8 t)
{
    u32 u = 255u - (u32)t;
    u32 v = 255u - (u * u * u) / (255u * 255u);
    if (v > 255u) {
        v = 255u;
    }
    return (u8)v;
}

static void ui_wait_ms(u32 milliseconds)
{
    u32 start = time_uptime_ms();

    while (time_uptime_ms() - start < milliseconds) {
        __asm__ volatile("hlt");
    }
}

static void ui_present_overlay(u8 alpha)
{
    fb_present_dimmed(alpha);
}

static void ui_transition_cursor_end(void)
{
    fb_compose_begin();
    cursor_invalidate();
    cursor_flip((u32)mouse_x(), (u32)mouse_y());
}

void ui_fade_in(void)
{
    u32 step;

    if (!fb_compose_ready()) {
        return;
    }

    cursor_invalidate();
    for (step = 0; step <= UI_FADE_STEPS; ++step) {
        u8 alpha = (u8)(255u - (step * 255u) / UI_FADE_STEPS);
        ui_present_overlay(alpha);
        ui_wait_ms(UI_FADE_DELAY_MS);
    }
    ui_transition_cursor_end();
}

void ui_fade_out(void)
{
    u32 step;

    if (!fb_compose_ready()) {
        return;
    }

    cursor_invalidate();
    for (step = 0; step <= UI_FADE_STEPS; ++step) {
        u8 alpha = (u8)((step * 255u) / UI_FADE_STEPS);
        ui_present_overlay(alpha);
        ui_wait_ms(UI_FADE_DELAY_MS);
    }
    cursor_invalidate();
}

void ui_crossfade_from_n(const u8 *old_front, u32 steps)
{
    u32 step;

    if (steps < 2u) {
        steps = 2u;
    }
    if (steps > 24u) {
        steps = 24u;
    }

    if (old_front == NULL || !fb_compose_ready()) {
        if (fb_compose_ready()) {
            fb_compose_present();
        }
        return;
    }

    cursor_invalidate();
    for (step = 0; step <= steps; ++step) {
        u32 t = (step * 255u) / steps;

        t = ui_smoothstep((u8)t);
        fb_blend_to_front(old_front, (u8)t);
        ui_wait_ms(UI_FADE_DELAY_MS);
    }
    fb_compose_begin();
    cursor_invalidate();
}

void ui_crossfade_from(const u8 *old_front)
{
    ui_crossfade_from_n(old_front, UI_XFADE_STEPS);
}

void ui_xfade_start(const u8 *old_front, u32 duration_ms)
{
    if (old_front == NULL || !fb_compose_ready()) {
        s_xfade_on = false;
        s_xfade_from = NULL;
        if (fb_compose_ready()) {
            fb_compose_present();
            cursor_invalidate();
            cursor_flip((u32)mouse_x(), (u32)mouse_y());
        }
        return;
    }
    s_xfade_from = old_front;
    s_xfade_elapsed = 0;
    s_xfade_dur = duration_ms < 40u ? 40u : duration_ms;
    s_xfade_on = true;
    cursor_invalidate();
    fb_blend_to_front(old_front, 0);
}

bool ui_xfade_tick(u32 dt_ms)
{
    u32 t;

    if (!s_xfade_on || s_xfade_from == NULL) {
        return false;
    }
    if (dt_ms == 0u) {
        dt_ms = 16u;
    }
    if (dt_ms > 40u) {
        dt_ms = 40u;
    }
    s_xfade_elapsed += dt_ms;
    if (s_xfade_elapsed >= s_xfade_dur) {
        fb_blend_to_front(s_xfade_from, 255u);
        fb_compose_begin();
        cursor_invalidate();
        cursor_flip((u32)mouse_x(), (u32)mouse_y());
        s_xfade_on = false;
        s_xfade_from = NULL;
        return false;
    }
    t = (s_xfade_elapsed * 255u) / s_xfade_dur;
    if (t > 255u) {
        t = 255u;
    }
    t = ui_ease_out_cubic((u8)t);
    fb_blend_to_front(s_xfade_from, (u8)t);
    cursor_flip((u32)mouse_x(), (u32)mouse_y());
    return true;
}

bool ui_xfade_busy(void)
{
    return s_xfade_on;
}

void ui_xfade_cancel(void)
{
    s_xfade_on = false;
    s_xfade_from = NULL;
}
