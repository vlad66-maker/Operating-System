#include "pmm.h"
#include "kernel/memory/memory_map/memory_map.h"
#include <stdint.h>

static uint8_t pages[65536];

void pmm_init(void) {
    for (uint32_t i = 0; i < 65536; i++) {
        pages[i] = 1;
    }

    const memory_map_t* map = memory_map_get();
    for (uint32_t i = 0; i < map->count; i++) {
        if (map->entries[i].type == 1) {
            uint64_t start = map->entries[i].base;
            uint64_t end = start + map->entries[i].length;
            uint64_t max_ram = 65536ULL * PAGE_SIZE;

            if (start >= max_ram) continue;
            if (end > max_ram) end = max_ram;

            for (uint64_t addr = start; addr + PAGE_SIZE <= end; addr += PAGE_SIZE) {
                uint32_t page_index = (uint32_t)(addr / PAGE_SIZE);
                pages[page_index] = 0;
            }
        }
    }

    if (map->count == 0) {
        for (uint32_t p = 4096; p < 32768; p++) {
            pages[p] = 0;
        }
    }

    uint32_t reserved_pages = (16 * 1024 * 1024) / PAGE_SIZE;
    for (uint32_t j = 0; j < reserved_pages; j++) {
        pages[j] = 1;
    }
}

void* pmm_alloc_page(void) {
    for (uint32_t i = 0; i < 65536; i++) {
        if (pages[i] == 0) {
            pages[i] = 1;
            return (void*)(i * PAGE_SIZE);
        }
    }
    return 0;
}

void pmm_free_page(void* addr) {
    uint32_t page_index = (uint32_t)addr / PAGE_SIZE;
    if (page_index < 65536) {
        pages[page_index] = 0;
    }
}
