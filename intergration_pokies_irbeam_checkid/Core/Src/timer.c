
#include "timer.h"
#include "stm32f3xx_hal.h"

volatile uint32_t custom_tick_count = 0;

/* --- Basic Delay API for Pokies --- */
uint32_t Custom_GetTick(void) {
    return custom_tick_count;
}

uint32_t Custom_ElapsedTicks(uint32_t start_tick) {
    uint32_t current = Custom_GetTick();
    return (current >= start_tick) ? (current - start_tick)
                                   : (UINT32_MAX - start_tick + current + 1);
}

void Custom_Delay(uint32_t ms) {
    uint32_t start = Custom_GetTick();
    while (Custom_ElapsedTicks(start) < ms) {
        // wait
    }
}

/* --- Optional TIM3-Based Interval Timer for LED Flashing --- */
static void (*user_callback)(void) = 0;

void Timer_Init(uint32_t interval_ms, void (*callback)(void)) {
    user_callback = callback;

    RCC->APB1ENR |= RCC_APB1ENR_TIM3EN;
    TIM3->PSC  = 48 - 1;
    TIM3->ARR  = (interval_ms * 1000) - 1;
    TIM3->DIER |= TIM_DIER_UIE;

    NVIC_SetPriority(TIM3_IRQn, 3);
    NVIC_EnableIRQ(TIM3_IRQn);
}

void Timer_Start(void) {
    TIM3->CR1 |= TIM_CR1_CEN;
}

void Timer_Stop(void) {
    TIM3->CR1 &= ~TIM_CR1_CEN;
}

void TIM3_IRQHandler(void) {
    if (TIM3->SR & TIM_SR_UIF) {
        TIM3->SR &= ~TIM_SR_UIF;
        if (user_callback) user_callback();
    }
}
