// ramdisk_fs.c
#ifdef FS_RAMDISK
#include "filesystem.h"
#include "string.h"

#define MAX_FILES 128
#define FILE_SIZE_LIMIT (RAMDISK_SIZE / MAX_FILES) // Each file gets a portion of the ramdisk

file_t* disk_files[MAX_FILES];
uint8_t disk_data[RAMDISK_SIZE];
size_t disk_file_count = 0;

void ramdisk_init(void) {
    memset(disk_data, 0, RAMDISK_SIZE);
    
    for (int i = 0; i < MAX_FILES; i++) {
        disk_files[i] = NULL;
    }
}

void ramdisk_format(void) {
    memset(disk_data, 0, RAMDISK_SIZE);
}

int ramdisk_read(file_t* file, void* buffer, size_t size) {
    if (!file || !buffer || size == 0) {
        return -1; // Invalid parameters
    }

    if (file->flags & O_RDONLY) {
        uint32_t offset = (uint32_t)file->fs_data;
        if (offset + size > RAMDISK_SIZE) {
            size = RAMDISK_SIZE - offset; // Prevent overflow
        }
        
        memcpy(buffer, &disk_data[offset], size);
        return size;
    }
    return -1;
}

int ramdisk_write(file_t* file, const void* buffer, size_t size) {
    if (!file || !buffer || size == 0) {
        return -1; // Invalid parameters
    }

    if (file->flags & O_WRONLY) {
        uint32_t offset = (uint32_t)file->fs_data;
        file_t* stored_file = NULL;

        for (int i = 0; i < MAX_FILES; i++) {
            if (disk_files[i] && disk_files[i]->fs_data == file->fs_data) {
                stored_file = disk_files[i];
                break;
            }
        }

        if (stored_file == NULL || offset > RAMDISK_SIZE ||
            size > RAMDISK_SIZE - offset ||
            (offset % FILE_SIZE_LIMIT) + size > FILE_SIZE_LIMIT ||
            file->size > FILE_SIZE_LIMIT ||
            size > FILE_SIZE_LIMIT - file->size) {
            return -1;
        }

        memcpy(&disk_data[offset], buffer, size);
        file->size += size; // Update file size
        stored_file->size = file->size;
        return size;
    }
    return -1;
}

file_t* ramdisk_fs_open(const char* path, int flags) {
    file_t* file = NULL;
    // Check if file already exists
    for (int i = 0; i < MAX_FILES; i++) {
        if (disk_files[i] && strcmp(disk_files[i]->name, path) == 0) {
            file = heap_malloc(sizeof(file_t));
            if (!file) return NULL;
            
            memcpy(file, disk_files[i], sizeof(file_t));
            file->flags = flags;  // Update flags to the requested ones
            return file;
        }
    }
    // If file does not exist and O_CREAT is specified, create new file
    if (flags & O_CREAT) {
        file = heap_malloc(sizeof(file_t));
        if (!file) return NULL;

        strncpy(file->name, path, MAX_FILENAME_LENGTH - 1);
        file->name[MAX_FILENAME_LENGTH - 1] = '\0';
        file->size = 0;
        file->flags = flags;
        
        // Allocate unique offset for this file based on file index
        uint32_t file_offset = (disk_file_count * FILE_SIZE_LIMIT);
        if (file_offset + FILE_SIZE_LIMIT > RAMDISK_SIZE) {
            heap_free(file);
            return NULL; // No more space
        }
        file->fs_data = (void*)file_offset;
        
        // Add to disk files
        for (int i = 0; i < MAX_FILES; i++) {
            if (!disk_files[i]) {
                disk_files[i] = heap_malloc(sizeof(file_t));
                if (!disk_files[i]) {
                    heap_free(file);
                    return NULL;
                }
                memcpy(disk_files[i], file, sizeof(file_t));
                disk_file_count++;
                break;
            }
        }
    }
    return file;
}

int ramdisk_fs_close(file_t* file) {
    if (!file) {
        return -1;
    }
    
    heap_free(file);
    return 0;
}

int ramdisk_fs_delete(file_t* file) {
    if (!file) {
        return -1;
    }

    for (int i = 0; i < MAX_FILES; i++) {
        if (disk_files[i] == file) {
            heap_free(file);
            disk_files[i] = NULL;
            disk_file_count--;
            return 0;
        }
    }

    return -1; // File not found
}

fs_operations_t ramdisk_fs_ops = {
    .init = ramdisk_init,
    .format = ramdisk_format,
    .read = ramdisk_read,
    .write = ramdisk_write,
    .close = ramdisk_fs_close,
    .open = ramdisk_fs_open,
    .delete = ramdisk_fs_delete
};
#endif
