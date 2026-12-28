#include "heap.h"
#include "spinlock.h"
#include "pmm.h"
#include "serial.h"
#include "panic.h"
#include "time.h"
#include "surface.h"

#define CHECK(x) do { if (!(x)) return __LINE__; } while (0)

/* Single-threaded host stand-ins for physical pages, UART and IRQ locks. */
static _Alignas(4096) u8 arena[256 * 4096];
static u32 pages;
u64 pmm_alloc_contiguous(u32 count)
{
    if (count > 256 - pages) return 0;
    u64 addr = (u64)&arena[pages * 4096];
    pages += count;
    return addr;
}
void pmm_free_contiguous(u64 p, u32 n) { (void)p; pages -= n; }
void spinlock_init(spinlock_t *l) { l->locked = 0; }
void spin_lock(spinlock_t *l) { if (l->locked++) __builtin_trap(); }
void spin_unlock(spinlock_t *l) { if (--l->locked) __builtin_trap(); }
void serial_write(const char *s) { (void)s; }
void serial_print_u32(u32 n) { (void)n; }
void panic(const char *s) { (void)s; __builtin_trap(); }

int main(void)
{
    heap_init();
    u32 initial = heap_free_os;
    CHECK(!kmalloc(0) && !kmalloc(~(size_t)0));
    for (u32 round = 0; round < 100; round++) {
        u8 *blocks[64];
        for (u32 i = 0; i < 64; i++) {
            blocks[i] = kmalloc(i + 1);
            CHECK(blocks[i] && !((u64)blocks[i] & 7));
            for (u32 j = 0; j <= i; j++) blocks[i][j] = (u8)i;
        }
        for (u32 i = 0; i < 64; i++) {
            u32 k = (i * 17) % 64;
            for (u32 j = 0; j <= k; j++) CHECK(blocks[k][j] == k);
            kfree(blocks[k]);
        }
        CHECK(heap_free_os == initial && heap_used_os == 0);
    }
    void *large = kmalloc(200000);
    CHECK(large && !kmalloc(sizeof(arena)));
    kfree(large);
    CHECK(!heap_used_os && heap_free_os == initial + (pages - 32) * 4096);

    hz_os = 1000;
    ticks_os = 5000000;
    CHECK(time_uptime_ms() == ticks_os);
    hz_os = 0;
    CHECK(!time_uptime_ms());

    struct ui_surface s;
    surface_init();
    surface_bind(0, 100, 80);
    surface_damage(0, 100, 10, 9, 9);
    CHECK(!surface_take_damage(0, &s));
    surface_damage(0, 5, 3, 10, 8);
    surface_damage(0, 99, 79, ~0u, ~0u);
    CHECK(surface_take_damage(0, &s));
    CHECK(s.damage_x == 5 && s.damage_y == 3 && s.damage_w == 95 && s.damage_h == 77);
    CHECK(!surface_take_damage(0, &s));
    surface_bind(0, 10, 7);
    CHECK(surface_take_damage(0, &s) && s.damage_w == 10 && s.damage_h == 7);
    return 0;
}
