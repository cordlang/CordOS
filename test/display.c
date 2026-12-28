/* Use the real pixel routines with RAM in place of video memory. */
#include "../src/adapters/hardware/fb/fb.c"
#include "../src/presentation/views/desktop/desktop_priv.h"
#define CHECK(x) do { if (!(x)) return __LINE__; } while (0)

u32 i18n_lang_count(void) { return 2u; }

int main(void)
{
    struct multiboot2_tag_framebuffer f = {
        .addr = 4096, .width = 17, .height = 2, .pitch = 72, .bpp = 32
    };
    CHECK(fb_geometry_valid(&f));
    f.pitch = 64;
    CHECK(!fb_geometry_valid(&f));
    f.pitch = 72;
    f.height = ~0u;
    CHECK(!fb_geometry_valid(&f));
    CHECK(!fb_span_valid(~0ull - 10, 12));

    fb_ready = true;
    for (u32 bits = 16; bits <= 32; bits += 8) {
        for (u32 pad = 0; pad <= 2; pad++) {
            u32 pixels[40] = {0};
            fb_base = (u8 *)&pixels[1];
            fb_w = 17;
            fb_h = 2;
            fb_bits = bits;
            fb_pitch_bytes = (17 + pad) * (bits / 8);
            fb_fill_rect(16, 0, ~0u, 1, 255, 0, 0);
            u8 r, g, b;
            CHECK(fb_get_pixel(16, 0, &r, &g, &b) && r >= 248 && !g && !b);
            CHECK(fb_get_pixel(0, 1, &r, &g, &b) && !r && !g && !b);
            fb_fill_rect(0, 1, ~0u, ~0u, 255, 255, 255);
            CHECK(!pixels[0] && !pixels[39]);
            CHECK(!fb_set_pixel(fb_w, 0, 0, 0, 0));
        }
    }
    const u32 modes[][2] = {
        {640,480}, {800,600}, {1024,768}, {1280,720}, {1366,768},
        {1920,1080}, {2560,1440}, {3840,2160}, {600,1920}
    };
    for (u32 m = 0; m < sizeof(modes)/sizeof(modes[0]); m++) {
        fb_w = modes[m][0];
        fb_h = modes[m][1];
        u32 dx, dy, dw, dh;
        dock_geom(&dx, &dy, &dw, &dh);
        CHECK(dx + dw <= fb_w && dy + dh <= fb_h);
        CHECK(dock_slot_x(dx, DOCK_APPS - 1) + DOCK_SLOT <= dx + dw);
        for (u32 i = 0; i < ICON_COUNT; i++) {
            u32 x, y, w, h;
            icon_geom(i, &x, &y, &w, &h);
            CHECK(w >= 48 && h >= 48 + FONT_HEIGHT && x + w <= fb_w && y + h <= dy);
        }
        struct window settings = {.h = dy - 16u};
        if (settings.h > 680u && settings.h > ui_px(720u))
            settings.h = ui_at_least(720u, 680u);
        u32 lang, wp, icons, volume;
        settings_layout(&settings, &lang, &wp, &icons, &volume);
        CHECK(lang >= TITLE_H && lang + 48u <= wp);
        CHECK(wp + WP_THUMB_H + 29u <= icons);
        CHECK(icons + IC_THUMB + 30u <= volume - 10u);
        CHECK(volume + 26u <= settings.h);
        CHECK(2u * WP_THUMB_W + WP_THUMB_GAP + 88u <= fb_w);
        CHECK(4u * IC_THUMB + 3u * IC_THUMB_GAP + 88u <= fb_w);
        struct window win = {.x = 9000, .rest_y = 9000, .w = 400, .h = 300};
        clamp_win(&win);
        CHECK(win.x >= 0 && win.y >= 0);
        CHECK(win.x + win.w <= fb_w && win.y + win.h <= dy);
    }
    return 0;
}
