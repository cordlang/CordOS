#include "screenshot.h"
#include "fb.h"
#include "heap.h"
#include "nosfs.h"
#include "serial.h"
#include "string.h"
#include "vfs.h"

static u8 *shot_ram;
static u32 shot_len;

void screenshot_init(void)
{
    shot_ram = NULL;
    shot_len = 0;
}

bool screenshot_in_ram(void)
{
    return shot_ram != NULL && shot_len > 0u;
}

u32 screenshot_ram_size(void)
{
    return shot_len;
}

static void put16(u8 *p, u16 v)
{
    p[0] = (u8)(v & 0xFFu);
    p[1] = (u8)(v >> 8);
}

static void put32(u8 *p, u32 v)
{
    p[0] = (u8)(v & 0xFFu);
    p[1] = (u8)((v >> 8) & 0xFFu);
    p[2] = (u8)((v >> 16) & 0xFFu);
    p[3] = (u8)((v >> 24) & 0xFFu);
}

int screenshot_capture(void)
{
    u32 sw = fb_width();
    u32 sh = fb_height();
    u32 rowb = (SCREENSHOT_W * 3u + 3u) & ~3u;
    u32 pix = rowb * SCREENSHOT_H;
    u32 total = 54u + pix;
    u8 *bmp;
    u32 y;
    u32 x;
    int fd;

    if (sw == 0u || sh == 0u) {
        return -1;
    }
    bmp = (u8 *)kmalloc(total);
    if (bmp == NULL) {
        serial_write("shot: no heap\n");
        return -1;
    }
    memset(bmp, 0, total);
    bmp[0] = 'B';
    bmp[1] = 'M';
    put32(bmp + 2, total);
    put32(bmp + 10, 54u);
    put32(bmp + 14, 40u);
    put32(bmp + 18, SCREENSHOT_W);
    put32(bmp + 22, SCREENSHOT_H);
    put16(bmp + 26, 1);
    put16(bmp + 28, 24);
    put32(bmp + 34, pix);

    for (y = 0; y < SCREENSHOT_H; ++y) {
        u32 src_y = (sh - 1u) - (y * sh / SCREENSHOT_H);
        u8 *dst = bmp + 54u + y * rowb;

        for (x = 0; x < SCREENSHOT_W; ++x) {
            u32 src_x = x * sw / SCREENSHOT_W;
            u8 r = 0;
            u8 g = 0;
            u8 b = 0;

            (void)fb_visible_pixel(src_x, src_y, &r, &g, &b);
            dst[x * 3u + 0u] = b;
            dst[x * 3u + 1u] = g;
            dst[x * 3u + 2u] = r;
        }
    }

    if (shot_ram != NULL) {
        kfree(shot_ram);
    }
    shot_ram = bmp;
    shot_len = total;

    if (nosfs_disk_ready()) {
        if (nosfs_disk_put(SCREENSHOT_NAME, bmp, total) == 0) {
            fd = vfs_open(SCREENSHOT_NAME);
            if (fd >= 0) {
                vfs_close(fd);
            }
            serial_write("shot: wrote " SCREENSHOT_NAME "\n");
            return 1;
        }
    }
    serial_write("shot: ram only\n");
    return 0;
}
