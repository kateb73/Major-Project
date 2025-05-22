#include "stm32f3xx_hal.h"
#include "for_drinks.h"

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

    // Set PC5, PC6 to output mode (01)
    GPIOC->MODER |=  ((0x1 << (5 * 2)) | (0x1 << (6 * 2)) | (0x1 << (7 * 2)));

    GPIOC->OSPEEDR |= ((0x3 << 0)   |  // PC0
                       (0x3 << 10)  |  // PC5
                       (0x3 << 12)  |  // PC6
                       (0x3 << 14));   // PC7
                       // High speed

    // Set PC0 to input mode
    GPIOC->MODER &= ~(0x3 << (0 * 2));
}

uint8_t checkIDFlag(void) {
	if (GPIOC_ReadPin(0) == 1) {
		return 1;
	} else {
		return 0;
	}
}

void sendMessage(int message_number) {
	if (message_number = 1) {
		GPIOC_WritePin(6, 0);
		GPIOC_WritePin(7, 1);
	} else if (message_number = 2) {
		GPIOC_WritePin(6, 1);
		GPIOC_WritePin(7, 0);
	} else if (message_number = 3) {
		GPIOC_WritePin(6, 1);
		GPIOC_WritePin(7, 1);
	} else {
		GPIOC_WritePin(6, 0);
		GPIOC_WritePin(7, 0);
	}
	GPIOC_WritePin(5,1);
	HAL_Delay(1);
	GPIOC_WritePin(5,0);
}
