#include "audio.h"
#include "io.h"
#include "pci.h"
#include "serial.h"
#include "string.h"
#include "time.h"

#define PCI_CLASS_MEDIA   0x04u
#define PCI_SUB_AUDIO     0x01u
#define PCI_SUB_HDA       0x03u

#define AC97_RESET        0x00u
#define AC97_MASTER       0x02u
#define AC97_PCM          0x18u
#define NABM_PO_BDBAR     0x10u
#define NABM_PO_LVI       0x15u
#define NABM_PO_CR        0x1Bu
#define NABM_GLOB_CNT     0x2Cu
#define NABM_GLOB_STA     0x30u
#define PO_CR_RPBM        0x01u
#define PO_CR_RR          0x02u

static bool s_ac97;
static bool s_hda;
static u16 s_nam;
static u16 s_nabm;
static u32 s_vol = 70u;
static bool s_mute;

static u8 pcm_page[4096] __attribute__((aligned(4096)));
static u32 bdl[4] __attribute__((aligned(16)));

static void wait_ms(u32 ms)
{
    u32 start = time_uptime_ms();

    while ((time_uptime_ms() - start) < ms) {
        __asm__ volatile("pause");
    }
}

static void speaker_tone(u32 hz, u32 ms)
{
    u32 div;
    u8 mix;

    if (hz < 20u) {
        hz = 20u;
    }
    div = 1193182u / hz;
    outb(0x43, 0xB6);
    outb(0x42, (u8)(div & 0xFFu));
    outb(0x42, (u8)((div >> 8) & 0xFFu));
    mix = inb(0x61);
    outb(0x61, mix | 0x03u);
    wait_ms(ms);
    outb(0x61, mix & (u8)~0x03u);
}

static void ac97_mixer(void)
{
    u16 att;
    u16 master;

    if (!s_ac97) {
        return;
    }
    if (s_mute || s_vol == 0u) {
        outw(s_nam + AC97_MASTER, 0x8000);
        return;
    }
    att = (u16)(((100u - s_vol) * 31u) / 100u);
    master = (u16)((att << 8) | att);
    outw(s_nam + AC97_MASTER, master);
    outw(s_nam + AC97_PCM, 0x0808);
    {
        u16 ext = inw(s_nam + 0x2Au);

        if ((ext & 1u) != 0u) {
            outw(s_nam + 0x2Cu, (u16)(inw(s_nam + 0x2Cu) | 1u));
            outw(s_nam + 0x2Eu, 48000);
        }
    }
}

static bool ac97_probe(void)
{
    struct pci_device dev;
    u32 bar0;
    u32 bar1;
    u32 sta;
    u32 t;

    if (!pci_find_class(PCI_CLASS_MEDIA, PCI_SUB_AUDIO, PCI_PROG_ANY, &dev)) {
        return false;
    }
    bar0 = pci_read_bar(&dev, 0);
    bar1 = pci_read_bar(&dev, 1);
    if ((bar0 & 1u) == 0u || (bar1 & 1u) == 0u) {
        serial_write("audio: AC97 BARs are not I/O\n");
        return false;
    }
    s_nam = (u16)(bar0 & ~3u);
    s_nabm = (u16)(bar1 & ~3u);
    pci_enable_io_busmaster(&dev);

    outw(s_nam + AC97_RESET, 1);
    wait_ms(10u);
    outl(s_nabm + NABM_GLOB_CNT, 0x02u);
    wait_ms(20u);
    outl(s_nabm + NABM_GLOB_CNT, 0);
    for (t = 0; t < 50u; ++t) {
        sta = inl(s_nabm + NABM_GLOB_STA);
        if ((sta & 0x100u) != 0u) {
            break;
        }
        wait_ms(2u);
    }
    ac97_mixer();
    serial_write("audio: AC97 nam=");
    serial_print_hex(s_nam);
    serial_write(" nabm=");
    serial_print_hex(s_nabm);
    serial_putc('\n');
    return true;
}

void audio_init(void)
{
    struct pci_device hda;

    s_ac97 = ac97_probe();
    s_hda = pci_find_class(PCI_CLASS_MEDIA, PCI_SUB_HDA, PCI_PROG_ANY, &hda);
    if (s_hda && !s_ac97) {
        serial_write("audio: HDA present (verbs TBD; playback AC97/PC speaker)\n");
    }
    if (!s_ac97 && !s_hda) {
        serial_write("audio: no codec; PC speaker fallback\n");
    }
}

bool audio_present(void)
{
    return s_ac97;
}

void audio_set_volume(u32 pct)
{
    if (pct > 100u) {
        pct = 100u;
    }
    s_vol = pct;
    ac97_mixer();
}

u32 audio_volume(void)
{
    return s_vol;
}

void audio_set_mute(bool mute)
{
    s_mute = mute;
    ac97_mixer();
}

bool audio_muted(void)
{
    return s_mute;
}

static void fill_tone(void)
{
    u32 i;
    i16 *s = (i16 *)pcm_page;
    u32 amp = s_mute ? 0u : (s_vol * 80u);

    memset(pcm_page, 0, sizeof(pcm_page));
    for (i = 0; i < 1024u; ++i) {
        i16 v = (i16)(((i / 54u) & 1u) ? (i32)amp : -(i32)amp);
        s[i * 2u] = v;
        s[i * 2u + 1u] = v;
    }
}

void audio_beep(void)
{
    u32 phys;

    if (s_ac97 && !s_mute && s_vol > 0u) {
        fill_tone();
        phys = (u32)(u64)pcm_page;
        bdl[0] = phys;
        bdl[1] = 2048u | 0x80000000u;
        bdl[2] = phys;
        bdl[3] = 2048u | 0x80000000u;
        outb(s_nabm + NABM_PO_CR, PO_CR_RR);
        wait_ms(2u);
        outb(s_nabm + NABM_PO_CR, 0);
        outl(s_nabm + NABM_PO_BDBAR, (u32)(u64)bdl);
        outb(s_nabm + NABM_PO_LVI, 1);
        outb(s_nabm + NABM_PO_CR, PO_CR_RPBM);
        wait_ms(80u);
        outb(s_nabm + NABM_PO_CR, 0);
    }
    if (!s_mute && s_vol > 0u) {
        speaker_tone(880u, 90u);
    }
}
