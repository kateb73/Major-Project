#include "stm32f3xx.h"
#include "timer.h"
#include "initialise.h"


void breakbeam_check(void){
	if ((GPIOA->IDR & (1 << 2)) == 0) { // Beam broken (assuming LOW when broken)
		if (!age_check) {
			send_message(1);
		}

		for (int i = 0; i < 20; i++) {

			// Set PA2 (LED ON)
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
