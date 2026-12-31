#include "test_framework.h"
#include "filesystem.h"
#include "string.h"
#include "terminal.h"
#include "memory.h"
#include "debug.h"
#include "common.h"


static int test_fs_init(void) {
    // Initialize the filesystem
    return 0;
}

static int test_fs_cleanup(void) {
    // Cleanup the filesystem
    return 0;
}

static bool test_fs_open(void) {
    file_t* file = fs_open("testfile.txt", O_RDONLY | O_CREAT);
    if (file == NULL) {
        terminal_writestring("Error opening file for reading\n");
        return false; // Open failed
    }

    // Check if the file name is set correctly
    if (strcmp(file->name, "testfile.txt") != 0) {
        terminal_writestring("File name does not match\n");
        heap_free(file);
        return false; // File name does not match
    }

    fs_close(file); // Clean up
    return true; // Open successful
}

static bool test_fs_read(void) {
    file_t* file = fs_open("testfile.txt", O_RDWR | O_CREAT);
    if (file == NULL) {
        terminal_writestring("Error opening file for reading\n");
        return false; // Open failed
    }

    UNUSED int bytes_written = fs_write(file, "Test data for RAM disk", 25);

    char buffer[128];
    int bytes_read = fs_read(file, buffer, sizeof(buffer));
    if (bytes_read < 0) {
        terminal_writestring("Error reading from file\n");
        fs_close(file);
        return false; // Read failed
    }

    // Check the contents of the buffer
    if (strcmp(buffer, "Test data for RAM disk") != 0) {
        terminal_writestring("Read data does not match expected contents\n");
        terminal_writestring(buffer);
        terminal_writestring("\n");
        fs_close(file);
        return false; // Contents do not match
    }

    fs_close(file);
    return true; // Read successful
}

static bool test_fs_write(void) {
    file_t* file = fs_open("testfile.txt", O_RDWR | O_CREAT);
    if (file == NULL) {
        terminal_writestring("Error opening file for writing\n");
        return false; // Open failed
    }

    const char* test_data = "Test data for filesystem";
    size_t test_size = strlen(test_data) + 1;
    size_t expected_size = file->size + test_size;
    int bytes_written = fs_write(file, test_data, test_size);
    if (bytes_written < 0) {
        terminal_writestring("Error writing to file\n");
        fs_close(file);
        return false; // Write failed
    }

    char buffer[128];
    int bytes_read = fs_read(file, buffer, sizeof(buffer));
    if (bytes_read < 0) {
        terminal_writestring("Error reading from file\n");
        fs_close(file);
        return false; // Read failed
    }

    // Check if the data was written correctly
    if (strcmp(buffer, test_data) != 0) {
        terminal_writestring("Written data does not match expected contents\n");
        terminal_writestring(buffer);
        fs_close(file);
        return false; // Contents do not match
    }

    fs_close(file);

    file = fs_open("testfile.txt", O_RDONLY);
    if (file == NULL || file->size != expected_size) {
        terminal_writestring("File size was not preserved after reopening\n");
        if (file != NULL) {
            fs_close(file);
        }
        return false;
    }

    memset(buffer, 0, sizeof(buffer));
    bytes_read = fs_read(file, buffer, test_size);
    if (bytes_read != (int)test_size || strcmp(buffer, test_data) != 0) {
        terminal_writestring("Reopened file contents do not match\n");
        fs_close(file);
        return false;
    }

    fs_close(file);
    return true; // Write successful
}

static bool test_fs_close(void) {
    file_t* file = fs_open("testfile.txt", O_RDONLY | O_CREAT);
    if (file == NULL) {
        terminal_writestring("Error opening file for closing\n");
        return false; // Open failed
    }

    int result = fs_close(file);
    if (result < 0) {
        terminal_writestring("Error closing file\n");
        return false; // Close failed
    }

    return true; // Close successful
}

static bool test_fs_create_file(void) {
    const char* filename = "testfile.txt";
    file_t* file = fs_open(filename, O_RDONLY);
    if (file != NULL) {
        fs_close(file); // File already exists
        terminal_writestring("File already exists\n");
        return false;
    }

    file = fs_open(filename, O_CREAT | O_RDWR); // Create new file with write flag
    if (file == NULL) {
        terminal_writestring("Error creating new file\n");
        return false; // Creation failed
    }

    // Verify the file was created
    if (strcmp(file->name, filename) != 0) {
        terminal_writestring("Created file name does not match expected name\n");
        fs_close(file);
        return false; // Name mismatch
    }

    fs_close(file);
    return true; // File creation successful
}

static bool test_fs_delete_file(void) {
    file_t* file = fs_open("testfile.txt", O_RDONLY | O_CREAT);
    if (file == NULL) {
        terminal_writestring("Error opening file for deletion\n");
        return false; // Open failed
    }

    int result = fs_delete(file);
    if (result < 0) {
        terminal_writestring("Error deleting file\n");
        fs_close(file);
        return false; // Delete failed
    }

    fs_close(file);
    return true; // Delete successful
}

static bool test_fs_list_files(void) {
    // fs_open("file1.txt", O_CREAT | O_RDWR);
    size_t count = 0;
    file_t** files = fs_list_files(&count);
    if (files == NULL) {
        terminal_writestring("Error listing files\n");
        return false; // List failed
    }
    if (count == 0) {
        terminal_writestring("No files found in filesystem\n");
        return false; // No files found
    }
    if (files[0] == NULL) {
        terminal_writestring("File list is empty\n");
        return false; // Empty file list
    }
    return true; // List successful
}

static bool test_fs_rename_file(void) {
    file_t* file = fs_open("testfile.txt", O_RDONLY | O_CREAT);
    if (file == NULL) {
        terminal_writestring("Error opening file for renaming\n");
        return false; // Open failed
    }

    int result = fs_rename(file, "newfile.txt");
    if (result < 0) {
        terminal_writestring("Error renaming file\n");
        fs_close(file);
        return false; // Rename failed
    }

    fs_close(file);
    return true; // Rename successful
}

UNUSED static bool test_fs_copy_file(void) {
    return false;
}

UNUSED static bool test_fs_check_file_exists(void) {
    return false;
}

UNUSED static bool test_fs_get_file_size(void) {
    return false;
}

UNUSED static bool test_fs_get_file_flags(void) {
    return false;
}

UNUSED static bool test_fs_set_file_flags(void) {
    return false;
}


void register_filesystem_tests(void) {
    test_suite_t* suite = create_test_suite("filesystem", test_fs_init, test_fs_cleanup);

    // Add test cases for filesystem operations
    add_test_case(suite, "fs_create_file", "Tests creating a file in the filesystem", test_fs_create_file);
    add_test_case(suite, "fs_open", "Tests opening a file in the filesystem", test_fs_open);
    add_test_case(suite, "fs_close", "Tests closing a file in the filesystem", test_fs_close);
    add_test_case(suite, "fs_read", "Tests reading from a file in the filesystem", test_fs_read);
    add_test_case(suite, "fs_write", "Tests writing to a file in the filesystem", test_fs_write);
    // add_test_case(suite, "fs_mount", "Tests mounting the filesystem", fs_mount);
    // add_test_case(suite, "fs_format", "Tests formatting the filesystem", fs_format);
    // add_test_case(suite, "fs_init", "Tests initializing the filesystem", fs_init);
    add_test_case(suite, "fs_delete_file", "Tests deleting a file in the filesystem", test_fs_delete_file);
    add_test_case(suite, "fs_list_files", "Tests listing files in the filesystem", test_fs_list_files);
    // add_test_case(suite, "fs_get_file_info", "Tests getting file information from the filesystem", fs_get_file_info);
    add_test_case(suite, "fs_rename_file", "Tests renaming a file in the filesystem", test_fs_rename_file);
    // add_test_case(suite, "fs_copy_file", "Tests copying a file in the filesystem", test_fs_copy_file);
    // add_test_case(suite, "fs_move_file", "Tests moving a file in the filesystem", fs_move_file);
    // add_test_case(suite, "fs_check_space", "Tests checking available space in the filesystem", fs_check_space);
    // add_test_case(suite, "fs_check_file_exists", "Tests checking if a file exists in the filesystem", test_fs_check_file_exists);
    // add_test_case(suite, "fs_get_file_size", "Tests getting the size of a file in the filesystem", test_fs_get_file_size);
    // add_test_case(suite, "fs_get_file_flags", "Tests getting the flags of a file in the filesystem", test_fs_get_file_flags);
    // add_test_case(suite, "fs_set_file_flags", "Tests setting the flags of a file in the filesystem", test_fs_set_file_flags);
    // add_test_case(suite, "fs_get_file_creation_time", "Tests getting the creation time of a file in the filesystem", fs_get_file_creation_time);
    // add_test_case(suite, "fs_get_file_modification_time", "Tests getting the modification time of a file in the filesystem", fs_get_file_modification_time);
    // add_test_case(suite, "fs_get_file_access_time", "Tests getting the access time of a file in the filesystem", fs_get_file_access_time);
    // add_test_case(suite, "fs_set_file_creation_time", "Tests setting the creation time of a file in the filesystem", fs_set_file_creation_time);
    // add_test_case(suite, "fs_set_file_modification_time", "Tests setting the modification time of a file in the filesystem", fs_set_file_modification_time);
    // add_test_case(suite, "fs_set_file_access_time", "Tests setting the access time of a file in the filesystem", fs_set_file_access_time);
    // add_test_case(suite, "fs_get_file_permissions", "Tests getting the permissions of a file in the filesystem", fs_get_file_permissions);
    // add_test_case(suite, "fs_set_file_permissions", "Tests setting the permissions of a file in the filesystem", fs_set_file_permissions);
    // add_test_case(suite, "fs_get_file_owner", "Tests getting the owner of a file in the filesystem", fs_get_file_owner);
    // add_test_case(suite, "fs_set_file_owner", "Tests setting the owner of a file in the filesystem", fs_set_file_owner);


    register_test_suite(suite);
}

REGISTER_TEST_SUITE(register_filesystem_tests)
