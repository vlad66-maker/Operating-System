#ifndef VFS_H
#define VFS_H
#include <stdint.h>

typedef struct vfs_node {
    char name[64];
    uint32_t type;
    struct vfs_node* parent;
    struct vfs_node* children;
    struct vfs_node* next;
} vfs_node_t

#endif
