#ifndef MEMORY_MAP_H
#define MEMORY_MAP_H
#include <stdint.h>
#define MEMORY_MAP_COUNT_ADDR    0x0700
#define MEMORY_MAP_ENTRIES_ADDR  0x0704
#define MEMORY_MAP_MAX_ENTRIES   94

#define MEMORY_TYPE_AVAILABLE    1
#define MEMORY_TYPE_RESERVED     2
#define MEMORY_TYPE_ACPI_RECLAIM 3
#define MEMORY_TYPE_ACPI_NVS     4
#define MEMORY_TYPE_BAD          5

typedef struct __attribute__((packed)) {
    uint64_t base;
    uint64_t length;
    uint32_t type;
    uint32_t attributes;
} memory_map_entry_t;

typedef struct {
    uint32_t count;
    const memory_map_entry_t *entries;
} memory_map_t;

int memory_map_init();
const memory_map_t *memory_map_get(void);
const memory_map_entry_t *memory_map_get_entry(uint32_t index);

#endif
