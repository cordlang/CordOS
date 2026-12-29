#include "../desktop/desktop_priv.h"

/* The guest VFS exposes a flat root. Sidebar entries filter that root. */
static const enum msg_id categories[] = {MSG_FILES_HOME, MSG_FILES_TEXT, MSG_FILES_IMAGES};

static u32 sidebar(const struct window *w)
{
    return w->w < 760 ? 138u : 210u;
}

static u32 capacity(const struct window *w)
{
    u32 reserved = TITLE_H + 16u + 3u*FILE_ROW;
    return w->h >= reserved + FILE_ROW ? (w->h - reserved)/FILE_ROW : 1;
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

static void document_icon(u32 x, u32 y, struct rgb ink, struct rgb paper)
{
    draw_round_fill(x,y,20,25,4,ink,255);
    draw_round_fill(x+2,y+2,16,21,2,paper,255);
    for (u32 i=0;i<3;++i)
        draw_round_fill(x+5,y+6+5*i,i==2 ? 6 : 10,2,1,ink,255);
}

static void file_row(struct window *w,u32 index,u32 left,u32 y,u32 width)
{
    u32 bytes = s_files.sizes[index];
    char size[14] = {0};
    u32 k = 12;
    size[k--] = 'B';
    size[k] = ' ';
    do { size[--k] = '0' + bytes % 10; bytes /= 10; } while (bytes);
    bool selected = w->file_sel == index;
    struct rgb paper = selected ? THEME_HOVER : THEME_GLASS;
    fb_fill_rect(left,y,width,FILE_ROW,THEME_GLASS.r,THEME_GLASS.g,THEME_GLASS.b);
    if (selected || s_hover == HIT_FILE+index)
        draw_round_fill(left,y+2,width,FILE_ROW-4,10,selected ? THEME_HOVER : THEME_BG1,255);
    document_icon(left+14,y+11,THEME_ACCENT,paper);
    draw_fit(left+49,y+11,width-165,25,s_files.names[index],THEME_FG,false);
    draw_fit(left+width-100,y+13,92,21,size+k,THEME_FG_DIM,false);
}

static void preview(struct window *w,u32 x,u32 y,u32 width)
{
    draw_round_fill(x,y,width,FILE_ROW-4,10,THEME_BG1,255);
    draw_icon(x+12,y+11,22,UI_ICON_EYE,THEME_FG_DIM);
    draw_fit(x+46,y+11,width-62,22,w->preview[0] ? w->preview : i18n(MSG_FILE_PREVIEW),
             THEME_FG_DIM,false);
}

/* Both normal arrow navigation and F10 use the same path. Only repaint
 * adjacent rows when scrolling and overlaid windows cannot invalidate it. */
bool explorer_step(struct window *w,u32 key)
{
    u32 ids[MAX_FILES], n=matches(w,ids), j=0;
    while (j<n && ids[j]!=w->file_sel) ++j;
    if (j==n || (key==KEY_UP && !j) || (key==KEY_DOWN && j+1>=n)) return false;
    u32 next = key==KEY_UP ? j-1 : j+1;
    u32 first = next<j ? next : j;
    u32 count = n < capacity(w) ? n : capacity(w);
    if (w->offset || first+1>=count || w->w<520 || w->h<360) return false;
    u32 x = w->x+sidebar(w)+12, width = w->w-sidebar(w)-24;
    u32 y = w->y+TITLE_H+8+2*FILE_ROW;
    files_preview(w,ids[next]);
    fb_compose_begin();
    for (u32 i=first;i<=first+1;++i) file_row(w,ids[i],x,y+i*FILE_ROW,width);
    preview(w,x,y+count*FILE_ROW+6,width);
    ui_comp_damage(x,y+first*FILE_ROW,width,(count+1-first)*FILE_ROW+6);
    ui_comp_present();
    return true;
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
        draw_fit(w->x + 46, py+12, side - 54, 23, i18n(categories[i]), w->category == i ? THEME_FG : THEME_FG_DIM, false);
    }
    draw_fit(left, y+10, width/2, 28, i18n(categories[w->category]), THEME_FG, false);
    draw_round_fill(left + width/2, y, width/2, FILE_ROW, 12, THEME_FIELD, 255);
    u32 lens = left + width/2 + 12;
    u32 cy = y + FILE_ROW/2 - 2;
    draw_round_fill(lens, cy-6, 12, 12, 6, THEME_FG_DIM, 255);
    draw_round_fill(lens+2, cy-4, 8, 8, 4, THEME_FIELD, 255);
    for (u32 t=0; t<5; ++t)
        draw_round_fill(lens+10+t, cy+4+t, 2, 2, 1, THEME_FG_DIM, 255);
    draw_fit(left + width/2 + 36, y+13, width/2 - 48, 22,
             w->query[0] ? w->query : i18n(MSG_FILES_SEARCH), THEME_FG_DIM, false);
    y += FILE_ROW;
    draw_fit(left+14, y+15, width/2, 20, i18n(MSG_FILES_NAME), THEME_FG_DIM, false);
    draw_fit(left+width-100, y+15, 88, 20, i18n(MSG_FILES_SIZE), THEME_FG_DIM, false);
    y += FILE_ROW;
    draw_round_fill(left, y-2, width, 1, 0, THEME_BORDER, 160);
    if (!n) draw_fit(left, y, width, FILE_ROW, i18n(MSG_SPOTLIGHT_NONE), THEME_FG_DIM, true);
    for (u32 j = w->offset; j < n && j-w->offset < capacity(w); ++j) {
        file_row(w,ids[j],left,y,width);
        y += FILE_ROW;
    }
    if (n && y+FILE_ROW+2u <= (u32)w->y+w->h)
        preview(w,left,y+6,width);
}
