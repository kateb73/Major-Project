#include "gpio.h"
#include "timer.h"
#include "stm32f3xx_hal.h"

// Write a pin value on GPIOC (pinNumber: 0-15, value: 0 or 1)
void GPIOC_WritePin(uint8_t pinNumber, uint8_t value) {
    if (value) {
        GPIOC->BSRR = (1 << pinNumber);       // Set pin high
    } else {
        GPIOC->BSRR = (1 << (pinNumber + 16)); // Set pin low (reset)
    }
}

//Read a GPIOC pin, returns 0 or 1
uint8_t GPIOC_ReadPin(uint16_t pinNumber) {
    if (pinNumber > 15) return 0;  // Simple bounds check
    return (GPIOC->IDR & (1 << pinNumber)) ? 1 : 0;
}

//return age check from PC7
uint8_t age_check(void) {
	return GPIOC_ReadPin(7);
}

//return drinks-check from PC8
uint8_t drinks_check(void) {
	return GPIOC_ReadPin(8);
}

void send_win_or_fail (uint8_t win_or_fail) {
	GPIOC_WritePin(5, win_or_fail);
	GPIOC_WritePin(6, 0);
	GPIOC_WritePin(6,1);
}
