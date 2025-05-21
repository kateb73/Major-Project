#include <string.h>
#include <stdio.h>

#include "serial.h"
#include "global_variables.h"

uint8_t user_buffer[MAX_BUFFER_SIZE];

int main(void) {
    // Initialize UART4
    SerialInitialise(&USART4_PORT);
    EnableInterrupt();

    SerialOutputString((uint8_t *)"Hello from UART4!", &USART4_PORT);
}
