#include "shell.h"
#include "string.h"
#include "terminal.h"
#include "common.h"
#include "test_framework.h"
#include "memory.h"
#include "filesystem.h"
#include "process.h"
#include "graphics.h"
#include "tetris.h"

static command_list_t command_list = {NULL, 0};
// static int command_count = 0;
char* SHELL_HISTORY[SHELL_HISTORY_SIZE];
size_t SHELL_HISTORY_COUNT = 0;
bool redirect_output = false;
char redirect_filename[64];

int shell_register_command(char* name, void (*function)(int argc, char** argv), char* help) {
    command_node_t* new_command = heap_malloc(sizeof(command_node_t));
    if (!new_command) return 0;

    new_command->name = name;
    new_command->function = function;
    new_command->help = help;

    new_command->next = command_list.head;
    command_list.head = new_command;
    command_list.count++;

    return 1;
}

// int shell_unregister_command(char* name) {
//     for (int i = 0; i < command_count; i++) {
//         if (strcmp(commands[i].name, name) == 0) {
//             for (int j = i; j < command_count - 1; j++) {
//                 commands[j] = commands[j+1];
//             }
//             command_count--;
//             return 1;
//         }
//     }

//     return 0;
// }
static void shell_help(UNUSED int argc, UNUSED char** argv) {
    terminal_writestring("Available commands:\n");
    command_node_t* current = command_list.head;
    // for (command_t* cmd = commands; cmd->name != NULL; cmd++) {
    //     terminal_writestring(" ");
    //     terminal_writestring(cmd->name);
    //     terminal_writestring(" - ");
    //     terminal_writestring(cmd->help);
    //     terminal_writestring("\n");
    // }
    while (current != NULL) {
        terminal_writestring(" ");
        terminal_writestring(current->name);
        terminal_writestring(" - ");
        terminal_writestring(current->help);
        terminal_writestring("\n");
        current = current->next;
    }
}

static void shell_echo(int argc, char** argv) {
    if (argc < 2) {
        terminal_writestring("Usage: echo \"text\"\n");
        return;
    }

    char* text = argv[1];

    if (redirect_output) {
        file_t* redirect_file = fs_open(redirect_filename, O_CREAT | O_WRONLY);
        if (redirect_file == NULL) {
            terminal_writestring("Error opening redirect file.\n");
            redirect_output = false;
            return;
        }
        fs_write(redirect_file, text, strlen(text));
        // fs_write(redirect_file, "\n", 1);
        fs_close(redirect_file);
        
        redirect_output = false; // Reset redirection flag
    } else {
        terminal_writestring(text);
        terminal_writestring("\n");
    }
}

static void cmd_graphics(int argc, char** argv) {
    (void)argc;
    (void)argv;
    terminal_writestring("Entering graphics mode (320x200)...\n");
    terminal_writestring("Demo will display for a few seconds.\n");
    graphics_demo();
    // Dont exit graphics mode immediately to give user time to see it
    // for (volatile int i = 0; i < 1000000000; i++);
}

static void cmd_history() {
    if (SHELL_HISTORY_COUNT == 0) {
        terminal_writestring("No commands in history.\n");
        return;
    }

    for (size_t i = 0; i < SHELL_HISTORY_COUNT; i++) {
        terminal_writestring(SHELL_HISTORY[i]);
        terminal_writestring("\n");
    }
    terminal_writestring("\n");
}

static void cmd_clear() {
    terminal_clear();
}

static void cmd_cat(int argc, char** argv) {
    if (argc < 2) {
        terminal_writestring("Usage: cat <file>\n");
        return;
    }

    char* filename = argv[1];
    // Implement file reading and display contents
    file_t* file = fs_open(filename, O_RDONLY);
    if (file == NULL) {
        terminal_writestring("Error opening file.\n");
        return;
    }

    char buffer[256];
    if (fs_read(file, buffer, sizeof(buffer)) > 0) {
        if (redirect_output) {
            file_t* redirect_file = fs_open(redirect_filename, O_CREAT | O_WRONLY);
            if (redirect_file == NULL) {
                terminal_writestring("Error opening redirect file.\n");
                fs_close(file);
                terminal_writestring("\n");
                return;
            }
            fs_write(redirect_file, buffer, strlen(buffer));
            fs_close(redirect_file);
            
            redirect_output = false; // Reset redirection flag
        }
        terminal_writestring(buffer);
    }

    fs_close(file);

    terminal_writestring("\n");
}

static void cmd_touch(int argc, char** argv) {
    if (argc < 2) {
        terminal_writestring("Usage: touch <file name>\n");
        return;
    }

    char* filename = argv[1];
    // Check if file exists already
    file_t* file = fs_open(filename, O_CREAT);
    if (file == NULL) {
        terminal_writestring("Error creating file.\n");
        return;
    }
    
    fs_close(file);
}

static void cmd_ls(UNUSED int argc, UNUSED char** argv) {
    size_t file_count = 0;
    file_t** files = fs_list_files(&file_count);
    char buf[32];
    itoa(file_count, buf, 10);
    terminal_writestring(buf);
    terminal_writestring(" files found:\n");
    if (files == NULL || file_count == 0) {
        terminal_writestring("No files found.\n");
        return;
    }

    for (size_t i = 0; i < file_count; i++) {
        terminal_writestring("file ");
        terminal_writestring(files[i]->name);
        terminal_writestring("\n");
    }
}

static void cmd_exec(int argc, char** argv) {
    if (argc < 2) {
        terminal_writestring("Usage: exec <binary_file>\n");
        return;
    }

    char* filename = argv[1];
    file_t* file = fs_open(filename, O_RDONLY);
    if (file == NULL) {
        terminal_writestring("Error: cannot open file '" );
        terminal_writestring(filename);
        terminal_writestring("'\n");
        return;
    }

    size_t image_size = file->size;
    if (image_size < PROCESS_EXEC_IMAGE_MIN_SIZE ||
        image_size > PROCESS_EXEC_IMAGE_MAX_SIZE) {
        fs_close(file);
        terminal_writestring("Error: unsupported executable image size\n");
        return;
    }

    void* buffer = heap_malloc(image_size);
    if (buffer == NULL) {
        fs_close(file);
        terminal_writestring("Error: not enough memory to load program\n");
        return;
    }

    int bytes_read = fs_read(file, buffer, image_size);
    fs_close(file);

    if (bytes_read != (int)image_size) {
        heap_free(buffer);
        terminal_writestring("Error: cannot read file\n");
        return;
    }

    terminal_writestring("Executing ");
    terminal_writestring(filename);
    terminal_writestring("...\n");

    // Execute the binary
    int result = exec_binary(buffer, (size_t)bytes_read);
    heap_free(buffer);
    
    char result_buf[32];
    terminal_writestring("Process exited with code: ");
    itoa(result, result_buf, 10);
    terminal_writestring(result_buf);
    terminal_writestring("\n");
}

void shell_initialize(void) {

    shell_register_command("help", shell_help, "Display this help message");
    shell_register_command("echo", shell_echo, "Echo or prints out the parameter passed");
    shell_register_command("test", cmd_run_tests, TEST_HELP_STRING_GENERAL);
    shell_register_command("history", cmd_history, "Show command history");
    shell_register_command("clear", cmd_clear, "Clear the terminal screen");
    // shell_register_command("exit", cmd_exit, "Exit the shell");
    shell_register_command("cat", cmd_cat, "Concatenate and display files");
    shell_register_command("touch", cmd_touch, "Create an empty file or updates file timestamps");
    // shell_register_command("rm", cmd_rm, "Remove files");
    shell_register_command("ls", cmd_ls, "List directory contents");
    shell_register_command("exec", cmd_exec, "Run a user program");
    shell_register_command("graphics", cmd_graphics, "Display graphics mode demo");
    shell_register_command("tetris", tetris_main, "Play a game of Tetris");
    // shell_register_command("mkdir", cmd_mkdir, "Create a new directory");
    // shell_register_command("rmdir", cmd_rmdir, "Remove a directory");
    // shell_register_command("cd", cmd_cd, "Change the current directory");
    // shell_register_command("pwd", cmd_pwd, "Print the current working directory");


    terminal_writestring("CHIMP OS SHELL v0.1\n");
    terminal_writestring("Type 'help' for commands\n");
}

void parse_command(char* command_line, int* argc, char** argv) {
    *argc = 0;
    char* current = command_line;
    
    while (*current && *argc < MAX_ARGS) {
        // Skip leading spaces
        while (*current == ' ') {
            current++;
        }
        
        if (*current == '\0') break;
        
        if (*current == '"') {
            // Handle quoted string
            current++;
            argv[*argc] = current;
            (*argc)++;
            
            // Find closing quote
            while (*current && *current != '"') {
                current++;
            }
            
            if (*current == '"') {
                *current = '\0';
                current++;
            }
        } else {
            // Handle unquoted token
            argv[*argc] = current;
            (*argc)++;
            
            // Find next space
            while (*current && *current != ' ') {
                current++;
            }
            
            if (*current == ' ') {
                *current = '\0';
                current++;
            }
        }
    }
}

void shell_process_command(char* command_line) {
    if (command_line[0] == '\0') return;

    SHELL_HISTORY[SHELL_HISTORY_COUNT++] = strdup(command_line);
    if (SHELL_HISTORY_COUNT >= SHELL_HISTORY_SIZE) {
        // Simple history overflow handling: remove oldest command
        heap_free(SHELL_HISTORY[0]);
        for (size_t i = 1; i < SHELL_HISTORY_SIZE; i++) {
            SHELL_HISTORY[i - 1] = SHELL_HISTORY[i];
        }
        SHELL_HISTORY_COUNT--;
    }

    int argc = 0;
    char* argv[MAX_ARGS];

    // check if > redirection is requested
    char* redirect_pos = strchr(command_line, '>');
    redirect_output = (redirect_pos != NULL);
    if (redirect_pos != NULL) {
        *redirect_pos = '\0';
        redirect_pos++;
        while (*redirect_pos == ' ') redirect_pos++;
        strncpy(redirect_filename, redirect_pos, sizeof(redirect_filename) - 1);
        redirect_filename[sizeof(redirect_filename) - 1] = '\0';
    }

    parse_command(command_line, &argc, argv);

    if (argc == 0) return;

    command_node_t* current = command_list.head;
    while (current != NULL) {
        if (strcmp(argv[0], current->name) == 0) {
            current->function(argc, argv);
            return;
        }
        current = current->next;
    }

    // Check if command is a file to be executed
    file_t* file = fs_open(argv[0], O_RDONLY);
    if (file != NULL) {
        // parse name for .sh extension and execute as script
        char* ext = strchr(argv[0], '.');
        if (ext != NULL && strcmp(ext, ".sh") == 0) {
            char buffer[512];
            if (fs_read(file, buffer, sizeof(buffer) - 1) > 0) {
                buffer[sizeof(buffer) - 1] = '\0';
                char* line = strtok(buffer, "\n");
                while (line != NULL) {
                    shell_process_command(line);
                    line = strtok(NULL, "\n");
                }
            }
            fs_close(file);
            return;
        }
        fs_close(file);
        return;
    }

    terminal_writestring("Unknown command: ");
    terminal_writestring(argv[0]);
    terminal_writestring("\n");
}
