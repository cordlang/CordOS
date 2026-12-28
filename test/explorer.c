#include "../src/presentation/views/desktop/desktop_priv.h"

#define CHECK(expr) do { if (!(expr)) return __LINE__; } while (0)
struct file_acc s_files = {
    .names = {"hello.txt", "image.PNG", "motd", "more.TXT"},
    .count = 4
};

u32 ui_px(u32 design) { return design; }
void files_preview(struct window *w, u32 index) { w->file_sel = index; }

int main(void)
{
    struct window w = {.w = 600, .h = 372};
    u32 y = TITLE_H + 8u + 2u * FILE_ROW;
    CHECK(explorer_hit(&w, 10, y) == HIT_CATEGORY + 2);
    CHECK(explorer_hit(&w, 240, y) == HIT_FILE);
    explorer_filter(&w, 1);
    CHECK(explorer_hit(&w, 240, y + FILE_ROW) == HIT_FILE + 3);
    explorer_filter(&w, 2);
    CHECK(explorer_hit(&w, 240, y) == HIT_FILE + 1);
    explorer_key(&w, 'Z');
    CHECK(explorer_hit(&w, 240, y) == HIT_NONE);
    explorer_key(&w, '\b');
    CHECK(w.file_sel == 1);
    for (u32 j = 0; j < 100; ++j) explorer_key(&w, 'x');
    CHECK(w.query[31] == 'x' && !w.query[32]);
    explorer_filter(&w, 0);
    s_files.count = MAX_FILES;
    for (u32 j = 0; j < MAX_FILES + 1; ++j) explorer_key(&w, KEY_DOWN);
    CHECK(w.file_sel == MAX_FILES - 1 && w.offset > 0);
    CHECK(explorer_hit(&w, 240, y) == HIT_FILE + w.offset);
    for (u32 j = 0; j < MAX_FILES + 1; ++j) explorer_key(&w, KEY_UP);
    CHECK(w.file_sel == 0 && w.offset == 0);
    return 0;
}
