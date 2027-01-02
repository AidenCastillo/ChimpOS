#include <stddef.h>
#include <stdint.h>
#include "memory.h"
#include "privilege.h"
#include "process.h"

typedef struct {
    uint32_t gs;
    uint32_t fs;
    uint32_t es;
    uint32_t ds;
    uint32_t edi;
    uint32_t esi;
    uint32_t ebp;
    uint32_t esp;
    uint32_t ebx;
    uint32_t edx;
    uint32_t ecx;
    uint32_t eax;
    uint32_t vector;
    uint32_t error_code;
    uint32_t eip;
    uint32_t cs;
    uint32_t eflags;
} process_interrupt_frame_t;

static process_t* volatile current_process;
static process_t* process_list;
static process_t* process_list_tail;
static uint32_t next_pid = 1u;

extern void process_bootstrap(void);

static uint32_t irq_save(void)
{
    uint32_t flags;
    __asm__ volatile("pushfl; popl %0; cli" : "=r"(flags) : : "memory");
    return flags;
}

static void irq_restore(uint32_t flags)
{
    if ((flags & 0x200u) != 0u) {
        __asm__ volatile("sti" : : : "memory");
    }
}

static void initialize_context(process_t* process)
{
    uintptr_t stack_top = (uintptr_t)process->kernel_stack +
        PROCESS_KERNEL_STACK_SIZE;
    stack_top &= ~(uintptr_t)0x0fu;

    process_interrupt_frame_t* frame =
        (process_interrupt_frame_t*)(stack_top - sizeof(*frame));
    memset(frame, 0, sizeof(*frame));
    frame->gs = 0x10u;
    frame->fs = 0x10u;
    frame->es = 0x10u;
    frame->ds = 0x10u;
    frame->vector = 0x81u;
    frame->eip = (uint32_t)(uintptr_t)process_bootstrap;
    frame->cs = 0x08u;
    frame->eflags = 0x202u;
    process->saved_kernel_esp = (uint32_t)(uintptr_t)frame;
}

process_t* process_init(void)
{
    if (current_process != NULL) {
        return current_process;
    }

    process_t* bootstrap = (process_t*)heap_malloc(sizeof(*bootstrap));
    if (bootstrap == NULL) {
        return NULL;
    }
    memset(bootstrap, 0, sizeof(*bootstrap));
    bootstrap->state = PROCESS_RUNNING;
    process_list = bootstrap;
    process_list_tail = bootstrap;
    current_process = bootstrap;
    return bootstrap;
}

process_t* process_create_on_node(process_t* parent, uint32_t priority,
    void (*entry_point)(void))
{
    if (entry_point == NULL) {
        return NULL;
    }

    uint32_t flags = irq_save();
    if (process_list == NULL ||
        (parent != NULL && parent->state == PROCESS_TERMINATED)) {
        irq_restore(flags);
        return NULL;
    }

    process_t* process = (process_t*)heap_malloc(sizeof(*process));
    if (process == NULL) {
        irq_restore(flags);
        return NULL;
    }
    memset(process, 0, sizeof(*process));

    process->kernel_stack = heap_malloc(PROCESS_KERNEL_STACK_SIZE);
    if (process->kernel_stack == NULL) {
        heap_free(process);
        irq_restore(flags);
        return NULL;
    }

    process->pid = next_pid++;
    process->priority = priority;
    process->parent = parent;
    process->function = entry_point;
    process->state = PROCESS_READY;
    initialize_context(process);

    if (parent != NULL) {
        process->sibling = parent->children;
        parent->children = process;
    }
    process_list_tail->next = process;
    process_list_tail = process;

    irq_restore(flags);
    return process;
}

int process_destroy(uint32_t pid)
{
    uint32_t flags = irq_save();
    process_t* process = process_list;
    while (process != NULL && process->pid != pid) {
        process = process->next;
    }

    if (process == NULL || process == current_process || pid == 0u ||
        process->state == PROCESS_RUNNING) {
        irq_restore(flags);
        return -1;
    }

    process_t** list_link = &process_list;
    while (*list_link != process) {
        list_link = &(*list_link)->next;
    }
    *list_link = process->next;
    if (process_list_tail == process) {
        process_list_tail = process_list;
        while (process_list_tail != NULL && process_list_tail->next != NULL) {
            process_list_tail = process_list_tail->next;
        }
    }

    if (process->parent != NULL) {
        process_t** sibling_link = &process->parent->children;
        while (*sibling_link != NULL && *sibling_link != process) {
            sibling_link = &(*sibling_link)->sibling;
        }
        if (*sibling_link == process) {
            *sibling_link = process->sibling;
        }
    }
    for (process_t* child = process->children; child != NULL;
        child = child->sibling) {
        child->parent = NULL;
    }

    heap_free(process->kernel_stack);
    heap_free(process);
    irq_restore(flags);
    return 0;
}

uint32_t* process_schedule_from_interrupt(uint32_t* interrupt_frame)
{
    if (interrupt_frame == NULL || current_process == NULL ||
        (interrupt_frame[15] & 0x3u) != 0u) {
        return interrupt_frame;
    }

    current_process->saved_kernel_esp = (uint32_t)(uintptr_t)interrupt_frame;
    if (current_process->state == PROCESS_RUNNING) {
        current_process->state = PROCESS_READY;
    }

    process_t* candidate = current_process->next;
    if (candidate == NULL) {
        candidate = process_list;
    }
    while (candidate != current_process) {
        if (candidate->state == PROCESS_READY) {
            break;
        }
        candidate = candidate->next;
        if (candidate == NULL) {
            candidate = process_list;
        }
    }

    if (candidate == current_process &&
        current_process->state == PROCESS_READY) {
        candidate = current_process;
    }
    if (candidate->state == PROCESS_READY) {
        candidate->state = PROCESS_RUNNING;
        current_process = candidate;
    }

    return (uint32_t*)(uintptr_t)current_process->saved_kernel_esp;
}

uint32_t* process_yield_handler(uint32_t* interrupt_frame)
{
    return process_schedule_from_interrupt(interrupt_frame);
}

void process_schedule(void)
{
    __asm__ volatile("int $0x81" : : : "memory");
}

int process_block_current(void)
{
    uint32_t flags = irq_save();
    if (current_process == NULL || current_process->state != PROCESS_RUNNING) {
        irq_restore(flags);
        return -1;
    }

    process_t* candidate = process_list;
    while (candidate != NULL &&
        (candidate == current_process || candidate->state != PROCESS_READY)) {
        candidate = candidate->next;
    }
    if (candidate == NULL) {
        irq_restore(flags);
        return -1;
    }

    current_process->state = PROCESS_BLOCKED;
    __asm__ volatile("int $0x81" : : : "memory");
    irq_restore(flags);
    return 0;
}

int process_wake(process_t* process)
{
    if (process == NULL) {
        return -1;
    }

    uint32_t flags = irq_save();
    if (process->state != PROCESS_BLOCKED) {
        irq_restore(flags);
        return -1;
    }
    process->state = PROCESS_READY;
    irq_restore(flags);
    return 0;
}

process_t* process_get_current(void)
{
    return current_process;
}

void process_run_current(void)
{
    process_t* process = current_process;
    if (process != NULL && process->function != NULL) {
        process->function();
        process->state = PROCESS_TERMINATED;
    }
    for (;;) {
        process_schedule();
    }
}

int exec_binary(const void* binary_code, size_t size)
{
    if (binary_code != NULL && size >= 4u) {
        const uint8_t* bytes = (const uint8_t*)binary_code;
        if (bytes[0] == 0x7fu && bytes[1] == 'E' &&
            bytes[2] == 'L' && bytes[3] == 'F') {
            return exec_user_elf(binary_code, size);
        }
    }
    return exec_user_binary(binary_code, size);
}
