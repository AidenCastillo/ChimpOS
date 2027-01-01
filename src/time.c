#include "time.h"
#include <stdint.h> 
#include "common.h"

#define PIT_CHANNEL0 0x40
#define PIT_COMMAND 0x43
#define PIT_FREQUENCY 1193182u
#define TIMER_FREQUENCY 100u
#define PIC1_COMMAND 0x20
#define PIC1_DATA 0x21
#define PIC2_COMMAND 0xa0
#define PIC2_DATA 0xa1

volatile uint64_t timer_ticks = 0;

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
    outb(PIC1_DATA, 0x20);
    outb(PIC1_DATA, 0x04);
    outb(PIC1_DATA, 0x01);

    outb(PIC2_COMMAND, 0x11);
    outb(PIC2_DATA, 0x28);
    outb(PIC2_DATA, 0x02);
    outb(PIC2_DATA, 0x01);

    /* Mask all IRQs except the timer until their handlers are installed. */
    outb(PIC1_DATA, 0xfe);
    outb(PIC2_DATA, 0xff);

    outb(PIT_COMMAND, 0x36);
    outb(PIT_CHANNEL0, (uint8_t)(divisor & 0xffu));
    outb(PIT_CHANNEL0, (uint8_t)((divisor >> 8) & 0xffu));

    __asm__ volatile("sti");
}

void timer_irq_handler(void)
{
    timer_ticks++;
    outb(PIC1_COMMAND, 0x20);
}

uint64_t timer_get_ticks(void)
{
    return timer_ticks;
}

uint64_t timer_get_ms(void)
{
    return (timer_ticks * 1000u) / TIMER_FREQUENCY;
}

void sleep(uint32_t ms) {
    if (ms == 0u) {
        return;
    }

    uint64_t ticks = ((uint64_t)ms * TIMER_FREQUENCY + 999u) / 1000u;

    uint64_t start = timer_ticks;
    __asm__ volatile("sti");
    while ((timer_ticks - start) < ticks) {
        __asm__ volatile("hlt");
    }
}
