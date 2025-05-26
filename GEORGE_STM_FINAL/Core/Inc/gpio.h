#ifndef GPIO_HEADER
#define GPIO_HEADER

#include <stdint.h>

//write pin used in pokies.c
void GPIOC_WritePin(uint8_t pinNumber, uint8_t value);

//read pin used in pokies.c
uint8_t GPIOC_ReadPin(uint16_t pinNumber);

uint8_t age_check(void);

uint8_t drinks_check(void);

void send_win_or_fail (uint8_t win_or_fail);

#endif
