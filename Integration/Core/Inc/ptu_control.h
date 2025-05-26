#ifndef PTU_CONTROL_H
#define PTU_CONTROL_H

#include "stm32f3xx_hal.h"
#include <stdint.h>

/* External variable declarations */
extern volatile uint8_t drink_tray_complete;

/* Global variable declarations */
extern volatile uint8_t g_ptu_movement_enabled;
extern volatile uint8_t g_ptu_movement_active;

/* Function prototypes */

/**
 * @brief Initialize PTU control system
 * @retval None
 */
void PTU_Init(void);

/**
 * @brief Enable PTU movement control
 * @retval None
 */
void PTU_EnableMovement(void);

/**
 * @brief Disable PTU movement control
 * @retval None
 */
void PTU_DisableMovement(void);

/**
 * @brief Check if PTU movement is enabled
 * @retval 1 if enabled, 0 if disabled
 */
uint8_t PTU_IsMovementEnabled(void);

/**
 * @brief Check if PTU movement is currently active
 * @retval 1 if active, 0 if inactive
 */
uint8_t PTU_IsMovementActive(void);

/**
 * @brief Check button state and update movement status with fail condition support
 * @note This should be called regularly in the main loop
 * @note Handles both normal cycle starts and fail condition restarts
 * @retval None
 */
void PTU_CheckButton(void);

#endif /* PTU_CONTROL_H */
