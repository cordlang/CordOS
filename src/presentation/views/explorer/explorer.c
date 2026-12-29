#include "../desktop/desktop_priv.h"

/* The guest VFS exposes a flat root. Sidebar entries filter that root. */
static const enum msg_id categories[] = {MSG_FILES_HOME, MSG_FILES_TEXT, MSG_FILES_IMAGES};

static u32 sidebar(const struct window *w)
{
    return w->w < 760 ? 138u : 210u;
}

static u32 capacity(const struct window *w)
{
    return (w->h - TITLE_H - 16u) / FILE_ROW - 3u;
}

static u32 matches(const struct window *w, u32 *ids)
{
    u32 n = 0;
    for (u32 i = 0; i < s_files.count; ++i) {
        const char *name = s_files.names[i];
        const char *ext = "";
        for (u32 j = 0; name[j]; ++j)
            if (name[j] == '.') ext = name + j;
        if (w->category == 1 && !spot_match(ext, "txt") && !spot_match(ext, "md")) continue;
        if (w->category == 2 && !spot_match(ext, "bmp") && !spot_match(ext, "ppm") &&
            !spot_match(ext, "png") && !spot_match(ext, "jpg")) continue;
        if (spot_match(name, w->query)) ids[n++] = i;
    }
    return n;
}

void explorer_filter(struct window *w, u32 category)
{
    w->category = category;
    w->query[0] = 0;
    w->offset = 0;
    files_preview(w, MAX_FILES);
}

void explorer_key(struct window *w, u32 key)
{
    u32 len = 0, ids[MAX_FILES];
    while (w->query[len]) ++len;
    if (key == KEY_UP || key == KEY_DOWN) {
        u32 n = matches(w, ids), j = 0;
        if (!n) return;
        while (j < n && ids[j] != w->file_sel) ++j;
        if (j == n) j = 0;
        else if (key == KEY_DOWN && j+1 < n) ++j;
        else if (key == KEY_UP && j) --j;
        if (j < w->offset) w->offset = j;
        if (j >= w->offset + capacity(w)) w->offset = j + 1 - capacity(w);
        files_preview(w, ids[j]);
        return;
    }
    if (key == '\b' && len) w->query[--len] = 0;
    else if (key >= 32 && key < 127 && len < sizeof(w->query)-1) {
        w->query[len] = (char)key;
        w->query[len+1] = 0;
    } else return;
    w->offset = 0;
    u32 count = matches(w, ids);
    files_preview(w, count ? ids[0] : MAX_FILES);
}

u32 explorer_hit(struct window *w, u32 x, u32 y)
{
    if (y < TITLE_H + 8u) return HIT_NONE;
    u32 row = (y - TITLE_H - 8u) / FILE_ROW;
    if (x < sidebar(w)) return row < 3 ? HIT_CATEGORY + row : HIT_NONE;
    u32 ids[MAX_FILES], n = matches(w, ids);
    if (row < 2 || row - 2 >= capacity(w)) return HIT_NONE;
    u32 index = row - 2 + w->offset;
    return index < n ? HIT_FILE + ids[index] : HIT_NONE;
}

void explorer_draw(struct window *w)
{
    u32 side = sidebar(w), left = w->x + side + 12, width = w->w - side - 24;
    u32 y = w->y + TITLE_H + 8u;
    u32 ids[MAX_FILES], n = matches(w, ids);
    const enum ui_icon section[] = {UI_ICON_FILES, UI_ICON_TERM, UI_ICON_WALLPAPER};
    draw_round_fill(w->x + 6, w->y + TITLE_H + 5, side - 6, w->h - TITLE_H - 12, 14,
                    THEME_BG1, 255);
    for (u32 i = 0; i < 3; ++i) {
        u32 py = y + i * FILE_ROW;
        if (w->category == i)
            draw_round_fill(w->x + 10, py + 1, side - 14, FILE_ROW - 2, 10, THEME_ACCENT, 38);
        draw_icon(w->x + 18, py + (FILE_ROW-20u)/2u, 20u, section[i],
                  w->category == i ? THEME_ACCENT : THEME_FG_DIM);
        draw_fit(w->x + 46, py, side - 54, FILE_ROW, i18n(categories[i]), w->category == i ? THEME_FG : THEME_FG_DIM, false);
    }
    draw_fit(left, y, width/2, FILE_ROW, i18n(categories[w->category]), THEME_FG, false);
    draw_round_fill(left + width/2, y, width/2, FILE_ROW, 12, THEME_FIELD, 255);
    u32 lens = left + width/2 + 12;
    u32 cy = y + FILE_ROW/2 - 2;
    draw_round_fill(lens, cy-6, 12, 12, 6, THEME_FG_DIM, 255);
    draw_round_fill(lens+2, cy-4, 8, 8, 4, THEME_FIELD, 255);
    for (u32 t=0; t<5; ++t)
        draw_round_fill(lens+10+t, cy+4+t, 2, 2, 1, THEME_FG_DIM, 255);
    draw_fit(left + width/2 + 36, y, width/2 - 48, FILE_ROW,
             w->query[0] ? w->query : i18n(MSG_FILES_SEARCH), THEME_FG_DIM, false);
    y += FILE_ROW;
    draw_fit(left+8, y, width/2, FILE_ROW, i18n(MSG_FILES_NAME), THEME_FG_DIM, false);
    draw_fit(left+width-122, y, 120, FILE_ROW, i18n(MSG_FILES_SIZE), THEME_FG_DIM, false);
    y += FILE_ROW;
    draw_round_fill(left, y-2, width, 1, 0, THEME_BORDER, 160);
    if (!n) draw_fit(left, y, width, FILE_ROW, i18n(MSG_SPOTLIGHT_NONE), THEME_FG_DIM, true);
    for (u32 j = w->offset; j < n && j-w->offset < capacity(w); ++j) {
        u32 i = ids[j], bytes = s_files.sizes[i];
        char size[14] = {0};
        u32 k = 12;
        size[k--] = 'B';
        size[k] = ' ';
        do { size[--k] = '0' + bytes % 10; bytes /= 10; } while (bytes);
        if (w->file_sel == i || s_hover == HIT_FILE+i)
            draw_round_fill(left, y, width, FILE_ROW-2, 10, THEME_ACCENT, w->file_sel == i ? 46 : 21);
        if (w->file_sel == i)
            draw_round_fill(left+2, y+7, 3, FILE_ROW-16, 1, THEME_ACCENT, 255);
        draw_icon(left+8, y+6, 24, section[w->category], THEME_ACCENT);
        draw_fit(left+42, y, width-170, FILE_ROW, s_files.names[i], THEME_FG, false);
        draw_fit(left+width-122, y, 120, FILE_ROW, size+k, THEME_FG_DIM, false);
        y += FILE_ROW;
    }
    draw_text_clip(left, w->y + w->h - FILE_ROW, left + width,
                   w->preview[0] ? w->preview : i18n(MSG_FILE_PREVIEW), THEME_FG_DIM, 1);
}
