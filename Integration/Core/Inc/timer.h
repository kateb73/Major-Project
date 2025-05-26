#ifndef TIMER_H
#define TIMER_H

#include "stm32f3xx.h"  // For TIM2 register access
#include <stdint.h>

/* External variable declaration */
extern volatile uint8_t drink_tray_complete;

/* Function prototypes */

/* Timer initialization - MUST be called before using timing functions */
void Timer_Init(void);

/* Basic timing functions - TIM2-based implementation */
void Custom_SysTick_Init(uint32_t ticks_per_second); // Deprecated - kept for compatibility
uint32_t Custom_GetTick(void);
void Custom_Delay(uint32_t ms);
uint32_t Custom_ElapsedTicks(uint32_t start_tick);
float Custom_ElapsedTime_s(uint32_t start_tick);

/* Movement cycle control functions */
void Timer_StartMovementCycle(void);
void Timer_RestartCurrentCycle(void);
uint8_t Timer_UpdateMovementStatus(void);
uint8_t Timer_GetCycleCount(void);
void Timer_ResetCycles(void);

/* Fail condition functions */
void Timer_TriggerFail(void);
uint8_t Timer_IsInFailState(void);

/* Gain and difficulty functions */
float Timer_GetCurrentGain(void);
float Timer_GetCycleStartGain(uint8_t cycle);
float Timer_GetCycleEndGain(uint8_t cycle);

/* Noise and jerk functions */
float Timer_GetRandomNoise(void);
float Timer_GetNoiseAmplitude(void);
void Timer_UpdateJerkValues(float* jerk_values);

/* Debug function */
void Timer_GetDebugInfo(uint32_t* debug_info);

#endif /* TIMER_H */
