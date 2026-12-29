#include "mem_functions.h"
#include <stdint.h>
#include <stddef.h>
#include "kernel/memory/pmm/pmm.h"
#include "kernel/memory/vmm/vmm.h"
#include "kernel/memory/memory_map/memory_map.h"

#define HEAP_START 0x40000000

typedef struct block {
    size_t size;
    uint8_t is_free;
    struct block* next;
} block_t;
static block_t* head = 0;
static uint32_t heap_end = HEAP_START;

static void expand_heap(size_t bytes) {
    size_t pages = (bytes + PAGE_SIZE - 1) / PAGE_SIZE;
    for (uint32_t i=0;i<pages;i++) {
        void* phys = pmm_alloc_page();
        vmm_map_page(heap_end, (uint32_t)phys, PAGE_RW);
        heap_end += PAGE_SIZE;
    }
} 

void heap_init(void) {
    expand_heap(PAGE_SIZE * 4);
    head = (block_t*)HEAP_START;
    head->size =  (PAGE_SIZE * 4) - sizeof(block_t);
    head->is_free = 1;
    head->next = 0;
}

void* kmalloc(size_t size) {
    if (size == 0) {
        return 0;
    }
    size = (size + 7) & ~7;

    block_t* curr = head;
    block_t* last = 0;

    while (curr) {
        if (curr->is_free && curr->size >= size) {
            if (curr->size >= size + sizeof(block_t) + 16) {
                block_t* next_block = (block_t*)((uint8_t*)curr + sizeof(block_t) + size);
                next_block->size = curr->size - size - sizeof(block_t);
                next_block->is_free = 1;
                next_block->next = curr->next;
                curr->size = size;
                curr->next = next_block;
            }
            curr->is_free=0;
            return (void*)((uint8_t*)curr + sizeof(block_t));
        }
        last = curr;
        curr = curr->next;
    }
    size_t total_needed = size + sizeof(block_t);
    size_t expand_bytes = (total_needed + PAGE_SIZE - 1) & ~(PAGE_SIZE - 1);
    uint32_t old_end = heap_end;
    expand_heap(expand_bytes);

    block_t* new_block = (block_t*)old_end;
    new_block->size = expand_bytes - sizeof(block_t);
    new_block->is_free = 1;
    new_block->next = 0;

    if (last) last->next = new_block;
    return kmalloc(size);
}

void kfree(void* ptr) {
    if (!ptr) {
        return;
    }
    block_t* block = (block_t*)((uint8_t*)ptr - sizeof(block_t));
    block->is_free = 1;
    block_t* curr = head;
    while (curr && curr->next) {
        if (curr->is_free && curr->next->is_free) {
            curr->size += sizeof(block_t) + curr->next->size;
            curr->next = curr->next->next;
        } else {
            curr = curr->next;
        }
    }
}
