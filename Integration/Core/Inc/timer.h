#ifndef TIMER_H
#define TIMER_H

#include <stdint.h>

/* -------------------- Timer Core -------------------- */

// Initializes TIM2 to generate a 1ms tick using 48 MHz clock
void Custom_Timer_Init(void);

// Returns current tick in milliseconds
uint32_t Custom_GetTick(void);

// Delays for the specified number of milliseconds
void Custom_Delay(uint32_t ms);

// Returns elapsed ticks since a start tick
uint32_t Custom_ElapsedTicks(uint32_t start_tick);

// Returns elapsed time in seconds (float)
float Custom_ElapsedTime_s(uint32_t start_tick);


/* -------------------- Movement Control -------------------- */

// Starts a new 10-second movement cycle (if < 3 already run)
void Timer_StartMovementCycle(void);

// Restarts the current movement cycle (used on fail condition)
void Timer_RestartCurrentCycle(void);

// Triggers a fail state (stops movement without advancing)
void Timer_TriggerFail(void);

// Returns 1 if in fail state, 0 otherwise
uint8_t Timer_IsInFailState(void);

// Updates movement status, returns 1 if movement active
uint8_t Timer_UpdateMovementStatus(void);

// Gets the number of completed movement cycles (0-3)
uint8_t Timer_GetCycleCount(void);

// Resets the movement cycle and fail state
void Timer_ResetCycles(void);

// Returns current dynamic gain based on cycle and time
float Timer_GetCurrentGain(void);


/* -------------------- Jitter & Noise -------------------- */

// Returns a pseudo-random float in the range [-1.0, 1.0]
float Timer_GetRandomNoise(void);

// Returns noise amplitude scaled by current gain
float Timer_GetNoiseAmplitude(void);

// Gets gain start for specified cycle (0-2)
float Timer_GetCycleStartGain(uint8_t cycle);

// Gets gain end for specified cycle (0-2)
float Timer_GetCycleEndGain(uint8_t cycle);

// Updates jerk values based on internal cycle/timing
void Timer_UpdateJerkValues(float* jerk_values);


/* -------------------- External Flag -------------------- */

// Indicates if all 3 cycles have completed
extern volatile uint8_t drink_tray_complete;

#endif // TIMER_H
