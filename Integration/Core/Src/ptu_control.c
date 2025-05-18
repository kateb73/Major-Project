#include "ptu_control.h"
#include "timer.h"
#include "ldr.h"

/* Global variables */
volatile uint8_t g_ptu_movement_enabled = 0;  // Initially disabled
volatile uint8_t g_ptu_movement_active = 0;   // Initially not active

/* Button state tracking */
static uint32_t lastButtonCheckTime = 0;
static uint8_t lastButtonState = 1;  // Button is usually HIGH when not pressed

/**
  * @brief  Initialize PTU control system
  * @retval None
  */
void PTU_Init(void)
{
    /* Initialize button state */
    lastButtonCheckTime = Custom_GetTick();

    /* Read initial button state directly from GPIO register */
    lastButtonState = (GPIOA->IDR & GPIO_IDR_0) ? 1 : 0;

    /* Set movement to permanently enabled */
    g_ptu_movement_enabled = 1;  // PERMANENTLY ENABLED
    g_ptu_movement_active = 0;   // Still start with movement inactive
}

/**
  * @brief  Enable PTU movement control
  * @retval None
  */
void PTU_EnableMovement(void)
{
    g_ptu_movement_enabled = 1;
}

/**
  * @brief  Disable PTU movement control
  * @retval None
  */
void PTU_DisableMovement(void)
{
    g_ptu_movement_enabled = 0;
    g_ptu_movement_active = 0;  // Also deactivate movement
}

/**
  * @brief  Check if PTU movement is enabled
  * @retval 1 if enabled, 0 if disabled
  */
uint8_t PTU_IsMovementEnabled(void)
{
    return g_ptu_movement_enabled;
}

/**
  * @brief  Check if PTU movement is currently active
  * @retval 1 if active, 0 if inactive
  */
uint8_t PTU_IsMovementActive(void)
{
    /* Movement is active only if the timer says it's active */
    return Timer_UpdateMovementStatus();
}

/**
  * @brief  Check button state and update movement status
  * @note   This should be called regularly in the main loop
  * @retval None
  */
/**
* @brief Check button state and update movement status
* @note This should be called regularly in the main loop
* @retval None
*/
void PTU_CheckButton(void)
{
    /* Button handling with debouncing - check every 50ms */
    if (Custom_ElapsedTicks(lastButtonCheckTime) > 50) {
        /* Read button state directly from GPIO register */
        uint8_t currentButtonState = (GPIOA->IDR & GPIO_IDR_0) ? 1 : 0;

        /* Detect button press (transition from HIGH to LOW) */
        if (currentButtonState == 0 && lastButtonState == 1) {
            /* Check if we're in LDR reset condition first */
            if (LDR_IsResetRequired()) {
                /* Clear the reset flag */
                LDR_ClearResetFlag();

                /* Start a movement cycle without advancing to next level */
                Timer_StartMovementCycle();
            }
            /* Normal operation - only if movement control is enabled and we haven't completed all cycles */
            else if (g_ptu_movement_enabled && !drink_tray_complete) {
                /* Start a new movement cycle */
                Timer_StartMovementCycle();
            }
        }

        lastButtonState = currentButtonState;
        lastButtonCheckTime = Custom_GetTick();
    }
}
