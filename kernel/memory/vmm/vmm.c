#include "vmm.h"
#include <stdint.h>
#include "kernel/memory/pmm/pmm.h"

static uint32_t page_directory[1024] __attribute__((aligned(4096)));
static uint32_t first_tables[8][1024] __attribute__((aligned(4096)));

void vmm_init(void) {
    for (uint16_t i = 0; i < 1024; i++) {
        page_directory[i] = PAGE_RW;
    }
    for (uint32_t t = 0; t < 8; t++) {
        for (uint32_t p = 0; p < 1024; p++) {
            uint32_t phys = (t * 1024 + p) * PAGE_SIZE;
            first_tables[t][p] = phys | PAGE_PRESENT | PAGE_RW;
        }
        page_directory[t] = ((uint32_t)first_tables[t]) | PAGE_PRESENT | PAGE_RW;
    }
    uint32_t cr0;
    __asm__ volatile("mov %0, %%cr3" :: "r"(page_directory));
    __asm__ volatile("mov %%cr0, %0" : "=r"(cr0));
    cr0 |= 0x80000000;
    __asm__ volatile("mov %0, %%cr0" :: "r"(cr0));
}

void vmm_map_page(uint32_t virt, uint32_t phys, uint32_t flags) {
    uint32_t pd_idx = virt >> 22;
    uint32_t pt_idx = (virt >> 12) & 0x3FF;

    uint32_t* table;

    if (!(page_directory[pd_idx] & PAGE_PRESENT)) {
        table = (uint32_t*)pmm_alloc_page();
        if (!table) return;
        for (int i = 0; i < 1024; i++) {
            table[i] = 0;
        }
        page_directory[pd_idx] = ((uint32_t)table) | PAGE_PRESENT | PAGE_RW | (flags & PAGE_USER);
    } else {
        table = (uint32_t*)(page_directory[pd_idx] & ~0xFFF);
    }

    table[pt_idx] = (phys & ~0xFFF) | flags | PAGE_PRESENT;

    __asm__ volatile("invlpg (%0)" :: "r"(virt) : "memory");
}
