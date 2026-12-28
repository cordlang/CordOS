#include "sched.h"
#include "task.h"
#include "gdt.h"
#include "isr.h"
#include "heap.h"
#include "vmm.h"

static void tss_load_task_rsp0(struct task *task)
{
    u64 top;

    if (task != NULL && task->kstack_base != NULL) {
        top = ((u64)task->kstack_base + TASK_STACK_SIZE) & ~0xFULL;
        gdt_set_rsp0(top);
    } else {
        gdt_set_rsp0(gdt_idle_rsp0());
    }
}

volatile u32 scheduler_ticks_os = 0;
volatile u32 sched_enabled_os = 0;

static volatile u32 sched_lock_os = 0;
static u32 rr_index_os = 0;
static struct task *sched_zombie_os;

extern struct task task_table_os[TASK_MAX_OS];

void sched_clear_lock(void)
{
    __sync_lock_release(&sched_lock_os);
}

void sched_init(void)
{
    scheduler_ticks_os = 0;
    sched_enabled_os = 0;
    sched_lock_os = 0;
    rr_index_os = 0;
    sched_zombie_os = NULL;
}

void sched_start(void)
{
    sched_enabled_os = 1;
}

void sched_add_ready(struct task *task)
{
    if (task == NULL) {
        return;
    }
    if (task->state != TASK_RUNNING) {
        task->state = TASK_READY;
    }
}

struct task *sched_pick_next(void)
{
    u32 i;
    u32 start;

    start = (rr_index_os + 1u) % TASK_MAX_OS;
    for (i = 0; i < TASK_MAX_OS; i++) {
        u32 idx = (start + i) % TASK_MAX_OS;
        struct task *candidate = &task_table_os[idx];

        if (candidate->state == TASK_READY) {
            rr_index_os = idx;
            return candidate;
        }
    }

    if (current_task_os != NULL &&
        (current_task_os->state == TASK_RUNNING ||
         current_task_os->state == TASK_READY)) {
        return current_task_os;
    }

    return NULL;
}

void schedule(void)
{
    struct task *prev;
    struct task *next;
    void *reap;

    if (!sched_enabled_os) {
        return;
    }
    /* Atomic TAS: check-then-set of sched_lock_os raced on SMP. */
    if (__sync_lock_test_and_set(&sched_lock_os, 1)) {
        return;
    }
    if (current_task_os == NULL) {
        __sync_lock_release(&sched_lock_os);
        return;
    }

    next = sched_pick_next();
    if (next == NULL || next == current_task_os) {
        __sync_lock_release(&sched_lock_os);
        return;
    }

    prev = current_task_os;
    if (prev->state == TASK_RUNNING) {
        prev->state = TASK_READY;
    }

    next->state = TASK_RUNNING;
    current_task_os = next;
    tss_load_task_rsp0(next);

    /* Switch address space before restoring the stack (user mappings). */
    {
        u64 next_cr3 = next->cr3 != 0 ? next->cr3 : vmm_kernel_cr3();
        u64 prev_cr3 = prev->cr3 != 0 ? prev->cr3 : vmm_kernel_cr3();

        if (next_cr3 != prev_cr3) {
            vmm_switch(next_cr3);
        }
    }

    /* Locals after switch_context belong to the resumed stack, not the
     * task that just yielded. Stash a dying prev so the incoming task
     * can free it. */
    if (prev->state == TASK_DEAD && prev->kstack_base != NULL) {
        sched_zombie_os = prev;
    }

    switch_context(&prev->kstack_top, next->kstack_top);

    reap = NULL;
    if (sched_zombie_os != NULL &&
        sched_zombie_os != current_task_os &&
        sched_zombie_os->state == TASK_DEAD &&
        sched_zombie_os->kstack_base != NULL) {
        reap = sched_zombie_os->kstack_base;
        sched_zombie_os->kstack_base = NULL;
        sched_zombie_os->kstack_top = NULL;
        sched_zombie_os = NULL;
    }

    /* Resumed task continues here — always re-enable IRQs (preempt from IRQ0
     * can leave IF=0 until a full iret; that froze the keyboard). */
    __sync_lock_release(&sched_lock_os);
    interrupts_enable();
    if (reap != NULL) {
        kfree(reap);
    }
}

void scheduler_on_tick(void)
{
    ++scheduler_ticks_os;
    /*
     * IRQ0 already got PIC EOI (isr64). Switching here used to leave IF=0
     * because the interrupt gate never iret'd; schedule() sti's on resume.
     */
    if (sched_enabled_os) {
        schedule();
    }
}
