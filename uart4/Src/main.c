#include <string.h>
#include <stdio.h>

#include "serial.h"
#include "global_variables.h"

uint8_t user_buffer[MAX_BUFFER_SIZE];

int main(void) {
    SerialInitialise(&USART4_PORT);
    EnableInterrupt();

    while (1) {
        if (ReadSerialBuffer(user_buffer, MAX_BUFFER_SIZE)) {
            // Now user_buffer contains the received string
            // You can process it here
        }
    }
}
