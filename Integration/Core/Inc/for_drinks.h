#ifndef FOR_DRINKS_H
#define FOR_DRINKS_H

#include "stm32f3xx_hal.h"

// Message types
#define MSG_NONE        0
#define MSG_START_GAME  1
#define MSG_LEVEL_UP    2
#define MSG_GAME_OVER   3

// GPIO Functions
void GPIOC_WritePin(uint8_t pinNumber, uint8_t value);
uint8_t GPIOC_ReadPin(uint16_t pinNumber);
void initialiseGPIOC(void);
uint8_t checkIDFlag(void);
void sendMessage(int message_number);

// Board Communication Functions
void BoardComm_Init(void);
void BoardComm_SendStartSignal(void);
void BoardComm_StopStartSignal(void);
uint8_t BoardComm_CheckForStartSignal(void);
void BoardComm_SendCommand(uint8_t command);
uint8_t BoardComm_ReadCommand(void);
void BoardComm_ProcessReceivedCommand(uint8_t command);
void BoardComm_SetupStrobeInterrupt(void);
void BoardComm_Update(void);
uint8_t BoardComm_GetLastCommand(void);
void BoardComm_ClearNewCommandFlag(void);
uint8_t BoardComm_IsNewCommandAvailable(void);

#endif // FOR_DRINKS_H
