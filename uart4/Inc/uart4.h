#ifndef UART4_HEADER
#define UART4_HEADER

#include <stdint.h>
#include "stm32f303xc.h"

#define UART4_MAX_BUFFER_SIZE 128
#define UART4_TERMINATOR '#'
#define UART4_NEWLINE    '\n'
#define UART4_RETURN     '\r'

typedef struct {
    USART_TypeDef *UART;
    GPIO_TypeDef *GPIO;
    uint32_t RCC_UART_EN;
    uint32_t RCC_GPIO_EN;
    uint32_t SerialPinModeValue;
    uint32_t SerialPinSpeedValue;
    uint32_t SerialPinAlternatePinValueHigh;
} SerialPort;

// Initializes UART4 with GPIOC pins and enables RX interrupt
void UART4_Init(void);

// Enables the NVIC interrupt for UART4
void UART4_EnableInterrupt(void);

// Sends a string over UART4
void SerialOutputString(const char *data, SerialPort *serial_port);

// Returns pointer to received string if a complete line is received, otherwise NULL
const char* UART4_GetReceivedString(void);


#endif // UART4_H

