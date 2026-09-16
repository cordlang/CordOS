#include "console.h"
#include "sched.h"
#include "serial.h"
#include "string.h"
#include "task.h"

#define CON_IN_CAP 512u
#define CON_MAX    4u

struct con_slot {
    u32 pid;
    u32 win_id;
    u8 used;
    char in_ring[CON_IN_CAP];
    u32 in_head;
    u32 in_tail;
};

static struct con_slot s_con[CON_MAX];
static console_out_fn s_out;

void console_init(void)
{
    u32 i;

    s_out = NULL;
    for (i = 0; i < CON_MAX; i++) {
        s_con[i].used = 0;
        s_con[i].pid = 0;
        s_con[i].win_id = 0xFFFFFFFFu;
        s_con[i].in_head = 0;
        s_con[i].in_tail = 0;
    }
}

void console_set_out(console_out_fn fn)
{
    s_out = fn;
}

static struct con_slot *con_by_pid(u32 pid)
{
    u32 i;

    for (i = 0; i < CON_MAX; i++) {
        if (s_con[i].used && s_con[i].pid == pid) {
            return &s_con[i];
        }
    }
    return NULL;
}

static struct con_slot *con_by_win(u32 win_id)
{
    u32 i;

    for (i = 0; i < CON_MAX; i++) {
        if (s_con[i].used && s_con[i].win_id == win_id) {
            return &s_con[i];
        }
    }
    return NULL;
}

int console_bind(u32 pid, u32 win_id)
{
    u32 i;
    struct con_slot *free_slot = NULL;

    if (pid == 0) {
        return -1;
    }
    for (i = 0; i < CON_MAX; i++) {
        if (s_con[i].used &&
            (s_con[i].pid == pid || s_con[i].win_id == win_id)) {
            s_con[i].pid = pid;
            s_con[i].win_id = win_id;
            s_con[i].in_head = 0;
            s_con[i].in_tail = 0;
            return 0;
        }
        if (!s_con[i].used && free_slot == NULL) {
            free_slot = &s_con[i];
        }
    }
    if (free_slot == NULL) {
        return -1;
    }
    free_slot->used = 1;
    free_slot->pid = pid;
    free_slot->win_id = win_id;
    free_slot->in_head = 0;
    free_slot->in_tail = 0;
    return 0;
}

void console_unbind_pid(u32 pid)
{
    struct con_slot *c = con_by_pid(pid);

    if (c != NULL) {
        c->used = 0;
        c->pid = 0;
        c->win_id = 0xFFFFFFFFu;
    }
}

void console_unbind_win(u32 win_id)
{
    struct con_slot *c = con_by_win(win_id);

    if (c != NULL) {
        c->used = 0;
        c->pid = 0;
        c->win_id = 0xFFFFFFFFu;
    }
}

int console_bound_pid(u32 pid)
{
    return con_by_pid(pid) != NULL;
}

u32 console_win_for_pid(u32 pid)
{
    struct con_slot *c = con_by_pid(pid);

    return c != NULL ? c->win_id : 0xFFFFFFFFu;
}

void console_feed(u32 win_id, const char *data, u32 len)
{
    struct con_slot *c = con_by_win(win_id);
    u32 i;

    if (c == NULL || data == NULL) {
        return;
    }
    for (i = 0; i < len; i++) {
        u32 next = (c->in_head + 1u) % CON_IN_CAP;

        if (next == c->in_tail) {
            c->in_tail = (c->in_tail + 1u) % CON_IN_CAP;
        }
        c->in_ring[c->in_head] = data[i];
        c->in_head = next;
    }
}

void console_feed_char(u32 win_id, char ch)
{
    console_feed(win_id, &ch, 1u);
}

i64 console_write(u32 pid, const char *buf, u64 len)
{
    struct con_slot *c = con_by_pid(pid);

    if (c == NULL || buf == NULL) {
        return -1;
    }
    if (s_out != NULL && len > 0) {
        s_out(c->win_id, buf, (u32)(len > 0xFFFFu ? 0xFFFFu : len));
    }
    serial_write_n(buf, (size_t)len);
    return (i64)len;
}

i64 console_read(u32 pid, char *buf, u64 len)
{
    struct con_slot *c = con_by_pid(pid);
    u64 got = 0;

    if (c == NULL || buf == NULL || len == 0) {
        return -1;
    }

    while (got < len) {
        if (c->in_head == c->in_tail) {
            if (got > 0) {
                break;
            }
            /* Wait for desktop to feed keys; yield so UI keeps running. */
            task_yield();
            continue;
        }
        buf[got++] = c->in_ring[c->in_tail];
        c->in_tail = (c->in_tail + 1u) % CON_IN_CAP;
        if (buf[got - 1u] == '\b' || buf[got - 1u] == 127) {
            if (got >= 2u) {
                got -= 2u;
            } else {
                got = 0;
            }
            continue;
        }
        /* Line-buffered: stop after newline so REPL can parse. */
        if (buf[got - 1u] == '\n') {
            break;
        }
    }
    return (i64)got;
}
