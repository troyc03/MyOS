
#ifndef VFS_H
#define VFS_H

#include <stdint.h>

/* Filesystem limits */
#define VFS_NAME_MAX        31
#define VFS_PATH_MAX        127
#define VFS_MAX_FILES       32
#define VFS_MAX_OPEN_FILES  16
#define VFS_FILE_CAPACITY   1024

/* File access flags */
#define VFS_READ    0x01
#define VFS_WRITE   0x02
#define VFS_CREATE  0x04
#define VFS_TRUNC   0x08

/* Seek modes */
#define VFS_SEEK_SET 0
#define VFS_SEEK_CUR 1
#define VFS_SEEK_END 2

/* Node types */
typedef enum
{
    VFS_TYPE_FILE = 1,
    VFS_TYPE_DIRECTORY = 2
} vfs_node_type_t;

/* Directory entry */
typedef struct
{
    char name[VFS_NAME_MAX + 1];
    vfs_node_type_t type;
    uint32_t size;
} vfs_dirent_t;

/* File metadata */
typedef struct
{
    vfs_node_type_t type;
    uint32_t size;
    uint32_t capacity;
} vfs_stat_t;

/* Initialize filesystem */
void vfs_initialize(void);

/* File and directory creation */
int vfs_create(const char *path);
int vfs_mkdir(const char *path);

/* File and directory removal */
int vfs_unlink(const char *path);

/* File operations */
int vfs_open(const char *path, uint32_t flags);
int vfs_close(int fd);

int32_t vfs_read(int fd, void *buffer, uint32_t size);
int32_t vfs_write(int fd, const void *buffer, uint32_t size);

int32_t vfs_seek(int fd, int32_t offset, int whence);

/* Directory operations */
int vfs_readdir(int fd, uint32_t index, vfs_dirent_t *entry);

/* Metadata */
int vfs_stat(const char *path, vfs_stat_t *info);

#endif
