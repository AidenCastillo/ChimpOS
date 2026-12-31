#include "time.h"
#include <stdint.h> 
#include <stdbool.h>
#include "common.h"

void timer_init(void) {
    uint32_t divisor = 1193180 / 100;

    outb(0x43, 0x36);

    outb(0x40, divisor & 0xFF);
    outb(0x40, (divisor >> 8) & 0xFF);
}

void sleep(uint32_t ms) {
    uint32_t ticks = (ms * 100) / 1000;

    for (uint32_t i = 0; i < ticks; i++) {
        __asm__ volatile("hlt");
    }
}
