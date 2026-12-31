#ifndef TIME_H
#define TIME_H

#include <stdint.h>
volatile uint64_t timer_ticks = 0;

void timer_init(void);
void sleep(uint32_t ms);


// void irq0_handler(registers_t* regs)
// {
//     timer_ticks++;

//     outb(0x20, 0x20);  // EOI
// }

#endif
