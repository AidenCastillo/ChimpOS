#ifndef COMMON_H
#define COMMON_H

#define UNUSED __attribute__((unused))

static uint64_t next_random_state = 1;

/* I/O port helper functions */
static inline void outb(uint16_t port, uint8_t value)
{
    __asm__ volatile("outb %0, %1" : : "a"(value), "Nd"(port));
}

static inline int random() {
    next_random_state = (1103515245 * next_random_state + 12345) & 0x7fffffff; // Linear congruential generator
    return next_random_state;
}

#endif
