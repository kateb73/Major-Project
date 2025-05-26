#include <stdint.h>

/* Custom tick counter - already incremented in the existing SysTick_Handler */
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
