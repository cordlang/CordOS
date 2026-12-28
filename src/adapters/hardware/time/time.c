#include "time.h"
#include "isr.h"
#include "pit.h"

#ifdef __x86_64__
#include "sched.h"
#endif

volatile u32 ticks_os = 0;
volatile u32 hz_os = 1000;

static u64 tsc_per_us;

static void timer_irq(struct interrupt_frame *frame)
{
    (void)frame;
    ++ticks_os;
#ifdef __x86_64__
    /* PIC EOI already ran in irq_handler. May switch to another task. */
    scheduler_on_tick();
#endif
}

void time_init(u32 frequency_hz)
{
    hz_os = frequency_hz;
    ticks_os = 0;
    pit_init(frequency_hz);
    irq_install_handler(0, timer_irq);
}

u32 time_ticks(void)
{
    return ticks_os;
}

/* The freestanding i386 linker has no libgcc 64-bit division helper. */
static u64 timer_div(u64 n, u64 d)
{
#ifdef __x86_64__
    return n / d;
#else
    u64 q = 0;
    u64 bit = 1;
    while (d <= (n >> 1)) {
        d <<= 1;
        bit <<= 1;
    }
    while (bit) {
        if (n >= d) {
            n -= d;
            q |= bit;
        }
        bit >>= 1;
        d >>= 1;
    }
    return q;
#endif
}

u32 time_uptime_ms(void)
{
    u32 hz = hz_os;
    if (hz == 0) {
        return 0;
    }
    return (u32)timer_div((u64)ticks_os * 1000u, hz);
}

u64 time_tsc(void)
{
    u32 lo;
    u32 hi;

    __asm__ volatile("rdtsc" : "=a"(lo), "=d"(hi));
    return ((u64)hi << 32) | lo;
}

void time_tsc_calibrate(void)
{
    u32 start;
    u32 dt;
    u64 a;
    u64 b;
    u64 us;

    u32 hz = hz_os;
    if (hz == 0) {
        return;
    }
    start = ticks_os;
    while (ticks_os == start) {
        __asm__ volatile("pause");
    }
    a = time_tsc();
    start = ticks_os;
    while ((ticks_os - start) < 10u) {
        __asm__ volatile("pause");
    }
    b = time_tsc();
    dt = ticks_os - start;
    if (b <= a || dt == 0u) {
        return;
    }
    us = timer_div((u64)dt * 1000000ull, hz);
    if (us == 0u) {
        return;
    }
    tsc_per_us = timer_div(b - a, us);
}

u32 time_us_since(u64 tsc0)
{
    u64 now;
    u64 delta;

    if (tsc_per_us == 0u) {
        return time_uptime_ms() * 1000u;
    }
    now = time_tsc();
    if (now < tsc0) {
        return 0;
    }
    delta = now - tsc0;
    delta = timer_div(delta, tsc_per_us);
    if (delta > 0xFFFFFFFFull) {
        return 0xFFFFFFFFu;
    }
    return (u32)delta;
}
