
#ifndef TIMER_H
#define TIMER_H

#include "main.h"  // For STM32 register definitions
#include <stdint.h>
#include "stm32f3xx.h"
/* Custom tick functions */
void Custom_Delay(uint32_t ms);

uint32_t Custom_GetTick(void);

extern volatile uint32_t custom_tick_count;

#endif /* TIMER_H */
