#ifndef __PTU_CONTROL_H
#define __PTU_CONTROL_H

#ifdef __cplusplus
extern "C" {
#endif

#include "stm32f3xx.h"
#include "timer.h" // For Custom_GetTick and Custom_ElapsedTicks

/* Global flag that controls whether PTU movement is allowed */
extern volatile uint8_t g_ptu_movement_enabled;

/* Movement state tracking */
extern volatile uint8_t g_ptu_movement_active;

/* Function prototypes */
void PTU_EnableMovement(void);
void PTU_DisableMovement(void);
uint8_t PTU_IsMovementEnabled(void);
uint8_t PTU_IsMovementActive(void);

/* Button handling */
void PTU_Init(void);
void PTU_CheckButton(void); // Process button input

#ifdef __cplusplus
}
#endif

#endif /* __PTU_CONTROL_H */
