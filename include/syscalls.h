#ifndef SYSCALLS_H
#define SYSCALLS_H

#define SYSCALL_EXIT 0x1
#define SYSCALL_FORK 0x2
#define SYSCALL_READ 0x3
#define SYSCALL_WRITE 0x4
#define SYSCALL_OPEN 0x5
#define SYSCALL_NANOSLEEP 0xa2

#include <stdint.h>

typedef struct {
    uint32_t ds;                  // Data segment selector
    uint32_t edi, esi, ebp, esp, ebx, edx, ecx, eax; // Pushed by pusha.
    uint32_t int_no, err_code;    // Interrupt number and error code (if applicable)
    uint32_t eip, cs, eflags, useresp, ss; // Pushed by the processor automatically.
} registers_t;

static inline int syscall_write(const char* str) {
    int ret;
    __asm__ __volatile__ (
        "int $0x80"
        : "=a" (ret)
        : "a" (SYSCALL_WRITE), "b" (str)
        : "memory"
    );
    return ret;
}

static inline int syscall_write_int(int32_t value) {
    char buffer[12];
    int i = 11;
    buffer[i] = '\0';

    // Handle INT32_MIN safely without signed overflow
    uint32_t uval = (value < 0) ? (0u - (uint32_t)value) : (uint32_t)value;

    do {
        buffer[--i] = (char)('0' + (uval % 10u));
        uval /= 10u;
    } while (uval > 0);

    if (value < 0) {
        buffer[--i] = '-';
    }

    return syscall_write(&buffer[i]);
}

static inline void syscall_exit(int status) {
    __asm__ __volatile__ (
        "int $0x80"
        :
        : "a" (SYSCALL_EXIT), "b" (status)
        : "memory"
    );
}

static inline void syscall_nanosleep(uint32_t seconds, uint32_t nanoseconds) {
    __asm__ __volatile__ (
        "int $0x80"
        :
        : "a" (SYSCALL_NANOSLEEP), "b" (seconds), "c" (nanoseconds)
        : "memory"
    );
}

void syscall_handler(registers_t* regs);

#endif
