#ifndef MEM_FUNCTIONS_H
#define MEM_FUNCTIONS_H 
#include <stddef.h>

void heap_init(void);
void* kmalloc(size_t size);
void kfree(void* ptr);

#endif