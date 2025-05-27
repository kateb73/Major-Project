#include "talk_to_board.h"
#include "timer.h"  // For Custom_Delay function


/* Hardware Connections to GUI Board
 * GND to GND
 * PC0 to PC0
 * PC3 to PC3
 * PC6 to PC6
 * PC7 to PC7
 *
 * Hardware connections to Pokies Board
 * PC8 to PC8
 */

uint8_t IsSystemEnabled(void)
{
    static uint8_t ID_check = 1; // ID check is initially false

    /* Check if PC0 is high */
    if (GPIOC->IDR & GPIO_IDR_0) {
        ID_check = 1; // Latch the enable state
    }
    return ID_check; // Once latched, always returns 1
}

/**
  * @brief  Send message to other board via PC6, PC7 pins and trigger interrupt on PC3
  * @param  message_type:
  *         1 = Level passed (PC6=0, PC7=1)
  *         2 = Level failed (PC6=1, PC7=0)
  *         3 = Game passed (PC6=1, PC7=1)
  * @retval None
  */
void send_message(uint8_t message_type)
{
    /* Clear both pins first */
    GPIOC->BSRR = (GPIO_BSRR_BR_6 | GPIO_BSRR_BR_7);

    /* Set pins based on message type */
    switch(message_type) {
        case 1:  // Level passed: PC6=0, PC7=1
            GPIOC->BSRR = GPIO_BSRR_BS_7;  // Set PC7 high
            // PC6 stays low (already cleared above)
            break;

        case 2:  // Level failed: PC6=1, PC7=0
            GPIOC->BSRR = GPIO_BSRR_BS_6;  // Set PC6 high
            // PC7 stays low (already cleared above)
            break;

        case 3:  // Game passed: PC6=1, PC7=1
            GPIOC->BSRR = (GPIO_BSRR_BS_6 | GPIO_BSRR_BS_7);  // Set both high
            break;

        default:
            // Invalid message type - clear both pins
            // Already cleared above, so do nothing
            break;
    }

    // Generate interrupt pulse on PC3 to signal other board
    // Pulse high for 1ms then back low
    GPIOC->BSRR = GPIO_BSRR_BS_3;   // Set PC3 high
    Custom_Delay(1);                // Hold high for 1ms
    GPIOC->BSRR = GPIO_BSRR_BR_3;   // Set PC3 low
}

void pokies_flag(void)
{
    GPIOC->BSRR = GPIO_BSRR_BS_8;  // Set PC8 high
}

/**
  * @brief  Initialize GPIO pins for message communication
  * @retval None
  */
void send_message_init(void)
{
    // Enable GPIOC clock if not already enabled
    RCC->AHBENR |= RCC_AHBENR_GPIOCEN;

    // Configure PC0 as input (for system enable)
    GPIOC->MODER &= ~(GPIO_MODER_MODER0);      // Clear mode bits (input mode)
    GPIOC->PUPDR &= ~(GPIO_PUPDR_PUPDR0);      // No pull-up/pull-down

    // FIRST: Set all pins to low BEFORE configuring them as outputs
    GPIOC->BSRR = (GPIO_BSRR_BR_3 | GPIO_BSRR_BR_6 | GPIO_BSRR_BR_7 | GPIO_BSRR_BR_8);

    // —————— Configure PC3, PC6, PC7 as output pins ——————

    // PC3 - Interrupt signal (push-pull output)
    GPIOC->MODER &= ~(GPIO_MODER_MODER3);      // Clear mode bits
    GPIOC->MODER |= GPIO_MODER_MODER3_0;       // Set as output
    GPIOC->OTYPER &= ~GPIO_OTYPER_OT_3;        // Push-pull
    GPIOC->OSPEEDR |= GPIO_OSPEEDER_OSPEEDR3;  // High speed
    GPIOC->PUPDR &= ~(GPIO_PUPDR_PUPDR3);      // No pull-up/pull-down

    // PC6 - Data bit 0 (push-pull output)
    GPIOC->MODER &= ~(GPIO_MODER_MODER6);      // Clear mode bits
    GPIOC->MODER |= GPIO_MODER_MODER6_0;       // Set as output
    GPIOC->OTYPER &= ~GPIO_OTYPER_OT_6;        // Push-pull
    GPIOC->OSPEEDR |= GPIO_OSPEEDER_OSPEEDR6;  // High speed
    GPIOC->PUPDR &= ~(GPIO_PUPDR_PUPDR6);      // No pull-up/pull-down

    // PC7 - Data bit 1 (push-pull output)
    GPIOC->MODER &= ~(GPIO_MODER_MODER7);      // Clear mode bits
    GPIOC->MODER |= GPIO_MODER_MODER7_0;       // Set as output
    GPIOC->OTYPER &= ~GPIO_OTYPER_OT_7;        // Push-pull
    GPIOC->OSPEEDR |= GPIO_OSPEEDER_OSPEEDR7;  // High speed
    GPIOC->PUPDR &= ~(GPIO_PUPDR_PUPDR7);      // No pull-up/pull-down

    // PC8 - Pokies flag (push-pull output)
    GPIOC->MODER &= ~(GPIO_MODER_MODER8);      // Clear mode bits
    GPIOC->MODER |= GPIO_MODER_MODER8_0;       // Set as output
    GPIOC->OTYPER &= ~GPIO_OTYPER_OT_8;        // Push-pull
    GPIOC->OSPEEDR |= GPIO_OSPEEDER_OSPEEDR8;  // High speed
    GPIOC->PUPDR &= ~(GPIO_PUPDR_PUPDR8);      // No pull-up/pull-down



    // Add a small delay to let the pins settle
    Custom_Delay(10);
}
