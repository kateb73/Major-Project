#include <stddef.h>
#include <string.h>

#include "global_variables.h"
#include "serial.h"
#include "stm32f303xc.h"

static uint8_t buffer[MAX_BUFFER_SIZE];
static volatile uint32_t buffer_index = 0;
static volatile uint8_t rx_complete = 0;

SerialPort USART4_PORT = {
    USART4,              // USART peripheral
    GPIOC,               // GPIO port for TX and RX
    0x00,
	RCC_APB1ENR_USART4EN,// USART4 is on APB1
    RCC_AHBENR_GPIOCEN,  // Enable GPIOC
	0xA00000,            // Pin mask: PC10 and PC11 (TX = PC10, RX = PC11)
	0xF00000,              // Mode mask for the same pins
    0x5500,          // MODER: Alternate function mode (AF7 for USART4 on PC10/PC11)
    0x00,                // AFRL (not used for pins >= 8)
	0x00           // AFRH: AF5 (0x5) for PC10 and PC11
};

// INITIALISING BOARD
void SerialInitialise(SerialPort *serial_port) {

	RCC->APB1ENR |= RCC_APB1ENR_PWREN; // power interface clock enable
	RCC->APB2ENR |= RCC_APB2ENR_SYSCFGEN; //clock enable
	RCC->AHBENR |= serial_port->MaskAHBENR; //port c clock enable

	serial_port->GPIO->MODER = serial_port->SerialPinModeValue; //
	serial_port->GPIO->OSPEEDR = serial_port->SerialPinSpeedValue;
	serial_port->GPIO->AFR[0] |= serial_port->SerialPinAlternatePinValueLow;
	serial_port->GPIO->AFR[1] |= serial_port->SerialPinAlternatePinValueHigh;

	RCC->APB1ENR |= serial_port->MaskAPB1ENR;
	RCC->APB2ENR |= serial_port->MaskAPB2ENR;

	uint16_t *baud_rate_config = (uint16_t*)&serial_port->UART->BRR; // only 16 bits used!

	*baud_rate_config = 0x46;  // 115200 at 8MHz

	serial_port->UART->CR1 |= USART_CR1_TE | USART_CR1_RE | USART_CR1_UE | USART_CR1_RXNEIE;

}

// ENABLING USART4 INTERRUPT
void EnableInterrupt() {
	__disable_irq();

	NVIC_SetPriority(USART4_IRQn, 1); //set the priority of the interrupt
	NVIC_EnableIRQ(USART4_IRQn);

	USART4->CR1 |= USART_CR1_RXNEIE;

	__enable_irq();

}

// INTERRUPT
void USART4_EXTI25_IRQHandler(void) {
    if (USART4->ISR & USART_ISR_RXNE) {
        uint8_t data = USART4->RDR;

        if (data == TERMINATOR) {
            rx_complete = 1;
            buffer[buffer_index] = '\0'; // Null-terminate the string
        } else {
            if (buffer_index < MAX_BUFFER_SIZE - 1) {
                buffer[buffer_index++] = data;
            } else {
                buffer_index = 0; // Overflow protection
            }
        }
    }
}


// TRANSMITTING
void SerialOutputChar(uint8_t data, SerialPort *serial_port) {
    while ((serial_port->UART->ISR & USART_ISR_TXE) == 0) {
    }
    serial_port->UART->TDR = data;
}

void SerialOutputString(uint8_t *data, SerialPort *serial_port) {
    while (*data) {
        SerialOutputChar(*data, serial_port);
        data++;
    }

    SerialOutputChar(NEWLINE, serial_port);
    SerialOutputChar(RETURN, serial_port);
    memset(buffer, 0, sizeof(buffer));
}

uint8_t ReadSerialBuffer(uint8_t *dest_buffer, size_t max_length) {
    if (rx_complete) {
        size_t i;
        for (i = 0; i < max_length - 1 && i < buffer_index; ++i) {
            dest_buffer[i] = buffer[i];
        }
        dest_buffer[i] = '\0'; // Null-terminate destination

        // Reset flags and index
        rx_complete = 0;
        buffer_index = 0;
        memset(buffer, 0, sizeof(buffer));

        return 1; // Indicate a string was read
    }
    return 0; // No new string available
}
