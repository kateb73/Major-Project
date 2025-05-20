 #include "uart4.h"
#include <string.h>
#include <stdio.h>
#include <stdint.h>
#include "stm32f303xc.h"

extern SerialPort UART4_PORT;

int main(void) {
    SerialInitialise(&UART4_PORT);
    EnableUART4Interrupt();

    while (1) {
        if (UART4_IsReceiveComplete()) {
            char *received = UART4_GetReceivedString();
            int hi = 0;
            }
        }
}
