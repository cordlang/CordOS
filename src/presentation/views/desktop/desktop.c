#include "desktop_priv.h"
#include "serial.h"

struct window s_win[MAX_WIN];
u32 s_z[MAX_WIN];
u32 s_zcount;
bool s_menu;
bool s_spot;
bool s_ctx;
i32 s_ctx_x;
i32 s_ctx_y;
bool s_show_icons;
i32 s_drag;
i32 s_dx;
i32 s_dy;
u32 s_hover;
bool s_logout;
bool s_lock;
char s_lock_pass[32];
u32 s_lock_len;
bool s_lock_bad;
i32 s_file_drag;
char s_clock[8];
char s_date[12];
u32 s_last_min = 0xFFFFFFFFu;
u8 s_last_day = 0xFFu;
u8 s_last_month = 0xFFu;
u16 s_last_year = 0xFFFFu;
u32 s_widget_last_hover = HIT_NONE;
bool s_widget_repaint_base;
u32 s_last_click_hit = HIT_NONE;
u32 s_last_click_ms;
char s_spot_q[SPOT_QMAX];
u32 s_spot_len;
struct spot_item s_spot_hits[SPOT_MAX];
u32 s_spot_n;
u32 s_spot_sel;
u8 *s_spot_fade_from;
bool s_spot_need_xfade;
struct file_acc s_files;
bool s_cursor_valid;
i32 s_cursor_x;
i32 s_cursor_y;

void desktop_run(void)
{
    u32 i;
    bool dirty = true;
    i32 last_x = -1;
    i32 last_y = -1;
    u8 *from = NULL;

    for (i = 0; i < MAX_WIN; ++i) {
        s_win[i].used = false;
    }
    s_zcount = 0;
    s_menu = false;
    s_spot = false;
    s_spot_q[0] = '\0';
    s_spot_len = 0;
    s_spot_n = 0;
    s_spot_sel = 0;
    s_spot_need_xfade = false;
    s_ctx = false;
    s_ctx_x = 0;
    s_ctx_y = 0;
    s_show_icons = false;
    s_drag = -1;
    s_hover = HIT_NONE;
    s_logout = false;
    s_lock = false;
    s_lock_len = 0;
    s_lock_pass[0] = '\0';
    s_lock_bad = false;
    s_file_drag = -1;
    s_last_min = 0xFFFFFFFFu;
    s_last_day = 0xFFu;
    s_last_month = 0xFFu;
    s_last_year = 0xFFFFu;
    s_widget_last_hover = HIT_NONE;
    s_widget_repaint_base = false;
    s_cursor_valid = false;
    cursor_hide();
    if (fb_compose_ready()) {
        from = fb_transition_layer();
        if (from != NULL) {
            fb_copy_front(from);
        }
    }
    u32 frames_left = 0, rows_left = 0;
    files_reload();
    clock_refresh();
    mouse_set_bounds(fb_width(), fb_height());

    while (keyboard_has_char()) {
        (void)keyboard_get_codepoint();
    }
    while (mouse_has_event()) {
        (void)mouse_get_event();
    }

    fb_compose_begin();
    paint_desktop_base();
    paint_windows();
    draw_taskbar();
    if (from != NULL) {
        ui_xfade_start(from, DESK_XFADE_MS);
        s_spot_fade_from = from;
    }
    desktop_cursor_update(true);
    ui_comp_mark_full();
    ui_comp_present();
    serial_write("desktop: ready\n");
    dirty = false;
    last_x = mouse_x();
    last_y = mouse_y();

    for (;;) {
        if (s_logout) {
            return;
        }

        if (usb_msc_poll()) {
            static bool usb_was;

            files_reload();
            camera_reset();
            if (usb_msc_present() && !usb_was) {
                notify_show(i18n(MSG_TOAST_USB), 2400u);
            }
            usb_was = usb_msc_present();
            dirty = true;
        }
        {
            u32 wi;
            bool cam_open = false;
            static u32 last_cam;
            static u32 last_disc;
            u32 now = time_uptime_ms();

            for (wi = 0; wi < MAX_WIN; ++wi) {
                if (s_win[wi].used && s_win[wi].kind == WIN_CAMERA) {
                    cam_open = true;
                    break;
                }
            }
            if (!camera_present()) {
                if ((now - last_disc) > 400u) {
                    last_disc = now;
                    camera_poll();
                    if (camera_present()) {
                        dirty = true;
                    }
                }
            } else if (cam_open && (now - last_cam) > 80u) {
                last_cam = now;
                camera_poll();
                dirty = true;
            }
        }
        if (notify_changed()) {
            dirty = true;
        }

        if ((s_lock || s_spot || ui_xfade_busy()) && frames_left) {
            frames_left = 0;
            serial_write("bench: cancelled\n");
        }
        if (s_lock) {
            if (keyboard_has_char()) {
                handle_key(keyboard_get_codepoint());
                dirty = true;
            }
            if (dirty) {
                desktop_redraw();
                dirty = false;
            }
            if (!dirty) {
                __asm__ volatile("hlt");
            }
            continue;
        }

        i32 top = z_top();
        struct window *files = top >= 0 ? &s_win[top] : NULL;
        bool partial = files && files->kind == WIN_FILES && !files->closing &&
                       files->open_t == 255 && !dirty && !frames_left && !s_spot &&
                       !s_ctx && !s_menu && !ui_xfade_busy() && !notify_visible() &&
                       !ui_comp_is_full() && fb_compose_ready() && s_drag < 0;
        if (rows_left && (!partial || keyboard_has_char() || mouse_has_event())) {
            serial_write("rows: cancelled\n");
            rows_left = 0;
        }
        if (rows_left) {
            if (!explorer_step(files, rows_left%2 ? KEY_UP : KEY_DOWN)) {
                serial_write("rows: cancelled\n");
                rows_left = 0;
            } else if (!--rows_left) serial_write("rows: 60 presented\n");
            continue;
        }
        if (keyboard_has_char()) {
            u32 key = keyboard_get_codepoint();
            if (partial && key == KEY_ROWS) {
                rows_left = 60;
                serial_write(ui_light ? "rows: light begin\n" : "rows: dark begin\n");
                continue;
            }
            if (partial && (key == KEY_DOWN || key == KEY_UP) && explorer_step(files,key))
                continue;
            if (key == KEY_BENCH && !frames_left && !ui_xfade_busy() && !s_spot) {
                frames_left = 60;
                serial_write(ui_light ? "bench: light begin\n" : "bench: dark begin\n");
            } else if (key != KEY_BENCH && key != KEY_ROWS) {
                handle_key(key);
            }
            dirty = true;
        } else if (mouse_has_event()) {
            struct mouse_event ev = mouse_get_event();
            u32 hit = hit_test(ev.x, ev.y);

            if (ev.kind == MOUSE_EV_MOVE) {
                if (s_drag >= 0 && s_win[s_drag].used) {
                    i32 ox = s_win[s_drag].x;
                    i32 oy = s_win[s_drag].y;
                    s_win[s_drag].x = ev.x - s_dx;
                    s_win[s_drag].y = ev.y - s_dy;
                    s_win[s_drag].rest_y = s_win[s_drag].y;
                    clamp_win(&s_win[s_drag]);
                    s_win[s_drag].rest_y = s_win[s_drag].y;
                    if (ox != s_win[s_drag].x || oy != s_win[s_drag].y) {
                        desktop_drag((u32)s_drag, ox, oy);
                    }
                    last_x = mouse_x();
                    last_y = mouse_y();
                } else if (hit != s_hover) {
                    bool was = desk_chrome_hit(s_hover);
                    bool now = desk_chrome_hit(hit);

                    s_hover = hit;
                    if (s_spot && hit >= HIT_SPOT_ROW &&
                        hit < HIT_SPOT_ROW + SPOT_MAX) {
                        s_spot_sel = hit - HIT_SPOT_ROW;
                        dirty = true;
                    } else if (!was || !now || s_spot) {
                        dirty = true;
                    }
                }
            } else if (ev.kind == MOUSE_EV_DOWN && ev.button == MOUSE_LEFT) {
                s_hover = hit;
                if (!desk_chrome_hit(hit)) {
                    handle_click(hit, is_double_click(hit));
                    dirty = true;
                }
            } else if (ev.kind == MOUSE_EV_DOWN && ev.button == MOUSE_RIGHT) {
                handle_right_click(hit);
                dirty = true;
            } else if (ev.kind == MOUSE_EV_UP && ev.button == MOUSE_LEFT) {
                if (s_file_drag >= 0) {
                    handle_drop();
                    dirty = true;
                }
                s_drag = -1;
                s_file_drag = -1;
            }
        } else if (clock_changed()) {
            dirty = true;
        }

        if (sysmon_poll()) {
            u32 wi;

            for (wi = 0; wi < MAX_WIN; ++wi) {
                if (s_win[wi].used && s_win[wi].kind == WIN_ACTIVITY) {
                    dirty = true;
                    break;
                }
            }
        }

        if (!dirty && (mouse_x() != last_x || mouse_y() != last_y)) {
            u32 live = hit_test(mouse_x(), mouse_y());

            if (live != s_hover) {
                bool was = desk_chrome_hit(s_hover);
                bool now = desk_chrome_hit(live);

                s_hover = live;
                if (s_spot && live >= HIT_SPOT_ROW &&
                    live < HIT_SPOT_ROW + SPOT_MAX) {
                    s_spot_sel = live - HIT_SPOT_ROW;
                    dirty = true;
                } else if (!was || !now || s_spot) {
                    dirty = true;
                }
            }
        }

        if (term_consume_dirty()) {
            dirty = true;
        }

        if (frames_left) dirty = true;
        if (dirty) {
            if (!ui_xfade_busy()) {
                desktop_redraw();
                if (frames_left && !ui_xfade_busy() && --frames_left == 0)
                    serial_write("bench: 60 presented\n");
                ui_invalidate();
            }
            dirty = false;
        }
        {
            u32 now = time_uptime_ms();
            static u32 last_tick;
            u32 dt = 16u;

            if (last_tick != 0u && now >= last_tick) {
                dt = now - last_tick;
                if (dt < 8u) {
                    dt = 8u;
                } else if (dt > 40u) {
                    dt = 40u;
                }
            }
            last_tick = now;
            ui_tick(dt);
            if (desktop_motion_tick(dt)) {
                dirty = true;
            }
            if (ui_xfade_busy()) {
                (void)ui_xfade_tick(dt);
            }
        }
        /* Widgets only handle dock/menu hits; avoid a second full present. */
        if (desktop_widgets()) {
            dirty = true;
        }
        last_x = mouse_x();
        last_y = mouse_y();
        if (!frames_left && !dirty && !ui_busy() && !ui_xfade_busy() && !mouse_has_event()) {
            sysmon_idle_begin();
            __asm__ volatile("hlt");
            sysmon_idle_end();
        }
    }
}
