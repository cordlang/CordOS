/*
 * Dock Terminal — ring-3 REPL (Fase 15).
 * Built as out/user_term.elf and embedded like user_hello.
 */

#include "libnos/syscall.h"

static void write_str(const char *s)
{
    const char *p = s;
    unsigned long n = 0;

    if (s == 0) {
        return;
    }
    while (p[n] != '\0') {
        n++;
    }
    (void)nos_write(1, s, n);
}

static int streq(const char *a, const char *b)
{
    if (a == 0 || b == 0) {
        return 0;
    }
    while (*a != '\0' && *a == *b) {
        a++;
        b++;
    }
    return *a == *b;
}

static int starts(const char *s, const char *p)
{
    while (*p != '\0') {
        if (*s != *p) {
            return 0;
        }
        s++;
        p++;
    }
    return 1;
}

static void trim_nl(char *s, unsigned long n)
{
    while (n > 0 && (s[n - 1] == '\n' || s[n - 1] == '\r')) {
        s[--n] = '\0';
    }
}

static void cmd_help(void)
{
    write_str("help clear echo ls cat ticks mem pid exit\n");
}

static void cmd_ls(void)
{
    /* VFS root listing via open/read of a known path is limited;
     * print a short note — full ls needs readdir (later). */
    write_str("(ls: use Files app; open/read works for files)\n");
}

static void cmd_cat(const char *path)
{
    char buf[128];
    long fd;
    long n;

    while (*path == ' ') {
        path++;
    }
    if (*path == '\0') {
        write_str("usage: cat <file>\n");
        return;
    }
    fd = nos_open(path);
    if (fd < 0) {
        write_str("cat: not found\n");
        return;
    }
    for (;;) {
        n = nos_read(fd, buf, sizeof(buf));
        if (n <= 0) {
            break;
        }
        (void)nos_write(1, buf, (unsigned long)n);
    }
    (void)nos_close(fd);
    write_str("\n");
}

static void dispatch(char *line)
{
    while (*line == ' ') {
        line++;
    }
    if (*line == '\0') {
        return;
    }
    if (streq(line, "help")) {
        cmd_help();
    } else if (streq(line, "clear")) {
        write_str("\x0c");
    } else if (streq(line, "exit")) {
        nos_exit(0);
    } else if (streq(line, "ls")) {
        cmd_ls();
    } else if (starts(line, "echo ")) {
        write_str(line + 5);
        write_str("\n");
    } else if (starts(line, "cat ")) {
        cmd_cat(line + 4);
    } else if (streq(line, "ticks") || streq(line, "mem")) {
        write_str("(kernel-only; F1 shell has ticks/mem)\n");
    } else if (streq(line, "pid")) {
        char buf[24];
        long p = nos_getpid();
        unsigned long i = 0;
        long v = p;

        buf[0] = 'p';
        buf[1] = 'i';
        buf[2] = 'd';
        buf[3] = '=';
        i = 4;
        if (v == 0) {
            buf[i++] = '0';
        } else {
            char tmp[16];
            unsigned long t = 0;
            while (v > 0 && t < sizeof(tmp)) {
                tmp[t++] = (char)('0' + (v % 10));
                v /= 10;
            }
            while (t > 0) {
                buf[i++] = tmp[--t];
            }
        }
        buf[i++] = '\n';
        (void)nos_write(1, buf, i);
    } else {
        write_str("unknown; try help\n");
    }
}

void _start(void)
{
    char line[96];
    long n;

    write_str("CordOS term (ring 3)\n");
    cmd_help();
    for (;;) {
        write_str("> ");
        n = nos_read(0, line, sizeof(line) - 1u);
        if (n < 0) {
            nos_yield();
            continue;
        }
        if (n == 0) {
            nos_yield();
            continue;
        }
        line[n] = '\0';
        trim_nl(line, (unsigned long)n);
        dispatch(line);
    }
}
