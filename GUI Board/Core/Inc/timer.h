#ifndef TIMER_H
#define TIMER_H

#include <stdint.h>
#include "timer.h"

extern volatile uint32_t custom_tick_count;

/* Custom tick functions */
void Custom_SysTick_Init(uint32_t ticks_per_second);
uint32_t Custom_GetTick(void);
uint32_t Custom_ElapsedTicks(uint32_t start_tick);
void Custom_Delay(uint32_t ms);
void timer_init(void);
void delay_ms(uint32_t ms);

#endif
