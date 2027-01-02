#ifndef PROCESS_H
#define PROCESS_H

#include <stdint.h>
#include <stddef.h>

#define PROCESS_EXEC_IMAGE_MAGIC 0x55494d47u
#define PROCESS_EXEC_ENTRY_OFFSET 4u
#define PROCESS_EXEC_IMAGE_MIN_SIZE 4096u
#define PROCESS_EXEC_IMAGE_MAX_SIZE (2u * 4096u)
#define PROCESS_EXEC_ELF_MAX_SIZE (64u * 1024u)
#define PROCESS_KERNEL_STACK_SIZE 8192u

typedef enum {
    PROCESS_NEW = 0,
    PROCESS_READY,
    PROCESS_RUNNING,
    PROCESS_BLOCKED,
    PROCESS_TERMINATED
} process_state_t;

typedef struct process_t {
    uint32_t pid;
    uint32_t priority;
    struct process_t* parent; // Pointer to the parent process
    struct process_t* children; // Pointer to the list of child processes
    struct process_t* sibling;
    struct process_t* next;
    volatile process_state_t state;
    void (*function)(void); // Function to execute
    uint32_t saved_kernel_esp;
    void* kernel_stack;
    int flag;
    int err;
} process_t;

process_t* process_init(void); // Initialize process management
process_t* process_create_on_node(process_t* parent, uint32_t priority, void (*entry_point)(void)); // Create a new process
int process_destroy(uint32_t pid);
void process_schedule(void);
int process_block_current(void);
uint32_t* process_yield_handler(uint32_t* interrupt_frame);
uint32_t* process_schedule_from_interrupt(uint32_t* interrupt_frame);
process_t* process_get_current(void); // Get the currently running process
int process_wake(process_t* process);
int exec_binary(const void* binary_code, size_t size); // Execute an ELF32 or fixed-layout user image

#endif // PROCESS_H
