#include "stm32f3xx_hal.h"
#include "serialise.h"
#include "timer.h"

static uint32_t last_pc3_interrupt_time = 0;
static uint32_t last_pc2_interrupt_time = 0;
#define DEBOUNCE_DELAY_MS 100

void age_check_comm_init(void) {
    // Enable GPIOC clock (may already be enabled, but safe to call again)
    RCC->AHBENR |= RCC_AHBENR_GPIOCEN;

    // Configure PC0 as output (push-pull, low speed)
    GPIOC->MODER &= ~GPIO_MODER_MODER0;     // Clear mode bits
    GPIOC->MODER |= GPIO_MODER_MODER0_0;    // Set to output mode (01)
    GPIOC->OTYPER &= ~GPIO_OTYPER_OT_0;     // Push-pull output
    GPIOC->OSPEEDR &= ~GPIO_OSPEEDER_OSPEEDR0; // Low speed
    GPIOC->BSRR = GPIO_BSRR_BR_0;           // Start with PC0 low

    // Configure PC2 as input with pull-down (for PA5 state interrupt)
    GPIOC->MODER &= ~GPIO_MODER_MODER2;     // Input mode (00 - default)
    GPIOC->PUPDR &= ~GPIO_PUPDR_PUPDR2;     // Clear pull-up/down bits
    GPIOC->PUPDR |= GPIO_PUPDR_PUPDR2_1;    // Pull-down (10)

    // Configure PC3 as input with pull-down
    GPIOC->MODER &= ~GPIO_MODER_MODER3;     // Input mode (00 - default)
    GPIOC->PUPDR &= ~GPIO_PUPDR_PUPDR3;     // Clear pull-up/down bits
    GPIOC->PUPDR |= GPIO_PUPDR_PUPDR3_1;    // Pull-down (10)

    // Configure PC6 and PC7 as inputs with pull-down
    GPIOC->MODER &= ~(GPIO_MODER_MODER6 | GPIO_MODER_MODER7); // Input mode
    GPIOC->PUPDR &= ~(GPIO_PUPDR_PUPDR6 | GPIO_PUPDR_PUPDR7); // Clear pull bits
    GPIOC->PUPDR |= (GPIO_PUPDR_PUPDR6_1 | GPIO_PUPDR_PUPDR7_1); // Pull-down

    // Configure PA5 as input with pull-down
    GPIOA->MODER &= ~GPIO_MODER_MODER5;     // Input mode (00 - default)
    GPIOA->PUPDR &= ~GPIO_PUPDR_PUPDR5;     // Clear pull-up/down bits
    GPIOA->PUPDR |= GPIO_PUPDR_PUPDR5_1;    // Pull-down (10)

    // Setup interrupts for PC2 and PC3
    __disable_irq();

    // Enable SYSCFG clock (may already be enabled)
    RCC->APB2ENR |= RCC_APB2ENR_SYSCFGEN;

    // Configure EXTI2 to use PC2 (GPIOC = 0x02)
    SYSCFG->EXTICR[0] &= ~SYSCFG_EXTICR1_EXTI2; // Clear EXTI2 config
    SYSCFG->EXTICR[0] |= SYSCFG_EXTICR1_EXTI2_PC; // Set EXTI2 to PC

    // Configure EXTI3 to use PC3 (GPIOC = 0x02)
    SYSCFG->EXTICR[0] &= ~SYSCFG_EXTICR1_EXTI3; // Clear EXTI3 config
    SYSCFG->EXTICR[0] |= SYSCFG_EXTICR1_EXTI3_PC; // Set EXTI3 to PC

    // Configure EXTI2 and EXTI3 for rising edge trigger
    EXTI->RTSR |= (EXTI_RTSR_TR2 | EXTI_RTSR_TR3);  // Rising edge trigger
    EXTI->FTSR &= ~(EXTI_FTSR_TR2 | EXTI_FTSR_TR3); // Disable falling edge trigger

    // Enable EXTI2 and EXTI3 interrupts
    EXTI->IMR |= (EXTI_IMR_MR2 | EXTI_IMR_MR3);

    // Configure NVIC for EXTI2 and EXTI3
    NVIC_SetPriority(EXTI2_TSC_IRQn, 2);  // Set priority for EXTI2
    NVIC_EnableIRQ(EXTI2_TSC_IRQn);
    NVIC_SetPriority(EXTI3_IRQn, 2);     // Set priority for EXTI3
    NVIC_EnableIRQ(EXTI3_IRQn);

    __enable_irq();
}

void set_age_check_signal(uint8_t state) {
    if (state) {
        GPIOC->BSRR = GPIO_BSRR_BS_0;  // Set PC0 high
    }

    else {
        GPIOC->BSRR = GPIO_BSRR_BR_0;  // Set PC0 low
    }
}


// EXTI2_TSC Interrupt Handler: responsible for handling PA5 state (pokies win/lose)
void EXTI2_TSC_IRQHandler(void) {
    // Clear the interrupt flag
    EXTI->PR |= EXTI_PR_PR2;

    // Check for debounce interval
    uint32_t current_time = Custom_GetTick();
    if (Custom_ElapsedTicks(last_pc2_interrupt_time) < DEBOUNCE_DELAY_MS) {
        return;  // Ignore this interrupt — still within debounce delay
    }

    last_pc2_interrupt_time = current_time;

    // Small delay to ensure pins are stable
    for (volatile int i = 0; i < 1000; i++); // ~10us delay at 48MHz

    // Read PA5 state
    uint8_t pa5_state = (GPIOA->IDR & GPIO_IDR_5) ? 1 : 0;

    // Send appropriate message based on PA5 state
    if (pa5_state) {
        send_message(8);  // PA5 high
        for (;;);  // Infinite loop as in original code
    } else {
        send_message(9);  // PA5 low
    }
}


// EXTI3 Interrupt Handler: reads PC6 and PC7 (drinks check messages)
void EXTI3_IRQHandler(void) {
    // Clear the interrupt flag
    EXTI->PR |= EXTI_PR_PR3;

    // Check for debounce interval
    uint32_t current_time = Custom_GetTick();
    if (Custom_ElapsedTicks(last_pc3_interrupt_time) < DEBOUNCE_DELAY_MS) {
        return;
    }

    last_pc3_interrupt_time = current_time;

    // Small delay to ensure pins are stable
    for (volatile int i = 0; i < 1000; i++);

    uint8_t combination;

    // Read PC6 and PC7 states
    uint8_t pc6_state = (GPIOC->IDR & GPIO_IDR_6) ? 1 : 0;
    uint8_t pc7_state = (GPIOC->IDR & GPIO_IDR_7) ? 1 : 0;

    // map binary to decimal
    combination = (pc7_state << 1) | pc6_state;

    // Send appropriate message based on combination
    switch (combination) {
        case 0:  // PC6=0, PC7=0
            send_message(4);
            break;
        case 1:  // PC6=1, PC7=0
            send_message(5);
            break;
        case 2:  // PC6=0, PC7=1
            send_message(6);
            break;
        case 3:  // PC6=1, PC7=1
            send_message(7);
            break;
        default:
            break;
    }
}
