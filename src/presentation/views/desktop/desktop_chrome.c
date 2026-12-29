#include "brand.h"
#include "desktop_priv.h"





static void date_refresh(u8 day, u8 mon)
{
    const char *mn;

    if (day < 1u || day > 31u) {
        day = 1;
    }
    if (mon < 1u || mon > 12u) {
        mon = 1;
    }
    mn = i18n_month_abbr(mon);
    if (i18n_date_day_first()) {
        s_date[0] = (char)('0' + (day / 10u));
        s_date[1] = (char)('0' + (day % 10u));
        s_date[2] = ' ';
        s_date[3] = mn[0];
        s_date[4] = mn[1];
        s_date[5] = mn[2];
        s_date[6] = '\0';
    } else {
        s_date[0] = mn[0];
        s_date[1] = mn[1];
        s_date[2] = mn[2];
        s_date[3] = ' ';
        s_date[4] = (char)('0' + (day / 10u));
        s_date[5] = (char)('0' + (day % 10u));
        s_date[6] = '\0';
    }
}

void clock_refresh(void)
{
    struct rtc_time now;

    if (!rtc_read(&now)) {
        s_clock[0] = '0';
        s_clock[1] = '0';
        s_clock[2] = ':';
        s_clock[3] = '0';
        s_clock[4] = '0';
        s_clock[5] = '\0';
        date_refresh(1u, 1u);
        return;
    }
    s_clock[0] = (char)('0' + (now.hour / 10u));
    s_clock[1] = (char)('0' + (now.hour % 10u));
    s_clock[2] = ':';
    s_clock[3] = (char)('0' + (now.minute / 10u));
    s_clock[4] = (char)('0' + (now.minute % 10u));
    s_clock[5] = '\0';
    date_refresh(now.day, now.month);
}

static enum ui_icon battery_icon(void)
{
    u32 pct;

    if (!power_has_battery()) {
        return UI_ICON_BAT_CHARGE;
    }
    pct = power_battery_percent();
    if (power_on_ac() && pct < 95u) {
        return UI_ICON_BAT_CHARGE;
    }
    if (pct <= 20u) {
        return UI_ICON_BAT_LOW;
    }
    if (pct <= 65u) {
        return UI_ICON_BAT_HALF;
    }
    return UI_ICON_BAT_FULL;
}

bool clock_changed(void)
{
    struct rtc_time now;

    if (!rtc_read(&now)) {
        return false;
    }
    if (now.minute == (u8)s_last_min && now.day == s_last_day &&
        now.month == s_last_month && now.year == s_last_year) {
        return false;
    }
    s_last_min = now.minute;
    s_last_day = now.day;
    s_last_month = now.month;
    s_last_year = now.year;
    s_clock[0] = (char)('0' + (now.hour / 10u));
    s_clock[1] = (char)('0' + (now.hour % 10u));
    s_clock[2] = ':';
    s_clock[3] = (char)('0' + (now.minute / 10u));
    s_clock[4] = (char)('0' + (now.minute % 10u));
    s_clock[5] = '\0';
    date_refresh(now.day, now.month);
    return true;
}

void dock_geom(u32 *x, u32 *y, u32 *w, u32 *h)
{
    u32 screen_w = fb_width();
    u32 dock_w = DOCK_PADX * 2u + DOCK_APPS * DOCK_SLOT;

    if (dock_w + 16u > screen_w) {
        dock_w = screen_w > 16u ? screen_w - 16u : screen_w;
    }
    *w = dock_w;
    *h = DOCK_H;
    *x = screen_w > dock_w ? (screen_w - dock_w) / 2u : 0;
    *y = fb_height() > (DOCK_M + DOCK_H) ? fb_height() - DOCK_M - DOCK_H : 0;
}

void status_geom(u32 *x, u32 *y, u32 *w, u32 *h)
{
    u32 bat = 22u;

    *h = STAT_H;
    *w = 94u + bat;
    *x = fb_width() > *w + 22u ? fb_width() - *w - 22u : 8u;
    *y = 2u;
}

void icon_geom(u32 i, u32 *x, u32 *y, u32 *w, u32 *h)
{
    u32 sw = fb_width();
    u32 sh = fb_height();
    u32 cell_w = ui_px(128u);
    u32 cell_h = ui_px(108u);
    u32 gap = ui_px(28u);
    /* The icon and the font have fixed pixel sizes at small resolutions. */
    if (cell_w < 112u) cell_w = 112u;
    if (cell_h < 60u + FONT_HEIGHT) cell_h = 60u + FONT_HEIGHT;
    u32 cols = (sw + gap) / (cell_w + gap);
    if (cols >= ICON_COUNT) cols = ICON_COUNT;
    else if (cols >= 3u) cols = 3u;
    else if (!cols) cols = 1u;
    if (cell_w > sw) cell_w = sw;
    u32 rows = (ICON_COUNT + cols - 1u) / cols;
    u32 grid_w = cols * cell_w + (cols - 1u) * gap;
    u32 grid_h = rows * cell_h + (rows - 1u) * gap;
    u32 usable = (sh > DOCK_H + DOCK_M + DESK_TOP)
                     ? (sh - DOCK_H - DOCK_M - DESK_TOP) : sh;
    u32 x0 = (sw - grid_w) / 2u;
    u32 y0 = DESK_TOP + ((usable > grid_h) ? (usable - grid_h) / 2u : 8u);
    u32 col = i % cols;
    u32 row = i / cols;

    *x = x0 + col * (cell_w + gap);
    *y = y0 + row * (cell_h + gap);
    *w = cell_w;
    *h = cell_h;
}

void menu_geom(u32 *x, u32 *y, u32 *w, u32 *h)
{
    u32 dx;
    u32 dy;
    u32 dw;
    u32 dh;
    dock_geom(&dx, &dy, &dw, &dh);
    *w = 268u;
    *h = MENU_INSET * 2u + MENU_COUNT * MENU_ROW;
    *x = dock_slot_x(dx, 0);
    if (*x + *w + 8u > fb_width()) {
        *x = fb_width() > *w + 8u ? fb_width() - *w - 8u : 0;
    }
    *y = dy > *h + 12u ? dy - *h - 12u : 8u;
}

void ctx_geom(u32 *x, u32 *y, u32 *w, u32 *h)
{
    u32 sw = fb_width();
    u32 sh = fb_height();

    *w = 272u;
    *h = MENU_INSET * 2u + CTX_HEADER + CTX_COUNT * MENU_ROW + CTX_SEP;
    *x = (s_ctx_x > 0) ? (u32)s_ctx_x : 0;
    *y = (s_ctx_y > 0) ? (u32)s_ctx_y : 0;
    if (*x + *w + 8u > sw) {
        *x = sw > *w + 8u ? sw - *w - 8u : 0;
    }
    if (*y + *h + 8u > sh) {
        if ((u32)s_ctx_y > *h + 8u) {
            *y = (u32)s_ctx_y - *h;
        } else {
            *y = 8u;
        }
    }
}

static void draw_desktop_icons(void)
{
    const enum msg_id labels[ICON_COUNT] = {
        MSG_HOME_FILES, MSG_HOME_TERMINAL, MSG_HOME_SETTINGS, MSG_HOME_ABOUT,
        MSG_HOME_ACTIVITY, MSG_HOME_CAMERA
    };
    const enum ui_icon icons[ICON_COUNT] = {
        UI_ICON_FILES, UI_ICON_TERM, UI_ICON_SETTINGS, UI_ICON_ABOUT,
        UI_ICON_ACTIVITY, UI_ICON_CAMERA
    };
    u32 i;

    if (!s_show_icons) {
        return;
    }
    for (i = 0; i < ICON_COUNT; ++i) {
        u32 x;
        u32 y;
        u32 w;
        u32 h;
        u32 ix;
        u32 iy;
        bool hot = (s_hover == HIT_ICON + i);
        struct rgb label;
        icon_geom(i, &x, &y, &w, &h);
        label = hot ? THEME_ACCENT : THEME_FG;
        if (hot) {
            draw_glass(x, y, w, h > 24u ? h - 24u : h, 18, THEME_GLASS, 64u);
        }
        ix = x + (w > 48u ? (w - 48u) / 2u : 0);
        iy = y + (h - FONT_HEIGHT - 48u) / 3u;
        draw_icon(ix, iy, 48, icons[i], hot ? THEME_ACCENT : THEME_FG);
        const char *text = i18n(labels[i]);
        u32 lw = draw_text_width(text, 1) + 16u;
        if (lw > w) lw = w;
        u32 lx = x + (w - lw) / 2u;
        draw_round_fill(lx, y + h - FONT_HEIGHT, lw, FONT_HEIGHT, 12u, THEME_BG0, 210u);
        draw_fit(lx + 5u, y + h - FONT_HEIGHT, lw - 10u, FONT_HEIGHT, text, label, true);
    }
}

bool dock_app_running(enum win_kind kind)
{
    u32 i;

    for (i = 0; i < MAX_WIN; ++i) {
        if (s_win[i].used && !s_win[i].closing && s_win[i].kind == kind) {
            return true;
        }
    }
    return false;
}

static void draw_status(void)
{
    u32 sx;
    u32 sy;
    u32 sw;
    u32 sh;
    u32 bat = 22u;
    bool hot = (s_hover == HIT_STATUS);

    status_geom(&sx, &sy, &sw, &sh);
    if (hot) draw_round_fill(sx, sy, sw, sh, 8, THEME_HOVER, 220);
    draw_icon(sx + 6u, sy + (sh - bat) / 2u, bat, battery_icon(), THEME_FG);
    draw_fit(sx + 32u, sy, sw - 32u, sh, s_clock, THEME_FG, true);
}

void draw_dock(void)
{
    u32 dx;
    u32 dy;
    u32 dw;
    u32 dh;

    dock_geom(&dx, &dy, &dw, &dh);
    draw_surface(dx, dy, dw, dh, THEME_RAD_DOCK, true);
    draw_round_fill(dock_slot_x(dx, 2u), dy + dh/4u, 1u, dh/2u, 0u, THEME_BORDER, 180u);
}

void draw_dock_icons(void)
{
    const enum ui_icon apps[DOCK_APPS] = {
        UI_ICON_LAUNCHER, UI_ICON_LAUNCHER, UI_ICON_FILES, UI_ICON_TERM, UI_ICON_SETTINGS
    };
    const enum win_kind kinds[DOCK_APPS] = {
        WIN_FILES, WIN_FILES, WIN_FILES, WIN_TERM, WIN_SETTINGS
    };
    u32 dx;
    u32 dy;
    u32 dw;
    u32 dh;
    u32 i;
    bool launcher_hot = (s_hover == HIT_LAUNCHER) || s_menu;

    dock_geom(&dx, &dy, &dw, &dh);
    for (i = 0; i < DOCK_APPS; ++i) {
        u32 sx = dock_slot_x(dx, i);
        u32 ix = sx + (DOCK_SLOT > DOCK_ICON ? (DOCK_SLOT - DOCK_ICON) / 2u : 0);
        u32 iy = dy + (dh > DOCK_ICON ? (dh - DOCK_ICON) / 2u : 0);
        bool hot;
        bool run;
        struct rgb col;
        u32 lift = 0;

        if (i == 0u) {
            hot = launcher_hot;
            run = false;
        } else {
            hot = (s_hover == HIT_DOCK + (i - 1u));
            run = i == 1u ? s_spot : dock_app_running(kinds[i]);
        }
        if (hot) {
            lift = DOCK_LIFT;
            draw_round_fill(sx + 6u, dy + 8u > lift ? dy + 8u - lift : 0,
                            DOCK_SLOT > 12u ? DOCK_SLOT - 12u : 0u, dh > 16u ? dh - 16u : 0u, 14u, THEME_HOVER, 170u);
        }
        col = (i == 0u) ? THEME_ACCENT : (hot ? THEME_ACCENT : THEME_FG);
        iy = iy > lift ? iy - lift : 0;
        if (!i) {
            fb_blit_rgba_scaled_a(brand_login_rgba, BRAND_LOGIN_W, BRAND_LOGIN_H,
                                  ix - 4u, iy - 4u, DOCK_ICON + 8u, DOCK_ICON + 8u, 255);
        } else if (i == 1u) {
            u32 r = DOCK_ICON / 3u;
            draw_round_fill(ix, iy, r*2, r*2, r, col, 255);
            draw_round_fill(ix+2, iy+2, r*2-4, r*2-4, r-2, hot ? THEME_HOVER : THEME_GLASS, 255);
            for (u32 k = 0; k < r; ++k)
                draw_round_fill(ix+2*r-3+k, iy+2*r-3+k, 3, 3, 1, col, 255);
        } else {
            draw_icon(ix, iy, DOCK_ICON, apps[i], col);
        }
        if (run) {
            u32 dot = sx + (DOCK_SLOT > 6u ? (DOCK_SLOT - 6u) / 2u : 0);
            draw_round_fill(dot - 3u, dy + dh - 10u, 12u, 3u, 1u, THEME_ACCENT, 255u);
        }
    }
}

void draw_taskbar(void)
{
    draw_dock();
    draw_dock_icons();
}

void draw_menu(void)
{
    const enum msg_id labels[MENU_COUNT] = {
        MSG_HOME_FILES, MSG_HOME_TERMINAL, MSG_HOME_SETTINGS,
        MSG_HOME_ABOUT, MSG_HOME_ACTIVITY, MSG_HOME_CAMERA, MSG_HOME_LOGOUT,
        MSG_HOME_POWER
    };
    const enum ui_icon icons[MENU_COUNT] = {
        UI_ICON_FILES, UI_ICON_TERM, UI_ICON_SETTINGS,
        UI_ICON_ABOUT, UI_ICON_ACTIVITY, UI_ICON_CAMERA, UI_ICON_LOGOUT,
        UI_ICON_POWER
    };
    u32 mx;
    u32 my;
    u32 mw;
    u32 mh;
    u32 i;

    menu_geom(&mx, &my, &mw, &mh);
    draw_surface(mx, my, mw, mh, THEME_RAD_WIN, true);
    for (i = 0; i < MENU_COUNT; ++i) {
        u32 ry = my + MENU_INSET + i * MENU_ROW;
        u32 text_y = ry + (MENU_ROW > FONT_HEIGHT ? (MENU_ROW - FONT_HEIGHT) / 2u : 0);
        u32 icon_y = ry + (MENU_ROW > 24u ? (MENU_ROW - 24u) / 2u : 0);
        bool hot = (s_hover == HIT_MENU + i);
        if (hot) {
            draw_round_fill(mx + MENU_INSET, ry + 2u, mw - MENU_INSET * 2u,
                            MENU_ROW - 4u, THEME_RAD_BTN, THEME_HOVER, 210u);
        }
        if (i == MENU_COUNT - 2u)
            draw_round_fill(mx+16u, ry, mw-32u, 1u, 0u, THEME_BORDER, 130u);
        draw_icon(mx + 16, icon_y, 24, icons[i],
                  i == MENU_COUNT-1u ? THEME_DANGER : (hot ? THEME_ACCENT : THEME_FG));
        draw_text(mx + 50, text_y, i18n(labels[i]),
                  hot ? THEME_ACCENT : THEME_FG, 1);
    }
}

static void draw_ctx(void)
{
    const enum msg_id labels[CTX_COUNT] = {
        MSG_WP_DEFAULT, MSG_WP_ABSTRACT, MSG_HOME_SETTINGS,
        MSG_HOME_ABOUT, MSG_CTX_SHOW_ICONS
    };
    const enum ui_icon icons[CTX_COUNT] = {
        UI_ICON_WALLPAPER, UI_ICON_WALLPAPER, UI_ICON_SETTINGS,
        UI_ICON_ABOUT, UI_ICON_EYE
    };
    u32 mx;
    u32 my;
    u32 mw;
    u32 mh;
    u32 i;
    u32 rows_y;
    u32 desk_sel = wallpaper_desk_id();

    ctx_geom(&mx, &my, &mw, &mh);
    draw_surface(mx, my, mw, mh, THEME_RAD_WIN, true);
    draw_text(mx + 18u, my + MENU_INSET + 6u, i18n(MSG_CTX_TITLE),
              THEME_FG_DIM, 1);
    rows_y = my + MENU_INSET + CTX_HEADER;
    for (i = 0; i < CTX_COUNT; ++i) {
        u32 extra = (i >= 2u) ? CTX_SEP : 0;
        u32 ry = rows_y + extra + i * MENU_ROW;
        u32 text_y = ry + (MENU_ROW > FONT_HEIGHT ? (MENU_ROW - FONT_HEIGHT) / 2u : 0);
        u32 icon_y = ry + (MENU_ROW > 24u ? (MENU_ROW - 24u) / 2u : 0);
        bool hot = (s_hover == HIT_CTX + i);
        bool on = (i < 2u && desk_sel == i);
        const char *label;

        if (i == 2u) {
            fb_fill_rect(mx + 16u, ry - 4u, mw > 32u ? mw - 32u : mw, 1u,
                         THEME_BORDER.r, THEME_BORDER.g, THEME_BORDER.b);
        }
        if (hot) {
            draw_round_fill(mx + MENU_INSET, ry + 2u, mw - MENU_INSET * 2u,
                            MENU_ROW - 4u, (MENU_ROW - 4u) / 2u, THEME_HOVER, 210u);
        }
        if (i == 4u) {
            label = i18n(s_show_icons ? MSG_CTX_HIDE_ICONS : MSG_CTX_SHOW_ICONS);
        } else {
            label = i18n(labels[i]);
        }
        if (i < 2u) {
            draw_round_fill(mx + 18u, icon_y + 4u, 16u, 16u, 5u,
                            on ? THEME_ACCENT : THEME_BORDER, on ? 255u : 180u);
        } else {
            draw_icon(mx + 16u, icon_y, 24u, icons[i], THEME_FG);
        }
        draw_text(mx + 50u, text_y, label, (hot || on) ? THEME_ACCENT : THEME_FG, 1);
    }
}

void paint_desktop_base(void)
{
    draw_bg_atmosphere();
    draw_round_fill_hard(0, 0, fb_width(), STAT_H + 4u, 0, THEME_GLASS, 244);
    brand_wordmark(20, 6, (STAT_H - 8u) * BRAND_NAME_W / BRAND_NAME_H, STAT_H - 8u, 255);
    draw_desktop_icons();
    if (fb_width() > 600u) {
        u32 center = fb_width()/2u;
        draw_fit(center - 85u, 2u, 170u, STAT_H, s_date, THEME_FG, true);
        if (z_top() >= 0) {
            u32 left = 42u + (STAT_H - 8u) * BRAND_NAME_W / BRAND_NAME_H;
            if (left + 100u < center - 85u) {
                draw_round_fill(left - 12u, 10u, 1u, STAT_H - 16u, 0u, THEME_BORDER, 180u);
                draw_fit(left, 2u, center - 85u - left, STAT_H,
                         win_title(s_win[z_top()].kind), THEME_FG_DIM, false);
            }
        }
    }
    draw_status();
}

void desktop_redraw(void)
{
    fb_compose_begin();
    paint_desktop_base();
    paint_windows();
    draw_taskbar();
    if (s_menu) {
        draw_menu();
    }
    if (s_ctx) {
        draw_ctx();
    }
    if (s_spot) {
        fb_overlay(0, 0, 0, 110u);
        draw_spot();
    }
    notify_draw();
    if (s_lock) {
        u32 sw = fb_width();
        u32 sh = fb_height();
        u32 bx = sw > 420u ? (sw - 420u) / 2u : 16u;
        u32 by = sh > 220u ? (sh - 220u) / 2u : 40u;

        fb_overlay(0, 0, 0, 160u);
        draw_surface(bx, by, 420u, 200u, THEME_RAD_WIN, true);
        draw_text(bx + 24u, by + 24u, i18n(MSG_LOCK_TITLE), THEME_FG, 2);
        draw_field(bx + 24u, by + 88u, 370u, 40u, s_lock_pass, true, true);
        draw_fit(bx + 24u, by + 140u, 372u, 30u,
                  s_lock_bad ? i18n(MSG_LOGIN_BAD) : i18n(MSG_LOCK_HINT),
                  s_lock_bad ? THEME_DANGER : THEME_FG_DIM, false);
    }
    if (s_spot_need_xfade && s_spot_fade_from != NULL) {
        s_spot_need_xfade = false;
        ui_xfade_start(s_spot_fade_from, 160u);
        return;
    }
    ui_comp_mark_full();
    ui_comp_present();
}
