#ifndef __TIMER_H
#define __TIMER_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Custom tick counter updated in SysTick_Handler */
extern volatile uint32_t custom_tick_count;

/**
 * @brief Returns the current custom tick count (in ms)
 */
uint32_t Custom_GetTick(void);

/**
 * @brief Calculates the number of milliseconds elapsed since start_tick
 */
uint32_t Custom_ElapsedTicks(uint32_t start_tick);

/**
 * @brief Delays the program for the given number of milliseconds
 */
void Custom_Delay(uint32_t ms);

/**
 * @brief Initializes TIM3 to trigger an interrupt every interval_ms milliseconds
 * @param interval_ms The interval period in milliseconds
 * @param callback Pointer to function to call on each timer interrupt
 */
void Timer_Init(uint32_t interval_ms, void (*callback)(void));

/**
 * @brief Starts TIM3 interrupt generation
 */
void Timer_Start(void);

/**
 * @brief Stops TIM3
 */
void Timer_Stop(void);

#ifdef __cplusplus
}
#endif

#endif  // __TIMER_H
