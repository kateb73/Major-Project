#include "timer.h"
#include "stm32f3xx_hal.h"

static void (*user_callback)(void) = 0;

void Timer_Init(uint32_t interval_ms, void (*callback)(void)) {
user_callback = callback;

// Enable TIM3 clock instead of TIM2
RCC->APB1ENR |= RCC_APB1ENR_TIM3EN;

// Configure TIM3 for 1 MHz counting and interval_ms timeout
TIM3->PSC  = 48 - 1;                           // 48 MHz → 1 MHz
TIM3->ARR  = (interval_ms * 1000) - 1;         // ticks per ms
TIM3->DIER |= TIM_DIER_UIE;                    // update interrupt
NVIC_SetPriority(TIM3_IRQn, 3);
NVIC_EnableIRQ(TIM3_IRQn);
// Timer is not started yet; call Timer_Start to enable
}

void Timer_Start(void) {
  TIM3->CR1 |= TIM_CR1_CEN;  // start TIM3
}

void Timer_Stop(void) {
  TIM3->CR1 &= ~TIM_CR1_CEN; // stop TIM3
}

void TIM3_IRQHandler(void) {
  if (TIM3->SR & TIM_SR_UIF) {
    TIM3->SR &= ~TIM_SR_UIF; // clear update interrupt

if (user_callback) {
user_callback(); // Call the user-provided callback
}
}
}
