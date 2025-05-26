#include "timer.h"

/* Movement cycle control variables */
static volatile uint32_t movement_start_time = 0;
static volatile uint8_t movement_active = 0;
static volatile uint8_t cycle_count = 0;
volatile uint8_t drink_tray_complete = 0;

/* Fail condition variables */
static volatile uint8_t fail_state = 0;

static uint8_t jerk_active = 0;
static uint32_t jerk_start_time = 0;
static float current_jerk_amp_x = 0.0f;
static float current_jerk_amp_y = 0.0f;
static float current_jerk_amp_z = 0.0f;

/* Gain parameters for each cycle */
typedef struct {
    float start_gain;  // Gain at the start of the cycle (in decimal: 0.0 - 1.0)
    float end_gain;    // Gain at the end of the cycle (in decimal: 0.0 - 1.0)
} CycleGainConfig;

/* Random number generator state */
static uint32_t random_seed = 0x12345678;

/* Gain configuration for each cycle */
static const CycleGainConfig cycle_gains[3] = {
    {0.0f, 0.2f},  // Cycle 1: 0% to 20% gain
    {0.2f, 0.4f},  // Cycle 2: 20% to 40% gain
    {0.4f, 0.6f}   // Cycle 3: 40% to 60% gain
};

/**
  * @brief  Initialize SysTick with given frequency using HAL's SysTick handler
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

/**
  * @brief  Start a new movement cycle
  * @retval None
  */
void Timer_StartMovementCycle(void)
{
    /* Only start if we haven't completed all 3 cycles */
    if (cycle_count < 3 && !movement_active) {
        movement_start_time = Custom_GetTick();
        movement_active = 1;
        fail_state = 0; // Clear fail state when starting a new cycle
    }
}

/**
  * @brief  Restart the current cycle (used after fail condition)
  * @retval None
  */
void Timer_RestartCurrentCycle(void)
{
    /* Only restart if we're in a fail state and haven't completed all cycles */
    if (fail_state && cycle_count < 3) {
        movement_start_time = Custom_GetTick();
        movement_active = 1;
        fail_state = 0; // Clear fail state
    }
}

/**
  * @brief  Trigger a fail condition - stops current cycle without advancing
  * @retval None
  */
void Timer_TriggerFail(void)
{
    /* Stop current movement and enter fail state */
    movement_active = 0;
    fail_state = 1;
}

/**
  * @brief  Check if system is in fail state
  * @retval 1 if in fail state, 0 if not
  */
uint8_t Timer_IsInFailState(void)
{
    return fail_state;
}

/**
  * @brief  Update movement status based on elapsed time
  * @retval 1 if movement is active, 0 if inactive
  */
uint8_t Timer_UpdateMovementStatus(void)
{
    /* If in fail state, movement is not active */
    if (fail_state) {
        return 0;
    }

    /* If movement is active, check if 10 seconds have elapsed */
    if (movement_active) {
        if (Custom_ElapsedTicks(movement_start_time) >= 10000) {  // 10 seconds = 10000 ms
            movement_active = 0;
            cycle_count++;

            /* Check if we've completed all 3 cycles */
            if (cycle_count >= 3) {
                drink_tray_complete = 1;
            }
        }
    }

    return movement_active;
}

/**
  * @brief  Get the current cycle count
  * @retval Number of completed cycles (0-3)
  */
uint8_t Timer_GetCycleCount(void)
{
    return cycle_count;
}

/**
  * @brief  Reset cycle counter and status
  * @retval None
  */
void Timer_ResetCycles(void)
{
    movement_active = 0;
    cycle_count = 0;
    drink_tray_complete = 0;
    fail_state = 0;
}

/**
  * @brief  Calculate and return the current gain based on elapsed time in cycle
  * @retval Current gain value (between start_gain and end_gain for current cycle)
  */
float Timer_GetCurrentGain(void)
{
    float elapsed_time;
    float cycle_progress;
    float current_gain;
    uint8_t current_cycle;

    /* If movement is not active or in fail state, return the starting gain of current cycle */
    if (!movement_active || fail_state) {
        current_cycle = (cycle_count < 3) ? cycle_count : 2;
        return cycle_gains[current_cycle].start_gain;
    }

    /* Calculate elapsed time in seconds (capped at 10s) */
    elapsed_time = (float)Custom_ElapsedTicks(movement_start_time) / 1000.0f;
    if (elapsed_time > 10.0f) elapsed_time = 10.0f;

    /* Calculate progress as a fraction (0.0 to 1.0) */
    cycle_progress = elapsed_time / 10.0f;

    /* Get current cycle parameters */
    current_cycle = (cycle_count < 3) ? cycle_count : 2;

    /* Calculate current gain using linear interpolation */
    current_gain = cycle_gains[current_cycle].start_gain +
                  (cycle_gains[current_cycle].end_gain - cycle_gains[current_cycle].start_gain) *
                  cycle_progress;

    return current_gain;
}


/**
  * @brief  Generate a pseudo-random number using Linear Congruential Generator
  * @retval Random number between -1.0 and 1.0
  */
float Timer_GetRandomNoise(void)
{
    /* Simple Linear Congruential Generator */
    random_seed = (random_seed * 1664525 + 1013904223) % 0xFFFFFFFF;

    /* Convert to float in range -1.0 to 1.0 */
    return ((float)random_seed / (float)0xFFFFFFFF) * 2.0f - 1.0f;
}

/**
  * @brief  Get noise amplitude based on current gain level
  * @retval Noise amplitude (0.0 to max_noise_amplitude)
  */

float Timer_GetNoiseAmplitude(void)
{
    /* Maximum noise in degrees/second - increased from 3.0f */
    const float max_noise_amplitude = 5.0f;

    /* Get current gain value (0.0 to 0.6) */
    float current_gain = Timer_GetCurrentGain();

    /* Scale noise based on gain - more gain = more noise */
    /* We'll use gain^2 for a more noticeable effect at higher gains */
    return max_noise_amplitude * (current_gain * current_gain / 0.36f);
}

float Timer_GetCycleStartGain(uint8_t cycle)
{
    /* Make sure cycle is within valid range */
    if (cycle >= 3) {
        cycle = 2;
    }

    return cycle_gains[cycle].start_gain;
}

/**
  * @brief  Get the end gain for a specific cycle
  * @param  cycle: Cycle number (0-2)
  * @retval End gain value for the specified cycle
  */
float Timer_GetCycleEndGain(uint8_t cycle)
{
    /* Make sure cycle is within valid range */
    if (cycle >= 3) {
        cycle = 2;
    }

    return cycle_gains[cycle].end_gain;
}

void Timer_UpdateJerkValues(float* jerk_values)
{
    uint32_t current_time = Custom_GetTick();
    uint8_t current_cycle = (cycle_count < 3) ? cycle_count : 2;

    /* Initialize jerk_values */
    jerk_values[0] = 0.0f;
    jerk_values[1] = 0.0f;
    jerk_values[2] = 0.0f;

    /* If movement isn't active or in fail state, no jerks */
    if (!movement_active || fail_state) {
        jerk_active = 0;
        return;
    }

    /* Set jerk parameters based on current cycle */
    uint32_t jerk_duration = 150 + (current_cycle * 50);     /* 150-250ms */
    uint32_t jerk_frequency = 2000 - (current_cycle * 600);  /* 2000-800ms */
    float max_jerk_amplitude = 10.0f + (current_cycle * 10.0f); /* 10-30 deg/s */

    /* If jerk is active, check if it should end */
    if (jerk_active) {
        if (Custom_ElapsedTicks(jerk_start_time) >= jerk_duration) {
            jerk_active = 0;
        } else {
            /* Continue the current jerk, apply some decay */
            float progress = (float)Custom_ElapsedTicks(jerk_start_time) / (float)jerk_duration;
            float decay = 1.0f - (progress * 0.5f); /* Gentle decay to 50% over duration */

            jerk_values[0] = current_jerk_amp_x * decay;
            jerk_values[1] = current_jerk_amp_y * decay;
            jerk_values[2] = current_jerk_amp_z * decay;
            return;
        }
    }

    /* Check if it's time to start a new jerk */
    if (!jerk_active) {
        /* Random chance based on jerk frequency */
        if ((current_time % jerk_frequency) < 20) {
            jerk_active = 1;
            jerk_start_time = current_time;

            /* Random jerk amplitude - stronger in higher cycles */
            float jerk_strength = max_jerk_amplitude * (0.7f + ((float)random_seed / UINT32_MAX) * 0.6f);

            /* Set random jerk values with direction bias - often jerks in the same direction */
            /* X-axis (roll) - less jerky */
            current_jerk_amp_x = Timer_GetRandomNoise() * jerk_strength * 0.5f;

            /* Y-axis (tilt) - medium jerks */
            current_jerk_amp_y = Timer_GetRandomNoise() * jerk_strength;

            /* Z-axis (pan) - strongest jerks */
            current_jerk_amp_z = Timer_GetRandomNoise() * jerk_strength * 1.5f;

            /* Apply the new jerk */
            jerk_values[0] = current_jerk_amp_x;
            jerk_values[1] = current_jerk_amp_y;
            jerk_values[2] = current_jerk_amp_z;
        }
    }
}



/*LDR
 * light on - 1.26 kohms
 * light off - 10.8 kohms
 *
 */
