#ifndef __TIMER_H
#define __TIMER_H

#ifdef __cplusplus
extern "C" {
#endif

#include "stm32f3xx.h"

/* Function prototypes */
void Custom_SysTick_Init(uint32_t ticks_per_second);
uint32_t Custom_GetTick(void);
void Custom_Delay(uint32_t ms);
uint32_t Custom_ElapsedTicks(uint32_t start_tick);
float Custom_ElapsedTime_s(uint32_t start_tick);

/* External tick counter - we'll use the HAL uwTick instead of creating our own */
extern volatile uint32_t uwTick;

#ifdef __cplusplus
}
#endif

#endif /* __TIMER_H */
