
#ifndef TIMER_H
#define TIMER_H

#include "main.h"  // For STM32 register definitions
#include <stdint.h>
#include "stm32f3xx.h"
/* Custom tick functions */
void Custom_SysTick_Init(uint32_t ticks_per_second);
uint32_t Custom_GetTick(void);
void Custom_Delay(uint32_t ms);
uint32_t Custom_ElapsedTicks(uint32_t start_tick);
float Custom_ElapsedTime_s(uint32_t start_tick);

/* Movement cycle control functions */
void Timer_StartMovementCycle(void);
uint8_t Timer_UpdateMovementStatus(void);
uint8_t Timer_GetCycleCount(void);
void Timer_ResetCycles(void);

/* Gain and noise functions */
float Timer_GetCurrentGain(void);
float Timer_GetRandomNoise(void);
float Timer_GetNoiseAmplitude(void);
float Timer_GetCycleStartGain(uint8_t cycle);
float Timer_GetCycleEndGain(uint8_t cycle);

/* Jerk and movement functions */
void Timer_UpdateJerkValues(float* jerk_values);
void Timer_StopMovement(void);

/* *** NEW: Interrupt-driven fail button functions *** */
void Timer_InitFailButtonInterrupt(void);
uint8_t Timer_CheckFailButtonInterrupt(void);
void Timer_HandleLevelFailure(void);

/* Interrupt handler declaration */
void EXTI2_3_IRQHandler(void);

/* External variables */
extern volatile uint8_t drink_tray_complete;
extern volatile uint32_t custom_tick_count;

#endif /* TIMER_H */
