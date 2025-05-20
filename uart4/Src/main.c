#include <string.h>
#include <stdio.h>

#include "serial.h"

int main(void) {
	SerialInitialise(&USART1_PORT);
	EnableInterrupt();

    for(;;) {}

    return 0;
}
