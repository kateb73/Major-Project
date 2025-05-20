#include "stm32f303xc.h"
#include <string.h>
#include <stdint.h>

#define MAX_BUFFER_SIZE 128
#define TERMINATOR '\n'  // End of string character (you can change this)
#define NEWLINE '\n'
#define RETURN '\r'

typedef struct {
    USART_TypeDef *UART;
    GPIO_TypeDef *GPIO;
    uint32_t MaskAPB1ENR;
    uint32_t MaskAPB2ENR;
    uint32_t MaskAHBENR;
    uint32_t SerialPinModeValue;
    uint32_t SerialPinSpeedValue;
    uint32_t SerialPinAlternatePinValueHigh;
    uint32_t SerialPinAlternatePinValueLow;
} SerialPort;

// UART4 configuration for PC10 (TX) and PC11 (RX)
SerialPort UART4_PORT = {
    UART4,
    GPIOC,
    RCC_APB1ENR_UART4EN,
    0x00,
    RCC_AHBENR_GPIOCEN,
    0xA00000,      // MODER for PC10, PC11 (alternate function)
    0xF00000,      // OSPEEDR for PC10, PC11 (high speed)
    0x00000550,    // AFR[1] for PC10, PC11 = AF5 (UART4)
    0x00
};

// Receive buffer and state
static uint8_t uart4_buffer[MAX_BUFFER_SIZE];
static volatile uint32_t uart4_buffer_index = 0;
static volatile uint8_t uart4_rx_complete = 0;

// ---------- INITIALISATION ----------

void SerialInitialise(SerialPort *serial_port) {
    // Enable required clocks
    RCC->APB1ENR |= RCC_APB1ENR_PWREN;      // Power interface clock
    RCC->APB2ENR |= RCC_APB2ENR_SYSCFGEN;   // System config clock
    RCC->AHBENR  |= serial_port->MaskAHBENR;

    // Configure GPIO pins
    serial_port->GPIO->MODER   |= serial_port->SerialPinModeValue;
    serial_port->GPIO->OSPEEDR |= serial_port->SerialPinSpeedValue;
    serial_port->GPIO->AFR[1]  |= serial_port->SerialPinAlternatePinValueHigh;

    // Enable UART4 clock
    RCC->APB1ENR |= serial_port->MaskAPB1ENR;

    // Set baud rate (115200 @ 8MHz)
    serial_port->UART->BRR = 0x46;

    // Enable transmitter, receiver, UART, and RX interrupt
    serial_port->UART->CR1 |= USART_CR1_TE | USART_CR1_RE | USART_CR1_UE | USART_CR1_RXNEIE;
}

// ---------- INTERRUPT SETUP ----------

void EnableUART4Interrupt(void) {
    __disable_irq();

    NVIC_SetPriority(UART4_IRQn, 1);
    NVIC_EnableIRQ(UART4_IRQn);

    UART4->CR1 |= USART_CR1_RXNEIE;

    __enable_irq();
}

// ---------- UART4 IRQ HANDLER ----------

void UART4_IRQHandler(void) {
    if (UART4->ISR & USART_ISR_RXNE) {
        uint8_t data = UART4->RDR;

        if (!uart4_rx_complete) {
            if (data == TERMINATOR || uart4_buffer_index >= MAX_BUFFER_SIZE - 1) {
                uart4_buffer[uart4_buffer_index] = '\0'; // Null-terminate the string
                uart4_rx_complete = 1;
            } else {
                uart4_buffer[uart4_buffer_index++] = data;
            }
        }
    }
}

// ---------- STRING ACCESS ----------

uint8_t UART4_IsReceiveComplete(void) {
    return uart4_rx_complete;
}

char* UART4_GetReceivedString(void) {
    if (uart4_rx_complete) {
        uart4_rx_complete = 0;
        uart4_buffer_index = 0;
        return (char*)uart4_buffer;
    }
    return NULL;
}

// ---------- TRANSMIT HELPERS ----------

void SerialOutputChar(uint8_t data, SerialPort *serial_port) {
    while (!(serial_port->UART->ISR & USART_ISR_TXE)) {
        // Wait for transmit buffer empty
    }
    serial_port->UART->TDR = data;
}

void SerialOutputString(const char *data, SerialPort *serial_port) {
    while (*data) {
        SerialOutputChar(*data++, serial_port);
    }
    SerialOutputChar(NEWLINE, serial_port);
    SerialOutputChar(RETURN, serial_port);
    SerialOutputChar(TERMINATOR, serial_port);
}
