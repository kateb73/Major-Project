#include "timer.h"
#include "stm32f3xx_hal.h"

static void (*user_callback)(void) = 0;

void Timer_Init(uint32_t interval_ms, void (*callback)(void)) {
user_callback = callback;

// Enable TIM2 clock
RCC->APB1ENR |= RCC_APB1ENR_TIM2EN;

// System clock = 48 MHz, APB1 clock = 48 MHz (no divider)
// Prescaler: Divide 48 MHz to 1 MHz (1 us per tick)
TIM2->PSC = 48 - 1;

// ARR: Number of ticks for desired interval (1 MHz * interval_ms / 1000)
TIM2->ARR = (interval_ms * 1000) - 1;

// Enable update interrupt
TIM2->DIER |= TIM_DIER_UIE;

// Enable NVIC for TIM2
NVIC_EnableIRQ(TIM2_IRQn);

// Timer is not started yet; call Timer_Start to enable
}

void Timer_Start(void) {
TIM2->CR1 |= TIM_CR1_CEN;
}

void Timer_Stop(void) {
TIM2->CR1 &= ~TIM_CR1_CEN;
}

void TIM2_IRQHandler(void) {
if (TIM2->SR & TIM_SR_UIF) {
TIM2->SR &= ~TIM_SR_UIF; // Clear interrupt flag
if (user_callback) {
user_callback(); // Call the user-provided callback
}
}
}
