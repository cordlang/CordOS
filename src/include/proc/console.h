#ifndef CORDOS_CONSOLE_H
#define CORDOS_CONSOLE_H

#include "types.h"

/* Host a ring-3 terminal: bind a pid to a desktop window index.
 * write(1) → host push; read(0) ← host feed (line-buffered ring). */

void console_init(void);
int console_bind(u32 pid, u32 win_id);
void console_unbind_pid(u32 pid);
void console_unbind_win(u32 win_id);
int console_bound_pid(u32 pid);
u32 console_win_for_pid(u32 pid);

/* Desktop → process stdin. */
void console_feed(u32 win_id, const char *data, u32 len);
void console_feed_char(u32 win_id, char c);

/* Process → desktop scrollback (callback set by desktop). */
typedef void (*console_out_fn)(u32 win_id, const char *data, u32 len);
void console_set_out(console_out_fn fn);

/* Syscall helpers: return bytes or -1. Blocking read yields. */
i64 console_write(u32 pid, const char *buf, u64 len);
i64 console_read(u32 pid, char *buf, u64 len);

#endif
