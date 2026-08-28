#include "usb_msc.h"
#include "serial.h"
#include "string.h"
#include "time.h"
#include "usb.h"

#define MSC_FILES 8u

struct msc_file {
    char name[13];
    u32 size;
    u32 cluster;
};

static bool s_ok;
static u8 s_addr;
static u8 s_ep_in;
static u8 s_ep_out;
static u32 s_tag = 1;
static u32 s_lba0;
static u32 s_sec_size = 512u;
static u8 s_sec[512];
static u8 s_spc = 1;
static u32 s_fat_sec;
static u32 s_fat_sz;
static u32 s_root_sec;
static u32 s_root_ents;
static u32 s_data_sec;
static u32 s_root_clus;
static bool s_fat32;
static struct msc_file s_files[MSC_FILES];
static u32 s_nfiles;
static u32 s_last_count = 0xFFFFFFFFu;

static u32 fat_next(u32 clus);

static int name_eq(const char *a, const char *b)
{
    while (*a != '\0' && *a == *b) {
        ++a;
        ++b;
    }
    return *a == *b;
}

static void copy_name13(char *dst, const char *src)
{
    u32 i = 0;

    while (src[i] != '\0' && i + 1u < 13u) {
        dst[i] = src[i];
        ++i;
    }
    dst[i] = '\0';
}

static int bot(bool in, u32 data_len, const u8 *cdb, u8 cdblen, void *data)
{
    u8 cbw[31];
    u8 csw[13];
    int n;

    memset(cbw, 0, sizeof(cbw));
    cbw[0] = 0x55;
    cbw[1] = 0x53;
    cbw[2] = 0x42;
    cbw[3] = 0x43;
    cbw[4] = (u8)(s_tag & 0xFFu);
    cbw[5] = (u8)((s_tag >> 8) & 0xFFu);
    cbw[6] = (u8)((s_tag >> 16) & 0xFFu);
    cbw[7] = (u8)((s_tag >> 24) & 0xFFu);
    s_tag++;
    cbw[8] = (u8)(data_len & 0xFFu);
    cbw[9] = (u8)((data_len >> 8) & 0xFFu);
    cbw[10] = (u8)((data_len >> 16) & 0xFFu);
    cbw[11] = (u8)((data_len >> 24) & 0xFFu);
    cbw[12] = in ? 0x80u : 0u;
    cbw[14] = cdblen;
    memcpy(cbw + 15, cdb, cdblen);

    if (usb_bulk(s_addr, s_ep_out, false, cbw, 31) < 0) {
        return -1;
    }
    if (data_len > 0u && data != NULL) {
        n = usb_bulk(s_addr, in ? s_ep_in : s_ep_out, in, data, (u16)data_len);
        if (n < 0) {
            return -1;
        }
    }
    n = usb_bulk(s_addr, s_ep_in, true, csw, 13);
    if (n < 13) {
        return -1;
    }
    if (csw[12] != 0u) {
        return -1;
    }
    return 0;
}

static int read_lba(u32 lba, void *buf)
{
    u8 cdb[16];

    memset(cdb, 0, sizeof(cdb));
    cdb[0] = 0x28;
    cdb[2] = (u8)((lba >> 24) & 0xFFu);
    cdb[3] = (u8)((lba >> 16) & 0xFFu);
    cdb[4] = (u8)((lba >> 8) & 0xFFu);
    cdb[5] = (u8)(lba & 0xFFu);
    cdb[8] = 1;
    return bot(true, 512u, cdb, 10u, buf);
}

static u32 le16(const u8 *p)
{
    return (u32)p[0] | ((u32)p[1] << 8);
}

static u32 le32(const u8 *p)
{
    return (u32)p[0] | ((u32)p[1] << 8) | ((u32)p[2] << 16) | ((u32)p[3] << 24);
}

static void fat_name(const u8 *dir, char *out)
{
    u32 i;
    u32 o = 0;
    char c;

    for (i = 0; i < 8u; ++i) {
        c = (char)dir[i];
        if (c == ' ') {
            break;
        }
        if (c >= 'A' && c <= 'Z') {
            c = (char)(c + 32);
        }
        out[o++] = c;
    }
    if (dir[8] != ' ') {
        out[o++] = '.';
        for (i = 8; i < 11u; ++i) {
            c = (char)dir[i];
            if (c == ' ') {
                break;
            }
            if (c >= 'A' && c <= 'Z') {
                c = (char)(c + 32);
            }
            out[o++] = c;
        }
    }
    out[o] = '\0';
}

static u32 clus_to_sec(u32 clus)
{
    if (clus < 2u) {
        return s_data_sec;
    }
    return s_data_sec + (clus - 2u) * s_spc;
}

static int scan_dir_sector(void)
{
    u32 e;
    u8 attr;
    char nm[13];

    for (e = 0; e < 16u && s_nfiles < MSC_FILES; ++e) {
        const u8 *d = s_sec + e * 32u;

        if (d[0] == 0u) {
            return 1;
        }
        if (d[0] == 0xE5u) {
            continue;
        }
        attr = d[11];
        if ((attr & 0x0Fu) == 0x0Fu || (attr & 0x18u) != 0u) {
            continue;
        }
        fat_name(d, nm);
        if (nm[0] == '\0') {
            continue;
        }
        copy_name13(s_files[s_nfiles].name, nm);
        s_files[s_nfiles].size = le32(d + 28);
        s_files[s_nfiles].cluster = le16(d + 26);
        if (s_fat32) {
            s_files[s_nfiles].cluster |= le16(d + 20) << 16;
        }
        ++s_nfiles;
    }
    return 0;
}

static int load_dir(void)
{
    s_nfiles = 0;
    if (s_fat32) {
        u32 clus = s_root_clus;
        u32 guard = 0;

        while (clus >= 2u && clus < 0x0FFFFFF8u && guard < 8u &&
               s_nfiles < MSC_FILES) {
            u32 b;
            u32 sec = clus_to_sec(clus);

            for (b = 0; b < s_spc && s_nfiles < MSC_FILES; ++b) {
                if (read_lba(s_lba0 + sec + b, s_sec) != 0) {
                    return -1;
                }
                if (scan_dir_sector() == 1) {
                    return 0;
                }
            }
            clus = fat_next(clus);
            ++guard;
        }
        return 0;
    }
    {
        u32 nsec = ((s_root_ents * 32u) + 511u) / 512u;
        u32 i;

        if (nsec == 0u) {
            nsec = 1u;
        }
        if (nsec > 8u) {
            nsec = 8u;
        }
        for (i = 0; i < nsec && s_nfiles < MSC_FILES; ++i) {
            if (read_lba(s_lba0 + s_root_sec + i, s_sec) != 0) {
                return -1;
            }
            if (scan_dir_sector() == 1) {
                break;
            }
        }
    }
    return 0;
}

static int mount_fat(u32 lba)
{
    u32 reserved;
    u32 nfats;
    u32 fatsz;
    u32 tot16;
    u32 tot32;

    if (read_lba(lba, s_sec) != 0) {
        return -1;
    }
    if (le16(s_sec + 11) != 512u) {
        return -1;
    }
    s_spc = s_sec[13] != 0u ? s_sec[13] : 1u;
    reserved = le16(s_sec + 14);
    nfats = s_sec[16] != 0u ? s_sec[16] : 2u;
    s_root_ents = le16(s_sec + 17);
    tot16 = le16(s_sec + 19);
    fatsz = le16(s_sec + 22);
    tot32 = le32(s_sec + 32);
    if (fatsz == 0u) {
        fatsz = le32(s_sec + 36);
        s_fat32 = true;
        s_root_clus = le32(s_sec + 44);
    } else {
        s_fat32 = false;
        s_root_clus = 0;
    }
    (void)tot16;
    (void)tot32;
    s_lba0 = lba;
    s_fat_sec = reserved;
    s_fat_sz = fatsz;
    s_root_sec = reserved + nfats * fatsz;
    if (s_fat32) {
        s_data_sec = s_root_sec;
        s_root_sec = clus_to_sec(s_root_clus);
    } else {
        s_data_sec = s_root_sec + ((s_root_ents * 32u) + 511u) / 512u;
    }
    return load_dir();
}

static int wait_ready(void)
{
    u8 cdb[16];
    u8 sense[18];
    u32 t;
    u32 start;

    for (t = 0; t < 8u; ++t) {
        memset(cdb, 0, sizeof(cdb));
        if (bot(false, 0, cdb, 6u, NULL) == 0) {
            return 0;
        }
        memset(cdb, 0, sizeof(cdb));
        cdb[0] = 0x03;
        cdb[4] = 18;
        (void)bot(true, 18u, cdb, 6u, sense);
        start = time_uptime_ms();
        while ((time_uptime_ms() - start) < 20u) {
            __asm__ volatile("pause");
        }
    }
    return -1;
}

static int mount_dev(const struct usb_device *dev)
{
    u8 cdb[16];
    u8 cap[8];
    u8 lun = 0;
    u32 lba;

    s_addr = dev->addr;
    s_ep_in = dev->ep_in;
    s_ep_out = dev->ep_out;
    if (s_ep_in == 0u || s_ep_out == 0u) {
        return -1;
    }
    (void)usb_ctrl(s_addr, 0xA1u, 0xFEu, 0, 0, &lun, 1);
    memset(cdb, 0, sizeof(cdb));
    cdb[0] = 0x12;
    cdb[4] = 36;
    if (bot(true, 36u, cdb, 6u, s_sec) != 0) {
        serial_write("msc: INQUIRY fail\n");
        return -1;
    }
    if (wait_ready() != 0) {
        serial_write("msc: TUR skip\n");
    }
    memset(cdb, 0, sizeof(cdb));
    cdb[0] = 0x25;
    if (bot(true, 8u, cdb, 10u, cap) != 0) {
        serial_write("msc: CAPACITY fail\n");
        return -1;
    }
    s_sec_size = ((u32)cap[4] << 24) | ((u32)cap[5] << 16) | ((u32)cap[6] << 8) |
                 cap[7];
    if (s_sec_size != 512u) {
        serial_write("msc: sector not 512\n");
        return -1;
    }
    if (read_lba(0, s_sec) != 0) {
        return -1;
    }
    if (s_sec[510] == 0x55u && s_sec[511] == 0xAAu && s_sec[0] != 0xEBu &&
        s_sec[0] != 0xE9u) {
        lba = le32(s_sec + 0x1C6u);
        if (lba == 0u) {
            lba = 2048u;
        }
    } else {
        lba = 0;
    }
    if (mount_fat(lba) != 0) {
        serial_write("msc: FAT mount fail\n");
        return -1;
    }
    serial_write("msc: files=");
    serial_print_u32(s_nfiles);
    serial_putc('\n');
    return 0;
}

void usb_msc_init(void)
{
    (void)usb_msc_poll();
}

bool usb_msc_poll(void)
{
    u32 n;
    u32 i;
    const struct usb_device *dev;
    bool changed;
    bool was = s_ok;

    changed = usb_ehci_poll();
    n = usb_device_count();
    if (!changed && n == s_last_count) {
        return false;
    }
    s_last_count = n;
    s_ok = false;
    s_nfiles = 0;
    for (i = 0; i < n; ++i) {
        dev = usb_device_get(i);
        if (dev == NULL) {
            continue;
        }
        if (dev->iface_class == USB_CLASS_MSC ||
            (dev->ep_in != 0u && dev->ep_out != 0u &&
             (dev->iface_class == 0u || dev->iface_class == USB_CLASS_MSC))) {
            if (dev->iface_class != 0u && dev->iface_class != USB_CLASS_MSC) {
                continue;
            }
            if (mount_dev(dev) == 0) {
                s_ok = true;
                return true;
            }
        }
    }
    return was || changed;
}

bool usb_msc_present(void)
{
    return s_ok;
}

int usb_msc_lookup(const char *name, u32 *out_size)
{
    u32 i;

    if (!s_ok || name == NULL) {
        return -1;
    }
    for (i = 0; i < s_nfiles; ++i) {
        if (name_eq(name, s_files[i].name)) {
            if (out_size != NULL) {
                *out_size = s_files[i].size;
            }
            return 0;
        }
    }
    return -1;
}

int usb_msc_list(void (*cb)(const char *name, u32 size, void *arg), void *arg)
{
    u32 i;

    if (!s_ok || cb == NULL) {
        return 0;
    }
    for (i = 0; i < s_nfiles; ++i) {
        cb(s_files[i].name, s_files[i].size, arg);
    }
    return (int)s_nfiles;
}

static u32 fat_next(u32 clus)
{
    u32 sec;
    u32 off;
    u32 val;

    if (s_fat32) {
        sec = s_lba0 + s_fat_sec + (clus * 4u) / 512u;
        off = (clus * 4u) % 512u;
        if (read_lba(sec, s_sec) != 0) {
            return 0x0FFFFFFFu;
        }
        val = le32(s_sec + off) & 0x0FFFFFFFu;
        if (val >= 0x0FFFFFF8u) {
            return 0x0FFFFFFFu;
        }
        return val;
    }
    sec = s_lba0 + s_fat_sec + (clus * 2u) / 512u;
    off = (clus * 2u) % 512u;
    if (read_lba(sec, s_sec) != 0) {
        return 0xFFFFu;
    }
    val = le16(s_sec + off);
    if (val >= 0xFFF8u) {
        return 0xFFFFu;
    }
    return val;
}

int usb_msc_read(const char *name, u32 off, void *buf, u32 len)
{
    u32 i;
    u32 clus;
    u32 skip;
    u32 pos = 0;
    u8 *dst = (u8 *)buf;
    u32 clus_bytes;

    if (!s_ok || name == NULL || buf == NULL) {
        return -1;
    }
    for (i = 0; i < s_nfiles; ++i) {
        if (name_eq(name, s_files[i].name)) {
            break;
        }
    }
    if (i >= s_nfiles) {
        return -1;
    }
    if (off >= s_files[i].size) {
        return 0;
    }
    if (off + len > s_files[i].size) {
        len = s_files[i].size - off;
    }
    clus = s_files[i].cluster;
    clus_bytes = s_spc * 512u;
    skip = off / clus_bytes;
    while (skip > 0u && clus >= 2u) {
        clus = fat_next(clus);
        --skip;
    }
    off = off % clus_bytes;
    while (pos < len && clus >= 2u) {
        u32 s = clus_to_sec(clus);
        u32 b;

        for (b = 0; b < s_spc && pos < len; ++b) {
            u32 chunk;
            u32 in_sec = 0;

            if (read_lba(s_lba0 + s + b, s_sec) != 0) {
                return (int)pos;
            }
            if (off > 0u) {
                if (off >= 512u) {
                    off -= 512u;
                    continue;
                }
                in_sec = off;
                off = 0;
            }
            chunk = 512u - in_sec;
            if (chunk > len - pos) {
                chunk = len - pos;
            }
            memcpy(dst + pos, s_sec + in_sec, chunk);
            pos += chunk;
        }
        clus = fat_next(clus);
    }
    return (int)pos;
}
