#ifndef TALKTOBOARDS_H
#define TALKTOBOARDS_H

#include "stm32f3xx_hal.h"

// Message types
#define MSG_NONE        0
#define MSG_START_GAME  1
#define MSG_LEVEL_UP    2
#define MSG_GAME_OVER   3

// Pin definitions for RECEIVING board (Board 2)
#define START_SIGNAL_PIN    0   // PC0 for start signal (OUTPUT on Board 2)
#define DATA_PIN_1          6   // PC6 for data bit 1 (INPUT on Board 2)
#define DATA_PIN_2          7   // PC7 for data bit 2 (INPUT on Board 2)
#define STROBE_PIN          3   // PC3 for strobe/clock (INPUT on Board 2)

// Function prototypes
void initialiseGPIOC(void);
void BoardComm_Init(void);
void BoardComm_SendStartSignal(void);
void BoardComm_StopStartSignal(void);
uint8_t BoardComm_IsStartSignalActive(void);
uint8_t BoardComm_ReadCommand(void);
void BoardComm_ProcessReceivedCommand(uint8_t command);
void BoardComm_SetupStrobeInterrupt(void);
void BoardComm_Update(void);
uint8_t BoardComm_GetLastCommand(void);
void BoardComm_ClearNewCommandFlag(void);
uint8_t BoardComm_IsNewCommandAvailable(void);
void BoardComm_ExampleMainLoop(void);

#endif /* TALKTOBOARDS_H */
