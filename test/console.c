#include "console.h"
#include "task.h"

static u32 yields;

/* Model a delayed second keystroke and a window closed while waiting. */
void task_yield(void)
{
    if (++yields == 1) console_feed(0, "lx\bp\nls\n", 8);
    else console_unbind_win(0);
}

int main(void)
{
    char line[32];
    console_init();
    if (console_bind(17, 0)) return 1;
    console_feed(0, "he", 2);
    if (console_read(17, line, sizeof(line)) != 5) return 2;
    if (line[0] != 'h' || line[1] != 'e' || line[2] != 'l' ||
        line[3] != 'p' || line[4] != '\n') return 3;
    if (console_read(17, line, sizeof(line)) != 3 || line[0] != 'l') return 4;
    if (console_read(17, line, sizeof(line)) != -1) return 5;
    return 0;
}
