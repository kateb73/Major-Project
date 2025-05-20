#ifndef GPIO_HEADER
#define GPIO_HEADER

#include <stdint.h>

//write pin used in pokies.c
void GPIOC_WritePin(uint8_t pinNumber, uint8_t value);

//read pin used in pokies.c
uint8_t GPIOC_ReadPin(uint16_t pinNumber);

//check message once drinks interrupt
uint8_t checkMessage(void);

//send id flag
void sendIDFlag(int flag);

#endif
