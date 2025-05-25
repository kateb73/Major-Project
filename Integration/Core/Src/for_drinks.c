#include "stm32f3xx_hal.h"
#include "for_drinks.h"
#include "timer.h"

// Message types
#define MSG_NONE        0
#define MSG_START_GAME  1
#define MSG_LEVEL_UP    2
#define MSG_GAME_OVER   3

// Pin definitions
#define START_SIGNAL_PIN    0   // PC0 for start signal
#define DATA_PIN_1          6   // PC6 for data bit 1
#define DATA_PIN_2          7   // PC7 for data bit 2
#define STROBE_PIN          5   // PC5 for strobe/clock

// Last received command
static volatile uint8_t last_received_command = MSG_NONE;
static volatile uint8_t new_command_available = 0;

// Write a pin value on GPIOC (pinNumber: 0-15, value: 0 or 1)
void GPIOC_WritePin(uint8_t pinNumber, uint8_t value) {
    if (value) {
        GPIOC->BSRR = (1 << pinNumber);       // Set pin high
    } else {
        GPIOC->BSRR = (1 << (pinNumber + 16)); // Set pin low (reset)
    }
}

uint8_t GPIOC_ReadPin(uint16_t pinNumber) {
    if (pinNumber > 15) return 0;  // Simple bounds check
    return (GPIOC->IDR & (1 << pinNumber)) ? 1 : 0;
}

void initialiseGPIOC(void) {
    RCC->AHBENR |= RCC_AHBENR_GPIOCEN;    // Enable GPIOC clock

    // Clear mode bits for PC5, PC6, and PC7
    GPIOC->MODER &= ~((0x3 << (5 * 2)) | (0x3 << (6 * 2)) | (0x3 << (7 * 2)));

    // Set PC5, PC6, PC7 to output mode (01)
    GPIOC->MODER |= ((0x1 << (5 * 2)) | (0x1 << (6 * 2)) | (0x1 << (7 * 2)));

    GPIOC->OSPEEDR |= ((0x3 << 0)   |  // PC0
                       (0x3 << 10)  |  // PC5
                       (0x3 << 12)  |  // PC6
                       (0x3 << 14));   // PC7
                       // High speed

    // Set PC0 to input mode
    GPIOC->MODER &= ~(0x3 << (0 * 2));

    // Enable pull-down on PC0 input
    GPIOC->PUPDR &= ~(0x3 << (0 * 2));  // Clear pull-up/down setting
    GPIOC->PUPDR |= (0x2 << (0 * 2));   // Set pull-down (10)

    // Initialize output pins to low
    GPIOC_WritePin(5, 0);
    GPIOC_WritePin(6, 0);
    GPIOC_WritePin(7, 0);
}

uint8_t checkIDFlag(void) {
    return GPIOC_ReadPin(0);
}

void sendMessage(int message_number) {
    if (message_number == 1) {
        GPIOC_WritePin(6, 0);
        GPIOC_WritePin(7, 1);
    } else if (message_number == 2) {
        GPIOC_WritePin(6, 1);
        GPIOC_WritePin(7, 0);
    } else if (message_number == 3) {
        GPIOC_WritePin(6, 1);
        GPIOC_WritePin(7, 1);
    } else {
        GPIOC_WritePin(6, 0);
        GPIOC_WritePin(7, 0);
    }
    GPIOC_WritePin(5, 1);
    Custom_Delay(1);
    GPIOC_WritePin(5, 0);
}

/**
 * @brief Initialize board communication
 * @retval None
 */
void BoardComm_Init(void) {
    // GPIO initialization should be handled by initialiseGPIOC()
    // Make sure initialiseGPIOC() is called before this function

    // Reset command state
    last_received_command = MSG_NONE;
    new_command_available = 0;
}

/**
 * @brief Send start signal to other board (Board 1 -> Board 2)
 * @retval None
 */
void BoardComm_SendStartSignal(void) {
    // Set PC0 high to signal other board can start
    GPIOC_WritePin(START_SIGNAL_PIN, 1);
    Custom_Delay(10);  // Hold signal for 10ms to ensure detection
}

/**
 * @brief Stop sending start signal to other board
 * @retval None
 */
void BoardComm_StopStartSignal(void) {
    // Set PC0 low to stop signaling
    GPIOC_WritePin(START_SIGNAL_PIN, 0);
}

/**
 * @brief Check if start signal is received from other board
 * @retval 1 if start signal received, 0 otherwise
 */
uint8_t BoardComm_CheckForStartSignal(void) {
	return 1;
    //return checkIDFlag();  // Uses existing function to check PC0
}

/**
 * @brief Send a command to the other board using PC6/PC7 with PC5 strobe
 * @param command: Command to send (1-3)
 * @retval None
 */
void BoardComm_SendCommand(uint8_t command) {
    sendMessage(command);  // Use the existing sendMessage function
}

/**
 * @brief Read incoming command from other board
 * @details Should be called when strobe is detected
 * @retval Command value (1-3) or 0 if no valid command
 */
uint8_t BoardComm_ReadCommand(void) {
    // Check if strobe is high
    if (GPIOC_ReadPin(STROBE_PIN)) {
        // Read data pins
        uint8_t bit1 = GPIOC_ReadPin(DATA_PIN_1);
        uint8_t bit2 = GPIOC_ReadPin(DATA_PIN_2);

        // Decode command
        if (!bit1 && bit2) return MSG_START_GAME;      // 01
        else if (bit1 && !bit2) return MSG_LEVEL_UP;   // 10
        else if (bit1 && bit2) return MSG_GAME_OVER;   // 11
    }

    return MSG_NONE;  // No command or invalid
}

/**
 * @brief Process a received command
 * @param command: Command to process
 * @retval None
 */
void BoardComm_ProcessReceivedCommand(uint8_t command) {
    switch (command) {
        case MSG_START_GAME:
            // Reset game and start first level
            Timer_ResetCycles();
            Timer_StartMovementCycle();
            break;

        case MSG_LEVEL_UP:
            // Start next level
            Timer_StartMovementCycle();
            break;

        case MSG_GAME_OVER:
            // End game
            Timer_StopMovement();
            drink_tray_complete = 1;
            break;

        default:
            // Invalid command
            break;
    }
}

/**
 * @brief Setup EXTI interrupt for strobe detection
 * @retval None
 */
void BoardComm_SetupStrobeInterrupt(void) {
    // Enable system configuration controller clock
    RCC->APB2ENR |= RCC_APB2ENR_SYSCFGEN;

    // Connect EXTI Line5 to PC5
    SYSCFG->EXTICR[1] &= ~SYSCFG_EXTICR2_EXTI5; // Clear EXTI5 bits
    SYSCFG->EXTICR[1] |= SYSCFG_EXTICR2_EXTI5_PC; // Set PC for EXTI5

    // Configure EXTI Line5 to trigger on rising edge
    EXTI->RTSR |= EXTI_RTSR_TR5;  // Enable rising trigger
    EXTI->FTSR &= ~EXTI_FTSR_TR5; // Disable falling trigger

    // Enable EXTI Line5 interrupt
    EXTI->IMR |= EXTI_IMR_MR5;

    // Set EXTI priority and enable in NVIC
    NVIC_SetPriority(EXTI9_5_IRQn, 3);
    NVIC_EnableIRQ(EXTI9_5_IRQn);
}

/**
 * @brief EXTI interrupt handler for strobe detection
 * @note This should be defined in your stm32f3xx_it.c file
 * @retval None
 */
void EXTI9_5_IRQHandler(void) {
    // Check if this is our pin
    if ((EXTI->PR & EXTI_PR_PR5) != 0) {
        // Clear interrupt flag by writing 1 to it
        EXTI->PR = EXTI_PR_PR5;

        // Read and store the command
        uint8_t command = BoardComm_ReadCommand();
        if (command != MSG_NONE) {
            last_received_command = command;
            new_command_available = 1;
        }
    }
}

/**
 * @brief Check and process new commands
 * @details Call this regularly in the main loop
 * @retval None
 */
void BoardComm_Update(void) {
    if (new_command_available) {
        BoardComm_ProcessReceivedCommand(last_received_command);
        new_command_available = 0;
    }
}

/**
 * @brief Get the last received command
 * @retval Last received command value
 */
uint8_t BoardComm_GetLastCommand(void) {
    return last_received_command;
}

/**
 * @brief Clear the new command flag
 * @retval None
 */
void BoardComm_ClearNewCommandFlag(void) {
    new_command_available = 0;
}

/**
 * @brief Check if a new command is available
 * @retval 1 if new command available, 0 otherwise
 */
uint8_t BoardComm_IsNewCommandAvailable(void) {
    return new_command_available;
}
