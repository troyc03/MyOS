
#include <stdint.h>
#include "vfs.h"

#define INVALID_NODE (-1)

typedef struct
{
    char name[VFS_NAME_MAX + 1];
    int16_t parent;
    vfs_node_type_t type;
    uint32_t size;
    uint8_t data[VFS_FILE_CAPACITY];
    uint8_t used;
} vfs_node_t;

typedef struct
{
    int16_t node;
    uint32_t offset;
    uint32_t flags;
    uint8_t used;
} vfs_descriptor_t;

static vfs_node_t nodes[VFS_MAX_FILES];
static vfs_descriptor_t descriptors[VFS_MAX_OPEN_FILES];
static int filesystem_initialized = 0;

/* String and memory utilities */

static uint32_t string_length(const char *s)
{
    uint32_t n = 0;

    if (!s)
        return 0;

    while (s[n])
        n++;

    return n;
}

static int string_equals(const char *a, const char *b)
{
    if (!a || !b)
        return 0;

    while (*a && *b)
    {
        if (*a != *b)
            return 0;

        a++;
        b++;
    }

    return *a == '\0' && *b == '\0';
}

static void string_copy(char *dst, const char *src, uint32_t capacity)
{
    if (!dst || !src || !capacity)
        return;

    uint32_t i = 0;

    while (i + 1 < capacity && src[i])
    {
        dst[i] = src[i];
        i++;
    }

    dst[i] = '\0';
}

static void memory_zero(void *ptr, uint32_t size)
{
    uint8_t *p = (uint8_t *)ptr;

    for (uint32_t i = 0; i < size; i++)
        p[i] = 0;
}

static void memory_copy(void *dst, const void *src, uint32_t size)
{
    uint8_t *d = (uint8_t *)dst;
    const uint8_t *s = (const uint8_t *)src;

    for (uint32_t i = 0; i < size; i++)
        d[i] = s[i];
}

/* Node management */

static int allocate_node(void)
{
    for (int i = 1; i < VFS_MAX_FILES; i++)
    {
        if (!nodes[i].used)
        {
            memory_zero(&nodes[i], sizeof(vfs_node_t));
            nodes[i].used = 1;
            return i;
        }
    }

    return INVALID_NODE;
}

static int find_child(int parent, const char *name)
{
    for (int i = 1; i < VFS_MAX_FILES; i++)
    {
        if (nodes[i].used &&
            nodes[i].parent == parent &&
            string_equals(nodes[i].name, name))
            return i;
    }

    return INVALID_NODE;
}

static int create_node(int parent, const char *name, vfs_node_type_t type)
{
    if (parent < 0 || parent >= VFS_MAX_FILES)
        return INVALID_NODE;

    if (!nodes[parent].used ||
        nodes[parent].type != VFS_TYPE_DIRECTORY)
        return INVALID_NODE;

    uint32_t length = string_length(name);

    if (!length || length > VFS_NAME_MAX)
        return INVALID_NODE;

    if (find_child(parent, name) != INVALID_NODE)
        return INVALID_NODE;

    int index = allocate_node();

    if (index == INVALID_NODE)
        return INVALID_NODE;

    string_copy(nodes[index].name, name, sizeof(nodes[index].name));
    nodes[index].parent = (int16_t)parent;
    nodes[index].type = type;

    return index;
}

/* Path resolution */

static int resolve_path(const char *path)
{
    if (!path || path[0] != '/')
        return INVALID_NODE;

    uint32_t path_length = string_length(path);

    if (path_length > VFS_PATH_MAX)
        return INVALID_NODE;

    int current = 0;
    uint32_t position = 1;

    while (path[position])
    {
        while (path[position] == '/')
            position++;

        if (!path[position])
            break;

        char component[VFS_NAME_MAX + 1];
        uint32_t length = 0;

        while (path[position] && path[position] != '/')
        {
            if (length >= VFS_NAME_MAX)
                return INVALID_NODE;

            component[length++] = path[position++];
        }

        component[length] = '\0';

        if (string_equals(component, "."))
            continue;

        if (string_equals(component, ".."))
        {
            if (current != 0)
                current = nodes[current].parent;

            continue;
        }

        if (nodes[current].type != VFS_TYPE_DIRECTORY)
            return INVALID_NODE;

        current = find_child(current, component);

        if (current == INVALID_NODE)
            return INVALID_NODE;

        if (path[position] &&
            nodes[current].type != VFS_TYPE_DIRECTORY)
            return INVALID_NODE;
    }

    return current;
}

static int resolve_parent(
    const char *path,
    int *parent,
    char *name
)
{
    if (!path || !parent || !name || path[0] != '/')
        return 0;

    uint32_t length = string_length(path);

    if (length < 2 || length > VFS_PATH_MAX)
        return 0;

    while (length > 1 && path[length - 1] == '/')
        length--;

    uint32_t last = length;

    while (last > 0 && path[last - 1] != '/')
        last--;

    if (last == length)
        return 0;

    uint32_t name_length = length - last;

    if (!name_length || name_length > VFS_NAME_MAX)
        return 0;

    for (uint32_t i = 0; i < name_length; i++)
        name[i] = path[last + i];

    name[name_length] = '\0';

    if (string_equals(name, ".") || string_equals(name, ".."))
        return 0;

    if (last == 1)
    {
        *parent = 0;
        return 1;
    }

    char parent_path[VFS_PATH_MAX + 1];

    for (uint32_t i = 0; i < last - 1; i++)
        parent_path[i] = path[i];

    parent_path[last - 1] = '\0';

    *parent = resolve_path(parent_path);

    if (*parent == INVALID_NODE)
        return 0;

    return nodes[*parent].type == VFS_TYPE_DIRECTORY;
}

/* File descriptors */

static int allocate_descriptor(int node, uint32_t flags)
{
    for (int i = 0; i < VFS_MAX_OPEN_FILES; i++)
    {
        if (!descriptors[i].used)
        {
            descriptors[i].used = 1;
            descriptors[i].node = (int16_t)node;
            descriptors[i].offset = 0;
            descriptors[i].flags = flags;
            return i;
        }
    }

    return -1;
}

static vfs_descriptor_t *get_descriptor(int fd)
{
    if (fd < 0 || fd >= VFS_MAX_OPEN_FILES)
        return 0;

    if (!descriptors[fd].used)
        return 0;

    return &descriptors[fd];
}

/* Initialization */

void vfs_initialize(void)
{
    memory_zero(nodes, sizeof(nodes));
    memory_zero(descriptors, sizeof(descriptors));

    nodes[0].used = 1;
    nodes[0].parent = -1;
    nodes[0].type = VFS_TYPE_DIRECTORY;
    nodes[0].size = 0;

    string_copy(nodes[0].name, "/", sizeof(nodes[0].name));

    filesystem_initialized = 1;
}

/* Create file */

int vfs_create(const char *path)
{
    if (!filesystem_initialized)
        return -1;

    int parent;
    char name[VFS_NAME_MAX + 1];

    if (!resolve_parent(path, &parent, name))
        return -1;

    return create_node(parent, name, VFS_TYPE_FILE) == INVALID_NODE
        ? -1 : 0;
}

/* Create directory */

int vfs_mkdir(const char *path)
{
    if (!filesystem_initialized)
        return -1;

    int parent;
    char name[VFS_NAME_MAX + 1];

    if (!resolve_parent(path, &parent, name))
        return -1;

    return create_node(parent, name, VFS_TYPE_DIRECTORY) == INVALID_NODE
        ? -1 : 0;
}

/* Open */

int vfs_open(const char *path, uint32_t flags)
{
    if (!filesystem_initialized || !path)
        return -1;

    if (!(flags & (VFS_READ | VFS_WRITE)))
        return -1;

    int node = resolve_path(path);

    if (node == INVALID_NODE && (flags & VFS_CREATE))
    {
        if (vfs_create(path) != 0)
            return -1;

        node = resolve_path(path);
    }

    if (node == INVALID_NODE)
        return -1;

    if (nodes[node].type == VFS_TYPE_DIRECTORY)
    {
        if (!(flags & VFS_READ))
            return -1;

        if (flags & (VFS_WRITE | VFS_TRUNC | VFS_CREATE))
            return -1;
    }

    if ((flags & VFS_TRUNC) && !(flags & VFS_WRITE))
        return -1;

    if (flags & VFS_TRUNC)
        nodes[node].size = 0;

    return allocate_descriptor(node, flags);
}

/* Close */

int vfs_close(int fd)
{
    vfs_descriptor_t *descriptor = get_descriptor(fd);

    if (!descriptor)
        return -1;

    memory_zero(descriptor, sizeof(vfs_descriptor_t));
    return 0;
}

/* Read */

int32_t vfs_read(int fd, void *buffer, uint32_t size)
{
    vfs_descriptor_t *descriptor = get_descriptor(fd);

    if (!descriptor || !buffer)
        return -1;

    if (!(descriptor->flags & VFS_READ))
        return -1;

    vfs_node_t *node = &nodes[descriptor->node];

    if (node->type != VFS_TYPE_FILE)
        return -1;

    if (descriptor->offset >= node->size)
        return 0;

    uint32_t available = node->size - descriptor->offset;

    if (size > available)
        size = available;

    memory_copy(buffer, &node->data[descriptor->offset], size);
    descriptor->offset += size;

    return (int32_t)size;
}

/* Write */

int32_t vfs_write(int fd, const void *buffer, uint32_t size)
{
    vfs_descriptor_t *descriptor = get_descriptor(fd);

    if (!descriptor || !buffer)
        return -1;

    if (!(descriptor->flags & VFS_WRITE))
        return -1;

    vfs_node_t *node = &nodes[descriptor->node];

    if (node->type != VFS_TYPE_FILE)
        return -1;

    if (descriptor->offset >= VFS_FILE_CAPACITY)
        return 0;

    uint32_t available = VFS_FILE_CAPACITY - descriptor->offset;

    if (size > available)
        size = available;

    memory_copy(
        &node->data[descriptor->offset],
        buffer,
        size
    );

    descriptor->offset += size;

    if (descriptor->offset > node->size)
        node->size = descriptor->offset;

    return (int32_t)size;
}

/* Seek */

int32_t vfs_seek(int fd, int32_t offset, int whence)
{
    vfs_descriptor_t *descriptor = get_descriptor(fd);

    if (!descriptor)
        return -1;

    vfs_node_t *node = &nodes[descriptor->node];

    if (node->type != VFS_TYPE_FILE)
        return -1;

    int64_t new_offset;

    if (whence == VFS_SEEK_SET)
        new_offset = offset;
    else if (whence == VFS_SEEK_CUR)
        new_offset = (int64_t)descriptor->offset + offset;
    else if (whence == VFS_SEEK_END)
        new_offset = (int64_t)node->size + offset;
    else
        return -1;

    if (new_offset < 0 || new_offset > VFS_FILE_CAPACITY)
        return -1;

    descriptor->offset = (uint32_t)new_offset;

    return (int32_t)descriptor->offset;
}

/* Read directory */

int vfs_readdir(int fd, uint32_t index, vfs_dirent_t *entry)
{
    vfs_descriptor_t *descriptor = get_descriptor(fd);

    if (!descriptor || !entry)
        return -1;

    if (!(descriptor->flags & VFS_READ))
        return -1;

    int directory = descriptor->node;

    if (nodes[directory].type != VFS_TYPE_DIRECTORY)
        return -1;

    uint32_t current = 0;

    for (int i = 1; i < VFS_MAX_FILES; i++)
    {
        if (nodes[i].used && nodes[i].parent == directory)
        {
            if (current == index)
            {
                string_copy(entry->name, nodes[i].name, sizeof(entry->name));
                entry->type = nodes[i].type;
                entry->size = nodes[i].size;
                return 1;
            }

            current++;
        }
    }

    return 0;
}

/* Delete */

int vfs_unlink(const char *path)
{
    if (!filesystem_initialized)
        return -1;

    int node = resolve_path(path);

    if (node <= 0)
        return -1;

    for (int i = 0; i < VFS_MAX_OPEN_FILES; i++)
    {
        if (descriptors[i].used && descriptors[i].node == node)
            return -1;
    }

    if (nodes[node].type == VFS_TYPE_DIRECTORY)
    {
        for (int i = 1; i < VFS_MAX_FILES; i++)
        {
            if (nodes[i].used && nodes[i].parent == node)
                return -1;
        }
    }

    memory_zero(&nodes[node], sizeof(vfs_node_t));
    return 0;
}

/* Stat */

int vfs_stat(const char *path, vfs_stat_t *info)
{
    if (!filesystem_initialized || !info)
        return -1;

    int node = resolve_path(path);

    if (node == INVALID_NODE)
        return -1;

    info->type = nodes[node].type;
    info->size = nodes[node].size;

    info->capacity = nodes[node].type == VFS_TYPE_FILE
        ? VFS_FILE_CAPACITY : 0;

    return 0;
}
