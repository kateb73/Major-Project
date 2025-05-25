#include "stm32f3xx_hal.h"
#include "serialise.h"
#include "timer.h"

void age_check_comm_init(void) {
    // Enable GPIOC clock (may already be enabled, but safe to call again)
    RCC->AHBENR |= RCC_AHBENR_GPIOCEN;

    // Configure PC0 as output (push-pull, low speed)
    GPIOC->MODER &= ~GPIO_MODER_MODER0;     // Clear mode bits
    GPIOC->MODER |= GPIO_MODER_MODER0_0;    // Set to output mode (01)
    GPIOC->OTYPER &= ~GPIO_OTYPER_OT_0;     // Push-pull output
    GPIOC->OSPEEDR &= ~GPIO_OSPEEDER_OSPEEDR0; // Low speed
    GPIOC->BSRR = GPIO_BSRR_BR_0;           // Start with PC0 low

    // Configure PC3 as input with pull-down
    GPIOC->MODER &= ~GPIO_MODER_MODER3;     // Input mode (00 - default)
    GPIOC->PUPDR &= ~GPIO_PUPDR_PUPDR3;     // Clear pull-up/down bits
    GPIOC->PUPDR |= GPIO_PUPDR_PUPDR3_1;    // Pull-down (10)

    // Configure PC6 and PC7 as inputs with pull-down
    GPIOC->MODER &= ~(GPIO_MODER_MODER6 | GPIO_MODER_MODER7); // Input mode
    GPIOC->PUPDR &= ~(GPIO_PUPDR_PUPDR6 | GPIO_PUPDR_PUPDR7); // Clear pull bits
    GPIOC->PUPDR |= (GPIO_PUPDR_PUPDR6_1 | GPIO_PUPDR_PUPDR7_1); // Pull-down

    // Setup interrupt for PC3
    __disable_irq();

    // Enable SYSCFG clock (may already be enabled)
    RCC->APB2ENR |= RCC_APB2ENR_SYSCFGEN;

    // Configure EXTI3 to use PC3 (GPIOC = 0x02)
    SYSCFG->EXTICR[0] &= ~SYSCFG_EXTICR1_EXTI3; // Clear EXTI3 config
    SYSCFG->EXTICR[0] |= SYSCFG_EXTICR1_EXTI3_PC; // Set EXTI3 to PC

    // Configure EXTI3 for rising edge trigger
    EXTI->RTSR |= EXTI_RTSR_TR3;  // Rising edge trigger
    EXTI->FTSR &= ~EXTI_FTSR_TR3; // Disable falling edge trigger

    // Enable EXTI3 interrupt
    EXTI->IMR |= EXTI_IMR_MR3;

    // Configure NVIC for EXTI3
    NVIC_SetPriority(EXTI3_IRQn, 2);  // Set priority (lower than EXTI0)
    NVIC_EnableIRQ(EXTI3_IRQn);

    __enable_irq();
}

void set_age_check_signal(uint8_t state) {
    if (state) {
        GPIOC->BSRR = GPIO_BSRR_BS_0;  // Set PC0 high
    } else {
        GPIOC->BSRR = GPIO_BSRR_BR_0;  // Set PC0 low
    }
}

/**
 * EXTI3 Interrupt Handler
 * Triggered when PC3 receives a rising edge signal
 * Reads PC6 and PC7 to determine message to send
 */
void EXTI3_IRQHandler(void) {
    // Clear the interrupt flag
    EXTI->PR |= EXTI_PR_PR3;

    // Small delay to ensure pins are stable
    for (volatile int i = 0; i < 1000; i++); // ~10us delay at 48MHz

    // Read PC6 and PC7 states
    uint8_t pc6_state = (GPIOC->IDR & GPIO_IDR_6) ? 1 : 0;
    uint8_t pc7_state = (GPIOC->IDR & GPIO_IDR_7) ? 1 : 0;

    // Create 2-bit combination (PC7 is MSB, PC6 is LSB)
    uint8_t combination = (pc7_state << 1) | pc6_state;

    // Send appropriate message based on combination
    switch (combination) {
        case 0:  // PC6=0, PC7=0
            send_message(1);
            break;
        case 1:  // PC6=1, PC7=0
            send_message(2);
            break;
        case 2:  // PC6=0, PC7=1
            send_message(3);
            break;
        case 3:  // PC6=1, PC7=1
            send_message(4);
            break;
        default:
            // Should never reach here, but send error code if it does
            send_message(99);
            break;
    }
}
