#include "timer.h"

/**
  * @brief  Initialize the SysTick with given frequency using HAL's SysTick handler
  * @param  ticks_per_second: How many ticks per second
  *         (typically use 1000 for millisecond resolution)
  * @retval None
  */
void Custom_SysTick_Init(uint32_t ticks_per_second)
{
    /* Calculate ticks per system clock tick */
    uint32_t system_clock = SystemCoreClock;
    uint32_t ticks = system_clock / ticks_per_second;

    /* Set reload register */
    SysTick->LOAD = ticks - 1;

    /* Set priority for SysTick interrupt */
    NVIC_SetPriority(SysTick_IRQn, (1<<__NVIC_PRIO_BITS) - 1);

    /* Set the current value to 0 */
    SysTick->VAL = 0;

    /* Enable SysTick IRQ and SysTick Timer */
    SysTick->CTRL = SysTick_CTRL_CLKSOURCE_Msk |
                   SysTick_CTRL_TICKINT_Msk   |
                   SysTick_CTRL_ENABLE_Msk;
}

/**
  * @brief  Get current tick count using HAL's uwTick
  * @retval Current tick value
  */
uint32_t Custom_GetTick(void)
{
    return uwTick;
}

/**
  * @brief  Delay for specified number of milliseconds
  * @param  ms: Number of milliseconds to delay
  * @retval None
  */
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

/**
  * @brief  Calculate elapsed time in seconds since a starting tick
  * @param  start_tick: The starting tick value
  * @retval Elapsed time in seconds (as float)
  */
float Custom_ElapsedTime_s(uint32_t start_tick)
{
    return (float)Custom_ElapsedTicks(start_tick) / 1000.0f;
}
