#include "stm32f3xx_hal.h"
#include "serialise.h"
#include "timer.h"

// Message types
#define MSG_NONE        0
#define MSG_START_GAME  1
#define MSG_LEVEL_UP    2
#define MSG_GAME_OVER   3

// Pin definitions for RECEIVING board (Board 2)
#define START_SIGNAL_PIN    0   // PC0 for start signal (OUTPUT on Board 2)
#define DATA_PIN_1          6   // PC6 for data bit 1 (INPUT on Board 2)
#define DATA_PIN_2          7   // PC7 for data bit 2 (INPUT on Board 2)
#define STROBE_PIN          3   // PC3 for strobe/clock (INPUT on Board 2) - Changed from PC5

// Last received command
static volatile uint8_t last_received_command = MSG_NONE;
static volatile uint8_t new_command_available = 0;
static volatile uint8_t start_signal_active = 0;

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

    // Clear mode bits for PC3, PC6, and PC7 (inputs)
    GPIOC->MODER &= ~((0x3 << (3 * 2)) | (0x3 << (6 * 2)) | (0x3 << (7 * 2)));

    // Set PC3, PC6, PC7 to input mode (00) - already cleared above

    // Set PC0 to output mode (01)
    GPIOC->MODER &= ~(0x3 << (0 * 2));    // Clear PC0 mode bits
    GPIOC->MODER |= (0x1 << (0 * 2));     // Set PC0 to output

    // Set high speed for all pins
    GPIOC->OSPEEDR |= ((0x3 << 0)   |  // PC0 (output)
                       (0x3 << 6)   |  // PC3 (input)
                       (0x3 << 12)  |  // PC6 (input)
                       (0x3 << 14));   // PC7 (input)

    // Enable pull-down on input pins PC3, PC6, PC7
    GPIOC->PUPDR &= ~((0x3 << (3 * 2)) | (0x3 << (6 * 2)) | (0x3 << (7 * 2)));  // Clear
    GPIOC->PUPDR |= ((0x2 << (3 * 2)) | (0x2 << (6 * 2)) | (0x2 << (7 * 2)));   // Set pull-down (10)

    // Initialize PC0 output to low (no start signal initially)
    GPIOC_WritePin(0, 0);
}

/**
 * @brief Initialize board communication for receiving board
 * @retval None
 */
void BoardComm_Init(void) {
    // GPIO initialization should be handled by initialiseGPIOC()
    // Make sure initialiseGPIOC() is called before this function

    // Reset command state
    last_received_command = MSG_NONE;
    new_command_available = 0;
    start_signal_active = 0;
}

/**
 * @brief Send start signal to other board (Board 2 -> Board 1)
 * @retval None
 */
void BoardComm_SendStartSignal(void) {
    // Set PC0 high to signal Board 1 can start
    GPIOC_WritePin(START_SIGNAL_PIN, 1);
    start_signal_active = 1;
    delay_ms(10);  // Hold signal for 10ms to ensure detection
}

/**
 * @brief Stop sending start signal to other board
 * @retval None
 */
void BoardComm_StopStartSignal(void) {
    // Set PC0 low to stop signaling
    GPIOC_WritePin(START_SIGNAL_PIN, 0);
    start_signal_active = 0;
}

/**
 * @brief Check if we are currently sending start signal
 * @retval 1 if sending start signal, 0 otherwise
 */
uint8_t BoardComm_IsStartSignalActive(void) {
    return start_signal_active;
}

/**
 * @brief Read incoming command from Board 1
 * @details Should be called when strobe is detected on PC3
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
 * @brief Process a received command from Board 1
 * @param command: Command to process
 * @retval None
 */
void BoardComm_ProcessReceivedCommand(uint8_t command) {
    switch (command) {
        case MSG_START_GAME:
        	send_message(1);

            // Board 1 is starting a new game
            // Could trigger local actions or relay to other systems
            break;

        case MSG_LEVEL_UP:
            // Board 1 completed a level
            // Could update displays, scores, etc.
            break;

        case MSG_GAME_OVER:
            // Board 1 completed all levels
            // Could trigger celebration sequence, reset, etc.
            BoardComm_StopStartSignal();  // Stop enabling Board 1
            break;

        default:
            // Invalid command
            break;
    }
}

/**
 * @brief Setup EXTI interrupt for strobe detection on PC3
 * @retval None
 */
void BoardComm_SetupStrobeInterrupt(void) {
    // Enable system configuration controller clock
    RCC->APB2ENR |= RCC_APB2ENR_SYSCFGEN;

    // Connect EXTI Line3 to PC3 (changed from PC5 to PC3)
    SYSCFG->EXTICR[0] &= ~SYSCFG_EXTICR1_EXTI3; // Clear EXTI3 bits
    SYSCFG->EXTICR[0] |= SYSCFG_EXTICR1_EXTI3_PC; // Set PC for EXTI3

    // Configure EXTI Line3 to trigger on rising edge
    EXTI->RTSR |= EXTI_RTSR_TR3;  // Enable rising trigger
    EXTI->FTSR &= ~EXTI_FTSR_TR3; // Disable falling trigger

    // Enable EXTI Line3 interrupt
    EXTI->IMR |= EXTI_IMR_MR3;

    // Set EXTI priority and enable in NVIC (EXTI3 has dedicated vector)
    NVIC_SetPriority(EXTI3_IRQn, 3);
    NVIC_EnableIRQ(EXTI3_IRQn);
}

/**
 * @brief EXTI interrupt handler for strobe detection on PC3
 * @note This should be defined in your stm32f3xx_it.c file
 * @retval None
 */
void EXTI3_IRQHandler(void) {
    // Check if this is PC3 interrupt
    if ((EXTI->PR & EXTI_PR_PR3) != 0) {
        // Clear interrupt flag by writing 1 to it
        EXTI->PR = EXTI_PR_PR3;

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

/**
 * @brief Example main loop integration for receiving board
 * @retval None
 */
void BoardComm_ExampleMainLoop(void) {
    // Initialize communication
    initialiseGPIOC();
    BoardComm_Init();
    BoardComm_SetupStrobeInterrupt();

    // Send start signal to Board 1 to begin game
    BoardComm_SendStartSignal();

    while (1) {
        // Process any received commands
        BoardComm_Update();

        // Your other main loop code here...

        // Example: If all levels complete, could restart
        if (BoardComm_GetLastCommand() == MSG_GAME_OVER) {
            delay_ms(5000);  // Wait 5 seconds
            BoardComm_SendStartSignal();  // Start new game
        }

        delay_ms(10);  // 100Hz main loop
    }
}
