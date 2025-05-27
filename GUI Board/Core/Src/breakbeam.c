#include "stm32f3xx.h"
#include "timer.h"
#include "initialise.h"
#include "serialise.h"

void breakbeam_gpio_init(void) {
    // Enable GPIOA clock
    RCC->AHBENR |= RCC_AHBENR_GPIOAEN | RCC_AHBENR_GPIOCEN;

    // Configure PA2 as input with pull-up
    GPIOA->MODER &= ~GPIO_MODER_MODER2; // Input mode (00)
    GPIOA->PUPDR &= ~GPIO_PUPDR_PUPDR2; // reset PUPDR (00)
    GPIOA->PUPDR |= GPIO_PUPDR_PUPDR2_0; // Pull-up (01)

    // Configure PA3 as output (red LED)
	GPIOA->MODER &= ~GPIO_MODER_MODER3;
	GPIOA->MODER |= GPIO_MODER_MODER3_0; // Output mode (01)
	GPIOA->OTYPER &= ~GPIO_OTYPER_OT_3;  // Push-pull (00)
	GPIOA->OSPEEDR &= ~GPIO_OSPEEDER_OSPEEDR3; // Clear speed
	GPIOA->OSPEEDR |= GPIO_OSPEEDER_OSPEEDR3_0; // Medium speed (01)

	// Configure PA4 as output (green LED)
	GPIOA->MODER &= ~GPIO_MODER_MODER4;
	GPIOA->MODER |= GPIO_MODER_MODER4_0; // Output mode (01)
	GPIOA->OTYPER &= ~GPIO_OTYPER_OT_4;  // Push-pull (00)
}


void breakbeam_check(void){
	if ((GPIOA->IDR & (1 << 2)) == 0) { // Beam broken (assuming LOW when broken)
		if (!age_check) {
			send_message(1);
		}

		for (int i = 0; i < 20; i++) {

			// Set PA3 (LED ON)
			GPIOA->BSRR = GPIO_BSRR_BS_3;
			delay_ms(100);

			// Reset PA3 (LED OFF)
			GPIOA->BSRR = GPIO_BSRR_BR_3;
			delay_ms(100);
		}

	}

	else {
		// when breakbeam not broken, LED off
		GPIOA->BSRR = GPIO_BSRR_BR_3;
	}
}
