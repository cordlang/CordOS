#include "camera.h"
#include "heap.h"
#include "nosfs.h"
#include "serial.h"
#include "string.h"
#include "time.h"
#include "usb.h"

static u8 rgb_os[CAMERA_W * CAMERA_H * 3u];
static bool s_have;
static bool s_live;
static u8 s_addr;
static u8 s_ep;
static u16 s_maxpkt;
static u8 s_alt;
static u8 s_iface;
static u8 pkt[1024];
static u8 acc[65536];
static u32 acc_n;
static u8 last_fid = 0xFFu;

static void yuy2_to_rgb(const u8 *src, u32 pixels)
{
    u32 i;
    u32 n = CAMERA_W * CAMERA_H;

    if (pixels > n) {
        pixels = n;
    }
    for (i = 0; i < pixels; ++i) {
        u32 luma = src[i * 2u];
        u32 u = src[(i / 2u) * 4u + 1u];
        u32 v = src[(i / 2u) * 4u + 3u];
        i32 cy = (i32)luma - 16;
        i32 d = (i32)u - 128;
        i32 e = (i32)v - 128;
        i32 r = (298 * cy + 409 * e + 128) >> 8;
        i32 g = (298 * cy - 100 * d - 208 * e + 128) >> 8;
        i32 b = (298 * cy + 516 * d + 128) >> 8;

        if (r < 0) {
            r = 0;
        }
        if (g < 0) {
            g = 0;
        }
        if (b < 0) {
            b = 0;
        }
        if (r > 255) {
            r = 255;
        }
        if (g > 255) {
            g = 255;
        }
        if (b > 255) {
            b = 255;
        }
        rgb_os[i * 3u] = (u8)r;
        rgb_os[i * 3u + 1u] = (u8)g;
        rgb_os[i * 3u + 2u] = (u8)b;
    }
}

/* ---- DC-only baseline JPEG so MJPEG webcams show a real (blocky) frame. */

struct huff {
    u16 n;
    u8 len[256];
    u8 sym[256];
    u16 code[256];
};

struct bits {
    const u8 *p;
    const u8 *end;
    u32 buf;
    u32 n;
};

static int bit_get(struct bits *b)
{
    u8 c;

    if (b->n == 0u) {
        if (b->p >= b->end) {
            return -1;
        }
        c = *b->p++;
        if (c == 0xFFu) {
            if (b->p >= b->end) {
                return -1;
            }
            if (*b->p == 0x00u) {
                b->p++;
            } else {
                return -1;
            }
        }
        b->buf = c;
        b->n = 8u;
    }
    b->n--;
    return (int)((b->buf >> b->n) & 1u);
}

static int bit_recv(struct bits *b, u32 k)
{
    u32 v = 0;
    u32 i;
    int bit;

    for (i = 0; i < k; ++i) {
        bit = bit_get(b);
        if (bit < 0) {
            return -1;
        }
        v = (v << 1) | (u32)bit;
    }
    return (int)v;
}

static i32 extend_dc(u32 bits, u32 n)
{
    u32 vt;

    if (n == 0u) {
        return 0;
    }
    vt = 1u << (n - 1u);
    if (bits < vt) {
        return (i32)bits - (i32)((1u << n) - 1u);
    }
    return (i32)bits;
}

static int huff_dec(struct bits *b, const struct huff *h)
{
    u16 code = 0;
    u32 len;
    u32 i;

    for (len = 1u; len <= 16u; ++len) {
        int bit = bit_get(b);

        if (bit < 0) {
            return -1;
        }
        code = (u16)((code << 1) | (u16)bit);
        for (i = 0; i < h->n; ++i) {
            if (h->len[i] == (u8)len && h->code[i] == code) {
                return (int)h->sym[i];
            }
        }
    }
    return -1;
}

static void huff_build(struct huff *h, const u8 *counts, const u8 *vals)
{
    u32 i;
    u32 k = 0;
    u16 code = 0;

    h->n = 0;
    for (i = 0; i < 16u; ++i) {
        u8 n = counts[i];
        u8 j;

        for (j = 0; j < n && h->n < 256u; ++j) {
            h->len[h->n] = (u8)(i + 1u);
            h->sym[h->n] = vals[k++];
            h->code[h->n] = code;
            h->n++;
            code++;
        }
        code = (u16)(code << 1);
    }
}

static const u8 *skip_marker(const u8 *p, const u8 *end)
{
    u16 len;

    if (p + 2 > end) {
        return end;
    }
    len = ((u16)p[0] << 8) | p[1];
    if (len < 2u) {
        return end;
    }
    p += len;
    return p > end ? end : p;
}

static int mjpeg_to_rgb(const u8 *src, u32 n)
{
    const u8 *p = src;
    const u8 *end = src + n;
    struct huff dc[2];
    struct huff ac[2];
    u32 width = 0;
    u32 height = 0;
    u32 ncomp = 0;
    u8 hs[3];
    u8 vs[3];
    u8 tq[3];
    u8 td[3];
    u32 i;
    static u8 gray[80 * 60];
    u32 bw;
    u32 bh;
    u32 mx;
    u32 my;
    i32 pred[3];
    struct bits b;
    u32 max_h = 1;
    u32 max_v = 1;
    u32 got_dc = 0;

    memset(dc, 0, sizeof(dc));
    memset(ac, 0, sizeof(ac));
    memset(hs, 0, sizeof(hs));
    memset(vs, 0, sizeof(vs));
    memset(tq, 0, sizeof(tq));
    memset(td, 0, sizeof(td));

    if (n < 4u || src[0] != 0xFFu || src[1] != 0xD8u) {
        return -1;
    }
    p = src + 2;
    while (p + 4 <= end) {
        u8 m;

        if (*p != 0xFFu) {
            p++;
            continue;
        }
        while (p < end && *p == 0xFFu) {
            p++;
        }
        if (p >= end) {
            return -1;
        }
        m = *p++;
        if (m == 0xD9u) {
            return -1;
        }
        if (m == 0xDAu) {
            u16 slen;
            u32 nc;
            u32 c;

            if (p + 2 > end) {
                return -1;
            }
            slen = ((u16)p[0] << 8) | p[1];
            if (slen < 6u || p + slen > end) {
                return -1;
            }
            nc = p[2];
            if (nc == 0u || nc > 3u) {
                return -1;
            }
            for (c = 0; c < nc; ++c) {
                u8 id = p[3 + c * 2u];
                u8 tab = p[4 + c * 2u];
                u32 idx = id >= 1u ? (u32)(id - 1u) : 0u;

                if (idx > 2u) {
                    idx = 2u;
                }
                td[idx] = (u8)(tab >> 4);
            }
            p += slen;
            break;
        }
        if (m == 0xC0u) {
            u16 slen;
            u32 c;

            if (p + 8 > end) {
                return -1;
            }
            slen = ((u16)p[0] << 8) | p[1];
            height = ((u32)p[3] << 8) | p[4];
            width = ((u32)p[5] << 8) | p[6];
            ncomp = p[7];
            if (ncomp == 0u || ncomp > 3u || width == 0u || height == 0u ||
                width > 1280u || height > 1024u) {
                return -1;
            }
            if (p + slen > end) {
                return -1;
            }
            for (c = 0; c < ncomp; ++c) {
                u8 samp = p[9 + c * 3u];

                hs[c] = (u8)(samp >> 4);
                vs[c] = (u8)(samp & 0x0Fu);
                tq[c] = p[10 + c * 3u];
                if (hs[c] > max_h) {
                    max_h = hs[c];
                }
                if (vs[c] > max_v) {
                    max_v = vs[c];
                }
                if (hs[c] == 0u) {
                    hs[c] = 1;
                }
                if (vs[c] == 0u) {
                    vs[c] = 1;
                }
            }
            p = skip_marker(p, end);
            continue;
        }
        if (m == 0xC4u) {
            const u8 *q;
            u16 slen;
            const u8 *qe;

            if (p + 2 > end) {
                return -1;
            }
            slen = ((u16)p[0] << 8) | p[1];
            q = p + 2;
            qe = p + slen;
            if (qe > end) {
                return -1;
            }
            while (q + 17 <= qe) {
                u8 info = q[0];
                u8 cls = (u8)(info >> 4);
                u8 id = (u8)(info & 0x0Fu);
                u32 nsym = 0;
                u32 t;
                struct huff *dst;

                q++;
                for (t = 0; t < 16u; ++t) {
                    nsym += q[t];
                }
                if (q + 16u + nsym > qe || nsym > 256u) {
                    break;
                }
                if (id > 1u) {
                    id = 1;
                }
                dst = (cls == 0u) ? &dc[id] : &ac[id];
                huff_build(dst, q, q + 16);
                q += 16u + nsym;
            }
            p += slen;
            continue;
        }
        if (m == 0xD8u) {
            continue;
        }
        p = skip_marker(p, end);
    }
    if (width == 0u || dc[0].n == 0u) {
        return -1;
    }

    bw = (width + 7u) / 8u;
    bh = (height + 7u) / 8u;
    if (bw > 80u) {
        bw = 80u;
    }
    if (bh > 60u) {
        bh = 60u;
    }
    memset(gray, 128, sizeof(gray));
    b.p = p;
    b.end = end;
    b.buf = 0;
    b.n = 0;
    pred[0] = pred[1] = pred[2] = 0;

    for (my = 0; my < bh; my += max_v) {
        for (mx = 0; mx < bw; mx += max_h) {
            u32 c;

            for (c = 0; c < ncomp; ++c) {
                u32 by;
                u32 bx;
                u32 h = hs[c] != 0u ? hs[c] : 1u;
                u32 v = vs[c] != 0u ? vs[c] : 1u;
                u32 tid = td[c] > 1u ? 1u : td[c];

                (void)tq[c];
                for (by = 0; by < v; ++by) {
                    for (bx = 0; bx < h; ++bx) {
                        int cat;
                        int bitsv;
                        i32 dcval;
                        int acs;
                        u32 k;

                        cat = huff_dec(&b, &dc[tid]);
                        if (cat < 0 || cat > 11) {
                            goto done;
                        }
                        bitsv = bit_recv(&b, (u32)cat);
                        if (bitsv < 0) {
                            goto done;
                        }
                        dcval = pred[c] + extend_dc((u32)bitsv, (u32)cat);
                        pred[c] = dcval;
                        if (c == 0u) {
                            i32 yv = (dcval / 8) + 128;
                            u32 gx = mx + bx;
                            u32 gy = my + by;
                            u8 pix;

                            if (yv < 0) {
                                yv = 0;
                            }
                            if (yv > 255) {
                                yv = 255;
                            }
                            pix = (u8)yv;
                            if (gx < 80u && gy < 60u) {
                                gray[gy * 80u + gx] = pix;
                                got_dc++;
                            }
                        }
                        if (ac[tid].n == 0u) {
                            continue;
                        }
                        for (k = 1; k < 64u; ) {
                            acs = huff_dec(&b, &ac[tid]);
                            if (acs < 0) {
                                goto done;
                            }
                            if (acs == 0) {
                                break;
                            }
                            if (acs == 0xF0) {
                                k += 16u;
                                continue;
                            }
                            k += (u32)((acs >> 4) + 1);
                            if ((acs & 0x0F) > 0) {
                                if (bit_recv(&b, (u32)(acs & 0x0F)) < 0) {
                                    goto done;
                                }
                            }
                        }
                    }
                }
            }
        }
    }
done:
    for (i = 0; i < CAMERA_H; ++i) {
        u32 sy = i * bh / CAMERA_H;
        u32 x;

        if (sy >= 60u) {
            sy = 59u;
        }
        for (x = 0; x < CAMERA_W; ++x) {
            u32 sx = x * bw / CAMERA_W;
            u8 g;

            if (sx >= 80u) {
                sx = 79u;
            }
            g = gray[sy * 80u + sx];
            rgb_os[(i * CAMERA_W + x) * 3u] = g;
            rgb_os[(i * CAMERA_W + x) * 3u + 1u] = g;
            rgb_os[(i * CAMERA_W + x) * 3u + 2u] = g;
        }
    }
    return got_dc > 0u ? 0 : -1;
}

static void finish_frame(void)
{
    u32 need = CAMERA_W * CAMERA_H * 2u;

    if (acc_n >= 2u && acc[0] == 0xFFu && acc[1] == 0xD8u) {
        if (mjpeg_to_rgb(acc, acc_n) == 0) {
            s_live = true;
        }
    } else if (acc_n >= need) {
        yuy2_to_rgb(acc, CAMERA_W * CAMERA_H);
        s_live = true;
    }
    acc_n = 0;
}

static int vs_ctrl(u8 req, u16 sel, void *data, u16 len)
{
    u8 rt = (req & 0x80u) ? 0xA1u : 0x21u;

    return usb_ctrl(s_addr, rt, req, sel, s_iface, data, len);
}

static void negotiate(void)
{
    u8 p[34];
    u32 t;

    memset(p, 0, sizeof(p));
    if (vs_ctrl(0x81u, 0x0100u, p, 26u) != 0) {
        memset(p, 0, sizeof(p));
        (void)vs_ctrl(0x87u, 0x0100u, p, 26u);
    }
    if (p[2] == 0u) {
        p[2] = 1;
    }
    if (p[3] == 0u) {
        p[3] = 1;
    }
    (void)vs_ctrl(0x01u, 0x0100u, p, 26u);
    (void)vs_ctrl(0x81u, 0x0100u, p, 26u);
    (void)vs_ctrl(0x01u, 0x0200u, p, 26u);
    if (usb_ctrl(s_addr, 0x01u, 11u, s_alt, s_iface, NULL, 0) != 0) {
        serial_write("camera: SET_INTERFACE fail\n");
    }
    t = time_uptime_ms();
    while ((time_uptime_ms() - t) < 20u) {
        __asm__ volatile("pause");
    }
}

static void bind(const struct usb_device *dev)
{
    s_addr = dev->addr;
    s_ep = dev->ep_iso_in;
    s_maxpkt = dev->iso_maxpkt != 0u ? dev->iso_maxpkt : 512u;
    s_iface = dev->vs_iface;
    s_alt = dev->vs_alt != 0u ? dev->vs_alt : 1u;
    if (s_maxpkt > 1024u) {
        s_maxpkt = 1024u;
    }
    if (s_ep != 0u) {
        negotiate();
        serial_write("camera: UVC iface=");
        serial_print_u32(s_iface);
        serial_write(" alt=");
        serial_print_u32(s_alt);
        serial_write(" ep=");
        serial_print_u32(s_ep);
        serial_putc('\n');
        s_have = true;
        s_live = false;
        acc_n = 0;
        last_fid = 0xFFu;
    }
}

void camera_reset(void)
{
    s_have = false;
    s_live = false;
    acc_n = 0;
    last_fid = 0xFFu;
}

void camera_init(void)
{
    memset(rgb_os, 24, sizeof(rgb_os));
    camera_reset();
    camera_poll();
}

static void eat_packet(int got)
{
    u8 hlen;
    u8 fid;
    u32 pay;

    if (got < 2) {
        return;
    }
    hlen = pkt[0];
    if (hlen < 2u || (u32)hlen >= (u32)got) {
        return;
    }
    fid = (u8)(pkt[1] & 1u);
    if (last_fid != 0xFFu && fid != last_fid) {
        finish_frame();
    }
    last_fid = fid;
    pay = (u32)got - hlen;
    if (acc_n + pay > sizeof(acc)) {
        pay = sizeof(acc) - acc_n;
    }
    if (pay > 0u) {
        memcpy(acc + acc_n, pkt + hlen, pay);
        acc_n += pay;
    }
    if ((pkt[1] & 2u) != 0u) {
        finish_frame();
        last_fid = 0xFFu;
    }
}

void camera_poll(void)
{
    u32 i;
    u32 n = usb_device_count();
    const struct usb_device *dev;
    int got;
    u32 k;

    if (!s_have) {
        for (i = 0; i < n; ++i) {
            dev = usb_device_get(i);
            if (dev != NULL && dev->iface_class == USB_CLASS_VIDEO &&
                dev->ep_iso_in != 0u) {
                bind(dev);
                break;
            }
        }
    }
    if (!s_have || s_ep == 0u) {
        return;
    }
    for (k = 0; k < 8u; ++k) {
        got = usb_isoc_in(s_addr, s_ep, s_maxpkt, pkt, s_maxpkt);
        if (got < 2) {
            break;
        }
        eat_packet(got);
    }
}

bool camera_present(void)
{
    return s_have;
}

bool camera_live(void)
{
    return s_live;
}

const u8 *camera_rgb(void)
{
    return rgb_os;
}

int camera_save_bmp(void)
{
    u32 rowb = (CAMERA_W * 3u + 3u) & ~3u;
    u32 pix = rowb * CAMERA_H;
    u32 total = 54u + pix;
    u8 *bmp;
    u32 y;
    u32 x;
    int rc;

    if (!s_live) {
        return -1;
    }
    bmp = (u8 *)kmalloc(total);
    if (bmp == NULL) {
        return -1;
    }
    memset(bmp, 0, total);
    bmp[0] = 'B';
    bmp[1] = 'M';
    bmp[2] = (u8)(total & 0xFFu);
    bmp[3] = (u8)((total >> 8) & 0xFFu);
    bmp[4] = (u8)((total >> 16) & 0xFFu);
    bmp[5] = (u8)((total >> 24) & 0xFFu);
    bmp[10] = 54;
    bmp[14] = 40;
    bmp[18] = (u8)CAMERA_W;
    bmp[22] = (u8)CAMERA_H;
    bmp[26] = 1;
    bmp[28] = 24;
    for (y = 0; y < CAMERA_H; ++y) {
        const u8 *src = rgb_os + (CAMERA_H - 1u - y) * CAMERA_W * 3u;
        u8 *dst = bmp + 54u + y * rowb;

        for (x = 0; x < CAMERA_W; ++x) {
            dst[x * 3u] = src[x * 3u + 2u];
            dst[x * 3u + 1u] = src[x * 3u + 1u];
            dst[x * 3u + 2u] = src[x * 3u];
        }
    }
    rc = nosfs_disk_ready() ? nosfs_disk_put("camera.bmp", bmp, total) : -1;
    kfree(bmp);
    return rc;
}
