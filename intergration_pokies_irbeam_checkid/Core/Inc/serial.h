#ifndef SERIAL_PORT_HEADER
#define SERIAL_PORT_HEADER

#include <stdint.h>
#include "stm32f303xc.h"

typedef struct _SerialPort SerialPort;

extern SerialPort USART1_PORT;

enum {
    BAUD_9600,
    BAUD_19200,
    BAUD_38400,
    BAUD_57600,
    BAUD_115200
};

#define RX_QUEUE_SIZE 2
#define RX_BUFFER_SIZE 64

void SerialInitialise(uint32_t baudRate, SerialPort *serial_port, void (*completion_function)(uint32_t));
void SerialOutputChar(uint8_t data, SerialPort *serial_port);
void SerialOutputString(uint8_t *pt, SerialPort *serial_port);
void SerialOutputBuffer(uint8_t *buffer, uint16_t buffer_length, SerialPort *serial_port);
uint8_t SerialInputChar(SerialPort *serial_port);
void SerialInputString(uint8_t *buffer, uint32_t buffer_size, SerialPort *serial_port); // Updated signature
void SerialSetRxCompletionCallback(SerialPort *serial_port, void (*rx_callback)(uint8_t *buffer, uint32_t length));
void SerialFlush(void);
void SerialSetRxTerminator(uint8_t term);

#endif // SERIAL_PORT_HEADER
