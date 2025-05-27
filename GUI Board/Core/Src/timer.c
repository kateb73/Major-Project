#include "stm32f303xc.h"
#include "timer.h"
#include "stdint.h"

volatile uint32_t custom_tick_count = 0;

void Custom_SysTick_Init(uint32_t ticks_per_second)
{
    /* Note: We're not configuring SysTick directly here since it's
       already configured by HAL. This function is kept for compatibility. */

    /* Reset the tick counter */
    custom_tick_count = 0;
}

/**
  * @brief  Get current tick count using custom counter
  * @retval Current tick value
  */
uint32_t Custom_GetTick(void)
{
    return custom_tick_count;
}

/**
  * @brief  Delay for specified number of milliseconds
  * @param  ms: Number of milliseconds to delay
  * @retval None
  */

uint32_t Custom_ElapsedTicks(uint32_t start_tick)
{
    uint32_t current = Custom_GetTick();

    /* Handle counter overflow */
    if (current >= start_tick) {
        return current - start_tick;
    } else {
        return (UINT32_MAX - start_tick) + current + 1;
    }
}

void Custom_Delay(uint32_t ms)
{
    uint32_t start = Custom_GetTick();

    while (Custom_ElapsedTicks(start) < ms) {
        /* Wait */
    }
}

/**
  * @brief  Calculate elapsed ticks since a starting tick
  * @param  start_tick: The starting tick value
  * @retval Number of elapsed ticks
  */


void timer_init(void) {
    // Enable TIM2 clock
    RCC->APB1ENR |= RCC_APB1ENR_TIM2EN;

    // Set prescaler to get 1 MHz timer tick period (1 tick every µs)
    TIM2->PSC = 48 - 1;

    // ensure timer turned off
    TIM2->CR1 &= ~TIM_CR1_CEN;
}

void delay_ms(uint32_t ms) {
    // Set auto-reload value
    TIM2->ARR = ms * 1000 - 1;

    // clear counter
    TIM2->CNT = 0;

    // turn timer on
    TIM2->CR1 |= TIM_CR1_CEN;

    // wait for update event
    while (!(TIM2->SR & TIM_SR_UIF)) {}

    // Clear update flag
    TIM2->SR &= ~TIM_SR_UIF;

    // Stop timer
    TIM2->CR1 &= ~TIM_CR1_CEN;
}
