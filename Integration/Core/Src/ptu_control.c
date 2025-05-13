#include "ptu_control.h"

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

    /* Ensure movement is disabled initially */
    g_ptu_movement_enabled = 0;
    g_ptu_movement_active = 0;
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
    return g_ptu_movement_active;
}

/**
  * @brief  Check button state and update movement status
  * @note   This should be called regularly in the main loop
  * @retval None
  */
void PTU_CheckButton(void)
{
    /* Button handling with debouncing - check every 50ms */
    if (Custom_ElapsedTicks(lastButtonCheckTime) > 50) {
        /* Read button state directly from GPIO register
           For PA0 (B1 button), read bit 0 of GPIOA input data register */
        uint8_t currentButtonState = (GPIOA->IDR & GPIO_IDR_0) ? 1 : 0;

        /* Detect button press (transition from HIGH to LOW)
           Note: On many STM32 boards, the button connects to GND when pressed,
           so the pin state goes from 1 to 0 when pressed */
        if (currentButtonState == 0 && lastButtonState == 1) {
            /* Only toggle movement if movement control is enabled */
            if (g_ptu_movement_enabled) {
                g_ptu_movement_active = !g_ptu_movement_active;
            }
        }

        lastButtonState = currentButtonState;
        lastButtonCheckTime = Custom_GetTick();
    }
}
