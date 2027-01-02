#include "time.h"
#include <stdint.h>
#include "common.h"
#include "process.h"

#define PIT_CHANNEL0 0x40
#define PIT_COMMAND 0x43
#define PIT_FREQUENCY 1193182u
#define TIMER_FREQUENCY 100u
#define PIC1_COMMAND 0x20
#define PIC1_DATA 0x21
#define PIC2_COMMAND 0xa0
#define PIC2_DATA 0xa1

volatile uint64_t timer_ticks = 0;

static inline void io_wait(void)
{
    outb(0x80, 0);
}

void timer_init(void) {
    uint32_t divisor = PIT_FREQUENCY / TIMER_FREQUENCY;
    if (divisor < 1u) {
        divisor = 1u;
    }
    if (divisor > 0xffffu) {
        divisor = 0xffffu;
    }

    /* Remap the PIC so IRQ 0 is at vector 32 instead of vector 8. */
    outb(PIC1_COMMAND, 0x11);
    io_wait();
    outb(PIC1_DATA, 0x20);
    io_wait();
    outb(PIC1_DATA, 0x04);
    io_wait();
    outb(PIC1_DATA, 0x01);
    io_wait();

    outb(PIC2_COMMAND, 0x11);
    io_wait();
    outb(PIC2_DATA, 0x28);
    io_wait();
    outb(PIC2_DATA, 0x02);
    io_wait();
    outb(PIC2_DATA, 0x01);
    io_wait();

    /* Mask all IRQs except the timer until their handlers are installed. */
    outb(PIC1_DATA, 0xfe);
    outb(PIC2_DATA, 0xff);

    outb(PIT_COMMAND, 0x36);
    outb(PIT_CHANNEL0, (uint8_t)(divisor & 0xffu));
    outb(PIT_CHANNEL0, (uint8_t)((divisor >> 8) & 0xffu));

    __asm__ volatile("sti");
}

uint32_t* timer_irq_handler(uint32_t* interrupt_frame)
{
    timer_ticks++;
    outb(PIC1_COMMAND, 0x20);
    return process_schedule_from_interrupt(interrupt_frame);
}

uint64_t timer_get_ticks(void)
{
    uint32_t flags;
    __asm__ volatile("pushfl; popl %0; cli" : "=r"(flags) : : "memory");
    uint64_t ticks = timer_ticks;
    if ((flags & 0x200u) != 0u) {
        __asm__ volatile("sti" : : : "memory");
    }
    return ticks;
}

uint64_t timer_get_ms(void)
{
    return (timer_get_ticks() * 1000u) / TIMER_FREQUENCY;
}

void sleep(uint32_t ms) {
    if (ms == 0u) {
        return;
    }

    uint64_t ticks = ((uint64_t)ms * TIMER_FREQUENCY + 999u) / 1000u;

    uint64_t start = timer_get_ticks();
    __asm__ volatile("sti");
    while ((timer_get_ticks() - start) < ticks) {
        __asm__ volatile("hlt");
    }
}
