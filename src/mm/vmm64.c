#include "vmm.h"
#include "pmm.h"
#include "string.h"
#include "panic.h"
#include "serial.h"

/*
 * 4-level paging for long mode. boot64 already enabled paging with a
 * temporary 1 GiB identity map (2 MiB pages). vmm_init rebuilds a 4 KiB
 * identity map over PMM-managed frames (2 MiB pages) and loads the new
 * PML4 into CR3.
 */

volatile u64 pml4_os = 0;

static u64 *pml4;

#define PTE_ADDR_MASK 0x000FFFFFFFFFF000ull
#define PDE_2M_MASK   0x000FFFFFFFE00000ull
#define PAGE_2M       0x200000ull

static u64 *vmm_table_at(u64 entry)
{
    return (u64 *)(entry & PTE_ADDR_MASK);
}

static u64 *vmm_get_or_create(u64 *table, u32 index, bool create, u32 user_flag)
{
    if (!(table[index] & PAGE_PRESENT)) {
        void *frame;

        if (!create) {
            return NULL;
        }

        frame = pmm_alloc_page();
        if (frame == NULL) {
            panic("VMM64: sin frames para page table");
        }

        memset(frame, 0, PAGE_SIZE);
        table[index] = ((u64)frame) | PAGE_PRESENT | PAGE_WRITE | user_flag;
    } else if (user_flag) {
        /* U/S must be set at every paging level for CPL3 walks. */
        table[index] |= PAGE_USER;
    }

    return vmm_table_at(table[index]);
}

static bool vmm_split_2m(u64 *pd, u32 pd_i)
{
    u64 old = pd[pd_i];
    u64 phys = old & PDE_2M_MASK;
    u64 flags = old & (PAGE_PRESENT | PAGE_WRITE | PAGE_USER |
                       PAGE_PWT | PAGE_PCD | PAGE_NX);
    void *frame;
    u64 *pt;
    u32 i;

    frame = pmm_alloc_page();
    if (frame == NULL) {
        return false;
    }

    pt = (u64 *)frame;
    memset(pt, 0, PAGE_SIZE);
    for (i = 0; i < 512u; ++i) {
        pt[i] = (phys + (u64)i * PAGE_SIZE) | flags | PAGE_PRESENT;
    }

    pd[pd_i] = ((u64)frame) | PAGE_PRESENT | PAGE_WRITE | (flags & PAGE_USER);
    __asm__ volatile ("invlpg (%0)" : : "r"(phys) : "memory");
    return true;
}

static u64 *vmm_walk_to_pt(u64 virtual_addr, bool create, u32 user_flag)
{
    u32 pml4_i = (u32)((virtual_addr >> 39) & 0x1FFu);
    u32 pdpt_i = (u32)((virtual_addr >> 30) & 0x1FFu);
    u32 pd_i = (u32)((virtual_addr >> 21) & 0x1FFu);
    u64 *pdpt;
    u64 *pd;
    u64 *pt;

    if (pml4 == NULL) {
        return NULL;
    }

    pdpt = vmm_get_or_create(pml4, pml4_i, create, user_flag);
    if (pdpt == NULL) {
        return NULL;
    }

    pd = vmm_get_or_create(pdpt, pdpt_i, create, user_flag);
    if (pd == NULL) {
        return NULL;
    }

    if ((pd[pd_i] & PAGE_PRESENT) && (pd[pd_i] & PAGE_PS)) {
        if (!create) {
            return NULL;
        }
        if (!vmm_split_2m(pd, pd_i)) {
            panic("VMM64: no se pudo partir pagina 2MiB");
        }
    }

    pt = vmm_get_or_create(pd, pd_i, create, user_flag);
    return pt;
}

static void vmm_map_2m(u64 addr, u64 flags)
{
    u32 pml4_i = (u32)((addr >> 39) & 0x1FFu);
    u32 pdpt_i = (u32)((addr >> 30) & 0x1FFu);
    u32 pd_i = (u32)((addr >> 21) & 0x1FFu);
    u64 *pdpt = vmm_get_or_create(pml4, pml4_i, true, 0);
    u64 *pd = vmm_get_or_create(pdpt, pdpt_i, true, 0);
    u64 leaf = (addr & PDE_2M_MASK) |
               (flags & (PAGE_WRITE | PAGE_USER | PAGE_PWT | PAGE_PCD | PAGE_NX)) |
               PAGE_PRESENT | PAGE_PS;

    pd[pd_i] = leaf;
}

void vmm_map_page(u64 virtual_addr, u64 physical_addr, u64 flags)
{
    u32 user_flag = (u32)(flags & PAGE_USER);
    u64 *pt = vmm_walk_to_pt(virtual_addr, true, user_flag);
    u32 pt_i = (u32)((virtual_addr >> 12) & 0x1FFu);
    u64 leaf;

    if (pt == NULL) {
        panic("VMM64: no se pudo crear PT");
    }

    leaf = (physical_addr & PTE_ADDR_MASK) |
           (flags & (0xFFFull | PAGE_NX)) | PAGE_PRESENT;
    pt[pt_i] = leaf;
    /* Local shootdown. Other cores need IPI once cpu_count_os > 1. */
    __asm__ volatile ("invlpg (%0)" : : "r"(virtual_addr) : "memory");
}

void vmm_unmap_page(u64 virtual_addr)
{
    u64 *pt = vmm_walk_to_pt(virtual_addr, false, 0);
    u32 pt_i;

    if (pt == NULL) {
        return;
    }

    pt_i = (u32)((virtual_addr >> 12) & 0x1FFu);
    pt[pt_i] = 0;
    /* Local shootdown. Other cores need IPI once cpu_count_os > 1. */
    __asm__ volatile ("invlpg (%0)" : : "r"(virtual_addr) : "memory");
}

u64 vmm_get_physical(u64 virtual_addr)
{
    u32 pml4_i = (u32)((virtual_addr >> 39) & 0x1FFu);
    u32 pdpt_i = (u32)((virtual_addr >> 30) & 0x1FFu);
    u32 pd_i = (u32)((virtual_addr >> 21) & 0x1FFu);
    u32 pt_i;
    u64 *pdpt;
    u64 *pd;
    u64 *pt;
    u64 entry;

    if (pml4 == NULL || !(pml4[pml4_i] & PAGE_PRESENT)) {
        return 0;
    }
    pdpt = vmm_table_at(pml4[pml4_i]);
    if (!(pdpt[pdpt_i] & PAGE_PRESENT)) {
        return 0;
    }
    pd = vmm_table_at(pdpt[pdpt_i]);
    if (!(pd[pd_i] & PAGE_PRESENT)) {
        return 0;
    }
    if (pd[pd_i] & PAGE_PS) {
        return (pd[pd_i] & PDE_2M_MASK) | (virtual_addr & (PAGE_2M - 1ull));
    }

    pt = vmm_table_at(pd[pd_i]);
    pt_i = (u32)((virtual_addr >> 12) & 0x1FFu);
    entry = pt[pt_i];
    if (!(entry & PAGE_PRESENT)) {
        return 0;
    }

    return (entry & PTE_ADDR_MASK) | (virtual_addr & 0xFFFull);
}

int vmm_page_mapped(u64 virtual_addr)
{
    u32 pml4_i = (u32)((virtual_addr >> 39) & 0x1FFu);
    u32 pdpt_i = (u32)((virtual_addr >> 30) & 0x1FFu);
    u32 pd_i = (u32)((virtual_addr >> 21) & 0x1FFu);
    u32 pt_i;
    u64 *pdpt;
    u64 *pd;
    u64 *pt;

    if (pml4 == NULL || !(pml4[pml4_i] & PAGE_PRESENT)) {
        return 0;
    }
    pdpt = vmm_table_at(pml4[pml4_i]);
    if (!(pdpt[pdpt_i] & PAGE_PRESENT)) {
        return 0;
    }
    pd = vmm_table_at(pdpt[pdpt_i]);
    if (!(pd[pd_i] & PAGE_PRESENT)) {
        return 0;
    }
    if (pd[pd_i] & PAGE_PS) {
        return 1;
    }

    pt = vmm_table_at(pd[pd_i]);
    pt_i = (u32)((virtual_addr >> 12) & 0x1FFu);
    return (pt[pt_i] & PAGE_PRESENT) != 0;
}

int vmm_page_user(u64 virtual_addr)
{
    u32 pml4_i = (u32)((virtual_addr >> 39) & 0x1FFu);
    u32 pdpt_i = (u32)((virtual_addr >> 30) & 0x1FFu);
    u32 pd_i = (u32)((virtual_addr >> 21) & 0x1FFu);
    u32 pt_i;
    u64 *pdpt;
    u64 *pd;
    u64 *pt;

    if (pml4 == NULL ||
        (pml4[pml4_i] & (PAGE_PRESENT | PAGE_USER)) !=
            (PAGE_PRESENT | PAGE_USER)) {
        return 0;
    }
    pdpt = vmm_table_at(pml4[pml4_i]);
    if ((pdpt[pdpt_i] & (PAGE_PRESENT | PAGE_USER)) !=
        (PAGE_PRESENT | PAGE_USER)) {
        return 0;
    }
    pd = vmm_table_at(pdpt[pdpt_i]);
    if ((pd[pd_i] & PAGE_PRESENT) == 0) {
        return 0;
    }
    if (pd[pd_i] & PAGE_PS) {
        return (pd[pd_i] & PAGE_USER) != 0;
    }
    if ((pd[pd_i] & PAGE_USER) == 0) {
        return 0;
    }

    pt = vmm_table_at(pd[pd_i]);
    pt_i = (u32)((virtual_addr >> 12) & 0x1FFu);
    return (pt[pt_i] & (PAGE_PRESENT | PAGE_USER)) ==
           (PAGE_PRESENT | PAGE_USER);
}

void vmm_init(void)
{
    u64 addr;
    u64 limit = (u64)total_frames_os * PAGE_SIZE;
    void *pml4_page = pmm_alloc_page();
    u32 eax;
    u32 edx;

    if (pml4_page == NULL) {
        panic("VMM64: no hay frame para PML4");
    }

    if (limit == 0) {
        panic("VMM64: total_frames_os es 0");
    }

    /* EFER.NXE (bit 11) so PTE bit 63 (XD) is honored. */
    __asm__ volatile ("rdmsr" : "=a"(eax), "=d"(edx) : "c"(0xC0000080u));
    eax |= (1u << 11);
    __asm__ volatile ("wrmsr" : : "a"(eax), "d"(edx), "c"(0xC0000080u));

    pml4 = (u64 *)pml4_page;
    pml4_os = (u64)pml4_page;
    memset(pml4, 0, PAGE_SIZE);

    /*
     * Identity-map managed RAM. 2 MiB pages for the bulk (one PD entry per
     * 2 MiB instead of 512 PTEs) so a 1 GiB machine uses a handful of page
     * tables, not ~512. 4 KiB tail covers a non-aligned remainder.
     * Heap, PMM frames and DMA still rely on virt == phys in this window.
     */
    addr = 0;
    while (addr + PAGE_2M <= limit) {
        vmm_map_2m(addr, PAGE_WRITE);
        addr += PAGE_2M;
    }
    while (addr < limit) {
        vmm_map_page(addr, addr, PAGE_PRESENT | PAGE_WRITE);
        addr += PAGE_SIZE;
    }

    __asm__ volatile (
        "mov %0, %%cr3\n"
        :
        : "r"(pml4)
        : "memory"
    );

    serial_write("VMM64 identity 2MiB NXE OK PML4=");
    serial_print_hex((u32)(pml4_os >> 32));
    serial_print_hex((u32)pml4_os);
    serial_write("\n");
}

u64 vmm_kernel_cr3(void)
{
    return pml4_os;
}

void vmm_switch(u64 cr3)
{
    if (cr3 == 0) {
        cr3 = pml4_os;
    }
    pml4 = (u64 *)cr3;
    __asm__ volatile ("mov %0, %%cr3" : : "r"(cr3) : "memory");
}

void vmm_set_active_pml4(u64 cr3)
{
    if (cr3 == 0) {
        cr3 = pml4_os;
    }
    pml4 = (u64 *)cr3;
}

u64 vmm_aspace_create(void)
{
    void *page;
    u64 *npml4;
    u32 i;

    page = pmm_alloc_page();
    if (page == NULL) {
        return 0;
    }
    npml4 = (u64 *)page;
    memset(npml4, 0, PAGE_SIZE);
    /* Share kernel identity (PML4[0]) and any high-half MMIO slots. */
    if (pml4_os != 0) {
        u64 *kpml4 = (u64 *)pml4_os;

        for (i = 0; i < 512u; i++) {
            if (kpml4[i] & PAGE_PRESENT) {
                /* User window lives in low half indices for 1–2 GiB;
                 * share everything except we clear user-only later.
                 * Share all kernel entries; user maps add their own. */
                npml4[i] = kpml4[i];
            }
        }
        /* Clear the user image PDPT slot range if distinct — for
         * simplicity keep shared tables; elf64_unload unmaps user pages
         * from the *active* aspace before remap. New aspaces start clean
         * for user VA by zeroing PML4 entries that only had user content.
         * USER_IMAGE is under PML4[0] (VA < 512GiB), so we must clone
         * PDPT for user isolation. Minimal: copy PML4 then clone PDPT[1]
         * (1–2 GiB) empty. */
        {
            u64 *kpdpt;
            void *updpt_page;
            u64 *updpt;

            if ((npml4[0] & PAGE_PRESENT) != 0) {
                kpdpt = (u64 *)(npml4[0] & PTE_ADDR_MASK);
                updpt_page = pmm_alloc_page();
                if (updpt_page == NULL) {
                    pmm_free_page(page);
                    return 0;
                }
                updpt = (u64 *)updpt_page;
                memcpy(updpt, kpdpt, PAGE_SIZE);
                /* Drop user 1GiB window at PDPT index 1 (VA 0x40000000). */
                updpt[1] = 0;
                npml4[0] = ((u64)updpt) | PAGE_PRESENT | PAGE_WRITE | PAGE_USER;
            }
        }
    }
    return (u64)npml4;
}

void vmm_aspace_destroy(u64 cr3)
{
    u64 *npml4;
    u64 *updpt;

    if (cr3 == 0 || cr3 == pml4_os) {
        return;
    }
    npml4 = (u64 *)cr3;
    if ((npml4[0] & PAGE_PRESENT) != 0) {
        updpt = (u64 *)(npml4[0] & PTE_ADDR_MASK);
        /* Free user PD under PDPT[1] if present (shallow free). */
        if ((updpt[1] & PAGE_PRESENT) != 0 && (updpt[1] & PAGE_PS) == 0) {
            u64 *pd = (u64 *)(updpt[1] & PTE_ADDR_MASK);
            u32 i;

            for (i = 0; i < 512u; i++) {
                if ((pd[i] & PAGE_PRESENT) != 0 && (pd[i] & PAGE_PS) == 0) {
                    u64 *pt = (u64 *)(pd[i] & PTE_ADDR_MASK);
                    u32 j;

                    for (j = 0; j < 512u; j++) {
                        if ((pt[j] & (PAGE_PRESENT | PAGE_USER)) ==
                            (PAGE_PRESENT | PAGE_USER)) {
                            u64 phys = pt[j] & PTE_ADDR_MASK;

                            if (phys != 0) {
                                pmm_free_page((void *)phys);
                            }
                        }
                    }
                    pmm_free_page(pt);
                }
            }
            pmm_free_page(pd);
        }
        /* Only free cloned PDPT if it differs from kernel. */
        {
            u64 *kpml4 = (u64 *)pml4_os;
            u64 kpdpt = kpml4[0] & PTE_ADDR_MASK;
            u64 updpt_phys = (u64)updpt;

            if (updpt_phys != kpdpt) {
                pmm_free_page(updpt);
            }
        }
    }
    pmm_free_page(npml4);
}

int vmm_map_user_anon(u64 va, u64 len, u64 extra_flags)
{
    u64 p;
    u64 done;
    u64 flags;
    void *frame;

    if ((va & ((u64)PAGE_SIZE - 1ull)) != 0 ||
        (len & ((u64)PAGE_SIZE - 1ull)) != 0 ||
        len == 0) {
        return -1;
    }
    if (va + len < va) {
        return -1;
    }

    for (p = va; p < va + len; p += PAGE_SIZE) {
        if (vmm_page_mapped(p) && !vmm_page_user(p)) {
            return -1;
        }
        if (vmm_page_user(p)) {
            return -1;
        }
    }

    flags = PAGE_PRESENT | PAGE_USER |
            (extra_flags & (PAGE_WRITE | PAGE_NX));
    done = 0;
    for (p = va; p < va + len; p += PAGE_SIZE) {
        frame = pmm_alloc_page();
        if (frame == NULL) {
            vmm_unmap_user_anon(va, done);
            return -1;
        }
        memset(frame, 0, PAGE_SIZE);
        vmm_map_page(p, (u64)frame, flags);
        done += PAGE_SIZE;
    }
    return 0;
}

void vmm_unmap_user_anon(u64 va, u64 len)
{
    u64 p;
    u64 phys;

    if ((va & ((u64)PAGE_SIZE - 1ull)) != 0 ||
        (len & ((u64)PAGE_SIZE - 1ull)) != 0) {
        return;
    }
    for (p = va; p < va + len; p += PAGE_SIZE) {
        if (!vmm_page_user(p)) {
            continue;
        }
        phys = vmm_get_physical(p) & ~((u64)PAGE_SIZE - 1ull);
        vmm_unmap_page(p);
        if (phys != 0) {
            pmm_free_page((void *)phys);
        }
    }
}
