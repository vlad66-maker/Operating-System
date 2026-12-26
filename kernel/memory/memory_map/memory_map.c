#include "memory_map.h"
#include <stdint.h>
static memory_map_t system_memory_map;

int memory_map_init(void) {
    volatile uint16_t *count_ptr = (volatile uint16_t *)(uintptr_t)MEMORY_MAP_COUNT_ADDR;
    uint16_t count = *count_ptr;

    if (count == 0 || count > MEMORY_MAP_MAX_ENTRIES) {
        system_memory_map.count = 0;
        system_memory_map.entries = 0;
        return 0;
    }
    system_memory_map.count = count;
    system_memory_map.entries = (const memory_map_entry_t *)(uintptr_t)MEMORY_MAP_ENTRIES_ADDR;
    _Static_assert(sizeof(memory_map_entry_t) == 24,
               "Invalid memory map entry size");
    return 1;
}

const memory_map_t *memory_map_get(void)
{
    return &system_memory_map;
}

const memory_map_entry_t *memory_map_get_entry(uint32_t index)
{
    if (index >= system_memory_map.count)
        return 0;

    return &system_memory_map.entries[index];
}
