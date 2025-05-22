#include "gpio.h"
#include "stm32f3xx_hal.h"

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

uint8_t checkMessage(void) {
	if (GPIOC_ReadPin(6) == 0 && GPIOC_ReadPin(7) == 1) {
		return 1;
	} else if (GPIOC_ReadPin(6) == 1 && GPIOC_ReadPin(7) == 0) {
		return 2;
	} else if (GPIOC_ReadPin(6) == 1 && GPIOC_ReadPin(7) == 1) {
		return 3;
	} else {
		return 0;
	}
}

void sendIDFlag(int flag) {
	if (flag == 1) {
		GPIOC_WritePin(0, 1);
	} else {
		GPIOC_WritePin(0, 0);
	}
}
