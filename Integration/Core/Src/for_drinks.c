#include "stm32f3xx_hal.h"
#include "for_drinks.h"
#include "timer.h"

// Static variable for PC0 interrupt flag
static volatile uint8_t pc0_start_signal_received = 0;

/**
 * @brief Initialize GPIO pins for board communication
 * PC0: INPUT with interrupt (receives start signal from other board)
 * PC5: OUTPUT (sends trigger to other board)
 * PC6, PC7: OUTPUTS (sends data to other board)
 * PA5: OUTPUT (LED for PC0 debug)
 */
void age_check_comm_init(void) {
    // Enable GPIOC and GPIOA clocks
    RCC->AHBENR |= RCC_AHBENR_GPIOCEN;
    RCC->AHBENR |= RCC_AHBENR_GPIOAEN;

    // Configure PC0 as INPUT with pull-down (receives signals from other board)
    GPIOC->MODER &= ~GPIO_MODER_MODER0;     // Input mode (00 - default)
    GPIOC->PUPDR &= ~GPIO_PUPDR_PUPDR0;     // Clear pull-up/down bits
    GPIOC->PUPDR |= GPIO_PUPDR_PUPDR0_1;    // Pull-down (10)

    // Configure PC5 as OUTPUT (sends trigger to other board)
    GPIOC->MODER &= ~GPIO_MODER_MODER5;     // Clear mode bits
    GPIOC->MODER |= GPIO_MODER_MODER5_0;    // Set to output mode (01)
    GPIOC->OTYPER &= ~GPIO_OTYPER_OT_5;     // Push-pull output
    GPIOC->OSPEEDR &= ~GPIO_OSPEEDER_OSPEEDR5; // Low speed
    GPIOC->BSRR = GPIO_BSRR_BR_5;           // Start with PC5 low

    // Configure PC6 and PC7 as OUTPUTS with push-pull
    GPIOC->MODER &= ~(GPIO_MODER_MODER6 | GPIO_MODER_MODER7); // Clear mode bits
    GPIOC->MODER |= (GPIO_MODER_MODER6_0 | GPIO_MODER_MODER7_0); // Output mode (01)
    GPIOC->OTYPER &= ~(GPIO_OTYPER_OT_6 | GPIO_OTYPER_OT_7);     // Push-pull output
    GPIOC->OSPEEDR &= ~(GPIO_OSPEEDER_OSPEEDR6 | GPIO_OSPEEDER_OSPEEDR7); // Low speed
    GPIOC->BSRR = GPIO_BSRR_BR_6 | GPIO_BSRR_BR_7;              // Start with PC6, PC7 low

    // Configure PA5 as OUTPUT for LED debug
    GPIOA->MODER &= ~GPIO_MODER_MODER5;     // Clear mode bits
    GPIOA->MODER |= GPIO_MODER_MODER5_0;    // Set to output mode (01)
    GPIOA->OTYPER &= ~GPIO_OTYPER_OT_5;     // Push-pull output
    GPIOA->BSRR = GPIO_BSRR_BR_5;           // Start with LED off

    // Setup interrupt for PC0
    __disable_irq();

    // Enable SYSCFG clock (may already be enabled)
    RCC->APB2ENR |= RCC_APB2ENR_SYSCFGEN;

    // Configure EXTI0 to use PC0 (GPIOC = 0x02)
    SYSCFG->EXTICR[0] &= ~SYSCFG_EXTICR1_EXTI0; // Clear EXTI0 config
    SYSCFG->EXTICR[0] |= SYSCFG_EXTICR1_EXTI0_PC; // Set EXTI0 to PC

    // Configure EXTI0 for rising edge trigger
    EXTI->RTSR |= EXTI_RTSR_TR0;  // Rising edge trigger
    EXTI->FTSR &= ~EXTI_FTSR_TR0; // Disable falling edge trigger

    // Enable EXTI0 interrupt
    EXTI->IMR |= EXTI_IMR_MR0;

    // Configure NVIC for EXTI0
    NVIC_SetPriority(EXTI0_IRQn, 2);  // Set priority
    NVIC_EnableIRQ(EXTI0_IRQn);

    __enable_irq();
}

/**
 * @brief Send message to other board using PC5/6/7 pins
 * @param message: Message number (1-3) to send
 */
void send_message_to_other_board(uint8_t message) {
    uint8_t pc6_state = 0;
    uint8_t pc7_state = 0;

    // Map commands to desired bit patterns:
    switch(message) {
        case 1: // Level achieved: 01 (PC7=0, PC6=1)
            pc6_state = 1;
            pc7_state = 0;
            break;
        case 2: // Level failed: 10 (PC7=1, PC6=0)
            pc6_state = 0;
            pc7_state = 1;
            break;
        case 3: // Game complete: 11 (PC7=1, PC6=1)
            pc6_state = 1;
            pc7_state = 1;
            break;
        default: // Invalid command: 00 (PC7=0, PC6=0)
            pc6_state = 0;
            pc7_state = 0;
            break;
    }

    // Clear PC6, PC7 first
    GPIOC->BSRR = GPIO_BSRR_BR_6 | GPIO_BSRR_BR_7;

    // Set PC6, PC7 based on desired states
    if (pc6_state) GPIOC->BSRR = GPIO_BSRR_BS_6; // PC6
    if (pc7_state) GPIOC->BSRR = GPIO_BSRR_BS_7; // PC7

    // Small delay to ensure pins are stable
    for (volatile int i = 0; i < 1000; i++); // ~10us delay at 48MHz

    // Send trigger pulse on PC5
    GPIOC->BSRR = GPIO_BSRR_BS_5;  // Set PC5 high
    for (volatile int i = 0; i < 500; i++);  // Keep high briefly
    GPIOC->BSRR = GPIO_BSRR_BR_5;  // Set PC5 low
}

/**
 * @brief EXTI0 interrupt handler for PC0 start signal
 * Triggered when PC0 receives a rising edge signal from other board
 */
void EXTI0_IRQHandler(void) {
    // Clear the interrupt flag
    EXTI->PR |= EXTI_PR_PR0;

    // Small delay for signal stability
    for (volatile int i = 0; i < 1000; i++); // ~10us delay at 48MHz

    // LED DEBUG: Turn on LED when PC0 interrupt occurs
    GPIOA->BSRR = GPIO_BSRR_BS_5;  // Turn LED ON (PA5 high)

    // Set the flag that BoardComm_CheckForStartSignal() reads
    pc0_start_signal_received = 1;
}

/**
 * @brief Initialize board communication system
 */
void BoardComm_Init(void) {
    // Initialize the communication pins and interrupts
    age_check_comm_init();
}

/**
 * @brief Check if start signal was received from other board
 * @retval 1 if start signal received, 0 if not
 */
uint8_t BoardComm_CheckForStartSignal(void) {
    if (pc0_start_signal_received) {
        pc0_start_signal_received = 0;  // Clear flag after reading
        return 1;
    }
    return 0;
}

/**
 * @brief Send command to other board
 * @param command: Command number to send (1-4)
 */
void BoardComm_SendCommand(uint8_t command) {
    send_message_to_other_board(command);
}

/**
 * @brief Update board communication (placeholder for any periodic tasks)
 */
void BoardComm_Update(void) {
    // Add any periodic communication tasks here if needed
    // Currently no periodic tasks required
}
