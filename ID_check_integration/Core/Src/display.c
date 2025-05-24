#include "display.h"
#include "stm32f3xx.h"

// Initialize GPIO for feedback LED (PA3)
void Display_Init(void) {
    // Enable GPIOA clock
    RCC->AHBENR |= RCC_AHBENR_GPIOAEN;

    // Configure PA3 as output (red LED)
    GPIOA->MODER &= ~GPIO_MODER_MODER3;
    GPIOA->MODER |= GPIO_MODER_MODER3_0; // Output mode (01)
    GPIOA->OTYPER &= ~GPIO_OTYPER_OT_3;  // Push-pull
    GPIOA->OSPEEDR |= GPIO_OSPEEDER_OSPEEDR3; // High speed
    GPIOA->BRR = GPIO_BRR_BR_3; // LED off initially
}

// Update feedback LED state
// - Beam detected (is_beam_detected = 1): LED OFF
// - Beam broken (is_beam_detected = 0): LED ON if age_check = 0, OFF if age_check = 1
void Display_UpdateLedFlashing(int is_beam_detected, int age_check) {
    if (is_beam_detected) {
        // Beam detected: LED OFF
        GPIOA->BRR = GPIO_BRR_BR_3;
    }
    else {
        // Beam broken: LED ON only if age_check = 0
        if (age_check == 0) {
            GPIOA->BSRR = GPIO_BSRR_BS_3; // LED ON
        }
        else {
            GPIOA->BRR = GPIO_BRR_BR_3; // LED OFF
        }
    }
}
