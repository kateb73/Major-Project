#ifndef __TIMER_H
#define __TIMER_H

#ifdef __cplusplus
extern "C" {
#endif

#include "stm32f3xx.h"

/* Function prototypes for basic timing */
void Custom_SysTick_Init(uint32_t ticks_per_second);
uint32_t Custom_GetTick(void);
void Custom_Delay(uint32_t ms);
uint32_t Custom_ElapsedTicks(uint32_t start_tick);
float Custom_ElapsedTime_s(uint32_t start_tick);

/* Movement cycle control */
extern volatile uint8_t drink_tray_complete;  // Global flag indicating 3 cycles completed
void Timer_StartMovementCycle(void);
uint8_t Timer_UpdateMovementStatus(void);
uint8_t Timer_GetCycleCount(void);
void Timer_ResetCycles(void);
void Timer_UpdateJerkValues(float* jerk_values);
void Timer_StopMovement(void);
extern volatile uint32_t custom_tick_count;

/* Gain control and access */
float Timer_GetCurrentGain(void);
float Timer_GetRandomNoise(void);
float Timer_GetNoiseAmplitude(void);
float Timer_GetCycleStartGain(uint8_t cycle);  // New function to get start gain
float Timer_GetCycleEndGain(uint8_t cycle);    // New function to get end gain


/* External tick counter - we'll use the HAL uwTick */
extern volatile uint32_t uwTick;

#ifdef __cplusplus
}
#endif

#endif /* __TIMER_H */
