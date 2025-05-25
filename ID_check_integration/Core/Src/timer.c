#include "stm32f303xc.h"
#include "timer.h"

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
