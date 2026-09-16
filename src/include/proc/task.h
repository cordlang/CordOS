#ifndef CORDOS_TASK_H
#define CORDOS_TASK_H

#include "types.h"

enum task_state {
    TASK_READY,
    TASK_RUNNING,
    TASK_BLOCKED,
    TASK_DEAD
};

struct task {
    u32 pid;
    enum task_state state;
    u64 *kstack_top;
    void *kstack_base;
    const char *name;
    /* Ring-3 image (0 if this task is kernel-only). Set before READY. */
    u64 user_rip;
    u64 user_rsp;
    /* Per-process PML4 phys; 0 → kernel aspace (pml4_os). */
    u64 cr3;
    /* Per-task anonymous mmap bump (USER_MMAP_BASE..). */
    u64 mmap_bump;
};

#define TASK_MAX_OS 16u
#define TASK_STACK_SIZE 8192u

extern struct task task_table_os[TASK_MAX_OS];
extern struct task *current_task_os;
extern volatile u32 tasks_ready_os;

void task_init(void);
u32 task_create(void (*entry)(void), const char *name);
/* Like task_create, but stores user_rip/user_rsp before the task is READY. */
u32 task_create_user(void (*entry)(void), const char *name, u64 rip, u64 rsp);
void task_kill(u32 pid);

/* Strong defs in task.c — override F5 weak stubs for SYS_YIELD / SYS_GETPID. */
struct task *task_current(void);
void task_yield(void);
void task_exit(void);

/* Saved/restored by arch/x86_64/switch.s */
void switch_context(u64 **old_sp, u64 *new_sp);

/* Fase 4 wire-up from kmain64 */
void phase4_init(void);

#endif
