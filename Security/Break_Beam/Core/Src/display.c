#include "stm32f303xc.h"
#include "display.h"

// Initialise PA8 and PA9 as output
void Display_Init(void) {
    RCC->AHBENR |= RCC_AHBENR_GPIOAEN;  // Enable GPIOA clock

    // Set PA8 and PA9 as general purpose output (MODER = 01)
    GPIOA->MODER &= ~(GPIO_MODER_MODER8_Msk | GPIO_MODER_MODER9_Msk);
    GPIOA->MODER |=  (1U << GPIO_MODER_MODER8_Pos) | (1U << GPIO_MODER_MODER9_Pos);

    // Set PA8 and PA9 output to push-pull (default), no pull-up/down
    GPIOA->OTYPER &= ~(GPIO_OTYPER_OT_8 | GPIO_OTYPER_OT_9);
    GPIOA->PUPDR  &= ~(GPIO_PUPDR_PUPDR8_Msk | GPIO_PUPDR_PUPDR9_Msk);

    // Start with both LEDs off
    GPIOA->ODR &= ~(GPIO_ODR_8 | GPIO_ODR_9);
}

// Flashing PA8 or latch PA9 based on age_check and beam status
void Display_Update(int age_check, int is_beam_detected, int flash_state, int *beam_latched) {
    if (age_check == 0) {
        if (!is_beam_detected) {
            // Beam broken: flash PA8 based on flash_state
            if (flash_state) {
                GPIOA->ODR |= GPIO_ODR_8;
            } else {
                GPIOA->ODR &= ~GPIO_ODR_8;
            }
        } else {
            // Beam detected: turn off PA8
            GPIOA->ODR &= ~GPIO_ODR_8;
        }

        // Ensure PA9 is OFF in this mode
        GPIOA->ODR &= ~GPIO_ODR_9;
        *beam_latched = 0;

    } else if (age_check == 1) {
        // Flashing PA8 not relevant here
        GPIOA->ODR &= ~GPIO_ODR_8;

        if (!is_beam_detected && !(*beam_latched)) {
            // Beam broken and not latched yet: set PA9 high
            GPIOA->ODR |= GPIO_ODR_9;
            *beam_latched = 1;
        }
    }
}
