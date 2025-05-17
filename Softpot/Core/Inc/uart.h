#ifndef UART_H
#define UART_H

#include <stddef.h>

// Initialization with RX callback
void UART1_Init(void (*rx_callback)(const char *msg, size_t len));

// Transmit functions (non-blocking, interrupt-based)
void UART1_SendString(const char *str);

#endif // UART_H
