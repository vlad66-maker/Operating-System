#include "memory.h"
#include "kernel/memory/pmm/pmm.h"
#include "kernel/memory/vmm/vmm.h"
#include "kernel/memory/memory_map/memory_map.h"
#include "kernel/memory/mem_functions.h"

void memory_init(uint32_t fb_addr) {
    memory_map_init();
    pmm_init();
    vmm_init();
    if (fb_addr != 0) {
        uint32_t fb_aligned = fb_addr & ~0xFFF;
        for (uint32_t offset = 0; offset < 32 * 1024 * 1024; offset += PAGE_SIZE) {
            vmm_map_page(fb_aligned + offset, fb_aligned + offset, PAGE_RW);
        }
    }
    heap_init();
}
