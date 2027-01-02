#ifndef TIME_H
#define TIME_H

#include <stdint.h>

extern volatile uint64_t timer_ticks;

void timer_init(void);
uint32_t* timer_irq_handler(uint32_t* interrupt_frame);
uint64_t timer_get_ticks(void);
uint64_t timer_get_ms(void);
void sleep(uint32_t ms);

#endif
