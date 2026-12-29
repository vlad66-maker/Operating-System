#include <stdint.h>
#include "vfs.h"

static vfs_node_t node_pool[128];
static uint32_t node_used = 0;
